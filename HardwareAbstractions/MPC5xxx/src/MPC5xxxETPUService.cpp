#include "MPC5xxxETPUService.h"
#include "MPC5xxxETPUGPIOCode.h"
#include "MPC5xxxSystemClockService.h"
#include "MPC5xxx.h"
#include "ETPUPulse.h"
#include "ETPUTimeBase.h"
#include "ETPUInput.h"

namespace
{
    using namespace MPC5xxx::PulseCode;
    constexpr unsigned GlobalWords = 4;
    using namespace MPC5xxx::ETPUTimeBase;

    // Extend Set 1 GPIO's transition thread. In single match/single transition
    // mode ERT_A holds Capture1 at thread entry. Publish it before returning
    // to the original latch clear, interrupt request and pin history update.
    constexpr unsigned GPIOTransition = 0x122;
    constexpr unsigned CaptureBase = Base + Code.size();
    constexpr uint32_t CaptureCode[] = {
        Move(ERTA, ToP),
        Store(MPC5xxx::ETPUGPIOCode::CaptureWord),
        Branch(Never, GPIOTransition, false)
    };
    constexpr unsigned TransitionWords[] = {6, 7, 14};
    namespace Input = MPC5xxx::InputCode;
    static_assert(Input::Address == CaptureBase + std::size(CaptureCode));
    constexpr uint32_t TransitionEntries(unsigned address)
    {
        return (0x4000u | address) * 0x10001u; // two standard entries, ME set
    }
    static_assert(MPC5xxx::ETPUGPIOCode::CaptureWord < FrameWords);
    constexpr unsigned QueueBase = GlobalWords + 64 * FrameWords;
    // Eight 30-word slots. A queue exceeding five total pulses uses two.
    constexpr unsigned SlotWords = QueueWords(4);
    static_assert(FrameWords % 2 == 0 && SlotWords % 2 == 0);
    static_assert(MaxFollowing == MPC5xxx::IETPUService::MaxFollowing);
    static_assert(QueueWords(MaxFollowing) <= 2 * SlotWords && QueueBase + 8 * SlotWords <= 1024);
    bool ETPUInitialized = false;
    bool ETPUInitializationInProgress = false;

    std::uint32_t DisableExternalInterrupts()
    {
        std::uint32_t machineState;
        asm volatile("mfmsr %0\n\twrteei 0\n\tisync" : "=r"(machineState) :: "memory");
        return machineState;
    }

    void RestoreExternalInterrupts(std::uint32_t machineState)
    {
        if ((machineState & 0x00008000U) != 0U)
            asm volatile("wrteei 1\n\tisync" ::: "memory");
    }

    auto &Registers(unsigned channel)
    {
        return ETPU.CHAN[channel < 32 ? channel : channel + 32];
    }

    bool Wait(unsigned channel)
    {
        for (unsigned i = 0; i < 10000; ++i)
            if (!Registers(channel).HSRR.R)
                return !(ETPU.MCR.R & 0x0f000000u); // global exception / illegal instruction
        return false;
    }

    unsigned FrameOffset(unsigned channel)
    {
        return GlobalWords + FrameWords * channel;
    }

    // Claimed channels can have an extended frame. Their CPBA is fixed
    // from acquisition through release.
    volatile uint32_t *PulseFrame(unsigned channel)
    {
        return &ETPU_DATA_RAM + Registers(channel).CR.B.CPBA * 2U;
    }

    // ETPURM 12.4.3: select function and post init with priority disabled.
    bool Configure(unsigned channel, bool pwm, bool high, unsigned frameOffset = 0)
    {
        auto &reg = Registers(channel);
        reg.CR.B.CPR = 0;
        const unsigned cpba = (frameOffset ? frameOffset : FrameOffset(channel)) / 2;
        const unsigned function = frameOffset ? QueueFunction : Function;
        reg.CR.R = cpba | (pwm ? 0x01010000u : function << 16);
        reg.SCR.R = pwm ? 1 : 0;
        reg.HSRR.R = pwm || high ? High : Low;
        reg.CR.B.CPR = pwm ? 2 : 3;
        return Wait(channel);
    }
}

namespace MPC5xxx
{
    using namespace PulseCode;
    bool MPC5xxxETPUService::Initialized() { return ETPUInitialized; }

    volatile uint32_t *MPC5xxxETPUService::Frame(uint16_t channel)
    {
        return &ETPU_DATA_RAM + FrameOffset(channel);
    }

    bool MPC5xxxETPUService::Initialize()
    {
        if (ETPUInitialized)
        {
            return true;
        }
        std::uint32_t machineState = DisableExternalInterrupts();
        if (ETPUInitialized || ETPUInitializationInProgress)
        {
            RestoreExternalInterrupts(machineState);
            return ETPUInitialized;
        }
        ETPUInitializationInProgress = true;
        ETPU.ECR_A.B.MDIS = 1U;
        ETPU.ECR_B.B.MDIS = 1U;
        ETPU.CIER_A.R = 0U;
        ETPU.CIER_B.R = 0U;
        asm volatile("mbar" ::: "memory");
        RestoreExternalInterrupts(machineState);

        std::uint32_t timeout = 100000U;
        while ((ETPU.ECR_A.B.STF == 0U || ETPU.ECR_B.B.STF == 0U) && --timeout != 0U) {}
        if (timeout == 0U)
        {
            ETPUInitializationInProgress = false;
            return false;
        }

        const std::size_t codeBytes = MPC5xxx::ETPUGPIOCode::CodeWordCount * sizeof(std::uint32_t);
        const std::size_t codeRAMBytes = (static_cast<std::size_t>(ETPU.MCR.B.SCMSIZE) + 1U) * 2048U;
        if (ETPUGPIOCode::CodeWordCount <= GPIOTransition ||
            codeBytes > Base * 4U || Input::HaltAddress * 4U + sizeof(Input::HaltCode) > codeRAMBytes ||
            ETPUGPIOCode::GlobalWordCount > GlobalWords)
        {
            ETPUInitializationInProgress = false;
            return false;
        }

        for (unsigned word : TransitionWords)
        {
            if (ETPUGPIOCode::Code[word] != TransitionEntries(GPIOTransition))
            {
                ETPUInitializationInProgress = false;
                return false;
            }
        }
        for (unsigned i = 0; i < 16; ++i)
        {
            if (ETPUGPIOCode::Code[Function * 16 + i] || ETPUGPIOCode::Code[QueueFunction * 16 + i] ||
                ETPUGPIOCode::Code[Input::PWM * 16 + i] || ETPUGPIOCode::Code[Input::SENT * 16 + i])
            {
                ETPUInitializationInProgress = false;
                return false;
            }
        }

        ETPU.MCR.B.VIS = 1U;
        timeout = 100U;
        while (ETPU.MCR.B.VIS == 0U && --timeout != 0U) {}
        if (timeout == 0U)
        {
            ETPUInitializationInProgress = false;
            return false;
        }

        volatile std::uint32_t* const codeRAM = &ETPU_CODE_RAM;
        for (std::size_t word = 0U; word < MPC5xxx::ETPUGPIOCode::CodeWordCount; ++word)
            codeRAM[word] = MPC5xxx::ETPUGPIOCode::Code[word];
        for (std::size_t word = MPC5xxx::ETPUGPIOCode::CodeWordCount;
            word < codeRAMBytes / sizeof(std::uint32_t); ++word)
            codeRAM[word] = 0U;

        for (unsigned i = 0; i < 32; i += 2)
        {
            codeRAM[Function * 16 + i / 2] = (Entry(i) << 16) | Entry(i + 1);
            codeRAM[QueueFunction * 16 + i / 2] = (Entry(i, true) << 16) | Entry(i + 1, true);
        }
        for (unsigned i = 0; i < Code.size(); ++i)
            codeRAM[Base + i] = Code[i];
        for (unsigned word : TransitionWords)
            codeRAM[word] = TransitionEntries(CaptureBase);
        for (unsigned i = 0; i < sizeof(CaptureCode) / sizeof(*CaptureCode); ++i)
            codeRAM[CaptureBase + i] = CaptureCode[i];
        // Retain GPIO's input initialization for HSR 2/3. HSR 6/7 quiesce
        // capture. No entry may execute a GPIO output initialization.
        for (unsigned i = 0; i < 16; ++i)
        {
            const auto hsr = i == 2 ? ETPUGPIOCode::Code[i] : TransitionEntries(Input::HaltAddress);
            codeRAM[Input::PWM * 16 + i] = i < 5 ? hsr : TransitionEntries(Input::Address);
            codeRAM[Input::SENT * 16 + i] = i < 5 ? hsr : TransitionEntries(Input::SentAddress);
        }
        for (unsigned i = 0; i < std::size(Input::PwmCode); ++i)
            codeRAM[Input::Address + i] = Input::PwmCode[i];
        for (unsigned i = 0; i < Input::SentCode.size(); ++i)
            codeRAM[Input::SentAddress + i] = Input::SentCode[i];
        for (unsigned i = 0; i < std::size(Input::HaltCode); ++i)
            codeRAM[Input::HaltAddress + i] = Input::HaltCode[i];
        asm volatile("mbar" ::: "memory");
        // Close code RAM access and leave GTBE off. MDIS is write-protected
        // while VIS is set. Channel registers require running engine clocks.
        ETPU.MCR.R = 0U;
        ETPU.ECR_A.R = 0U;
        ETPU.ECR_B.R = 0U;
        timeout = 100000U;
        while ((ETPU.ECR_A.B.STF || ETPU.ECR_B.B.STF) && --timeout != 0U) {}
        if (timeout == 0U)
        {
            ETPUInitializationInProgress = false;
            return false;
        }

        // Clear pending requests before starting either time base.
        for (unsigned channel = 0; channel < 64; ++channel)
        {
            Registers(channel).CR.R = 0;
            Registers(channel).HSRR.R = 0;
        }
        ETPU.TBCR_A.R = 0x8007U;
        ETPU.TBCR_B.R = 0x8007U;
        ETPU.REDCR_A.R = 0U;
        ETPU.REDCR_B.R = 0U;
        ETPU.CIER_A.R = 0U;
        ETPU.CIER_B.R = 0U;
        ETPU.CDTRER_A.R = 0U;
        ETPU.CDTRER_B.R = 0U;
        ETPU.CISR_A.R = 0xFFFFFFFFU;
        ETPU.CISR_B.R = 0xFFFFFFFFU;
        ETPU.CDTRSR_A.R = 0xFFFFFFFFU;
        ETPU.CDTRSR_B.R = 0xFFFFFFFFU;

        volatile std::uint32_t* const dataRAM = &ETPU_DATA_RAM;
        const std::size_t dataRAMBytes = ETPU_DATA_RAM_END -
            reinterpret_cast<std::uintptr_t>(dataRAM) + sizeof(std::uint32_t);
        for (std::size_t word = 0U; word < dataRAMBytes / sizeof(std::uint32_t); ++word)
            dataRAM[word] = 0U;
        for (std::size_t word = 0U; word < MPC5xxx::ETPUGPIOCode::GlobalWordCount; ++word)
            dataRAM[word] = MPC5xxx::ETPUGPIOCode::Globals[word];

        ETPU.MCR.B.GTBE = 1U;
        asm volatile("mbar" ::: "memory");

        ETPUInitialized = true;
        ETPUInitializationInProgress = false;
        return true;
    }

    bool MPC5xxxETPUService::Synchronize(EmbeddedIOServices::ITimerService &timer)
    {
        if (_claimed[0] || _claimed[1] || !Initialize()) return false;
        _timer = nullptr;
        const auto rate = timer.GetTicksPerSecond();
        if (rate < Divider || rate != MPC5xxxSystemClockService::SystemClockHz()) return false;
        for (unsigned engine = 0; engine < 2; ++engine)
        {
            auto &counter = engine ? ETPU.TB1R_B.R : ETPU.TB1R_A.R;
            const Tick origin = timer.GetTick();
            const auto initial = counter;
            uint32_t best = UINT32_MAX;
            for (unsigned sample = 0; sample < 16; ++sample)
            {
                const Tick before = timer.GetTick();
                asm volatile("mbar" ::: "memory");
                const uint32_t tcr = counter;
                asm volatile("mbar" ::: "memory");
                const Tick elapsed = timer.GetTick() - before;
                if (elapsed < best)
                {
                    best = elapsed;
                    _offset[engine] = tcr - (before + elapsed / 2) / Divider;
                }
            }
            // Verify the measured ratio too. A timer with a different
            // prescaler cannot be synchronized with a phase offset alone.
            const Tick span = timer.GetTick() - origin;
            const Tick measured = ((counter - initial) & Mask) * Divider;
            if (!measured || measured < span - span / 4 || measured > span + span / 4)
                return false;
        }
        _frequency = rate / Divider;
        _timer = &timer;
        return true;
    }

    bool MPC5xxxETPUService::TestPulse(uint16_t channel)
    {
        if (!Acquire(channel, false)) return false;
        // Verify the loaded entry table, both match units, and the timer
        // conversion before connecting outputs. Limit the wait on bad clocks.
        constexpr Tick width = 512 * Divider;
        const Tick now = _timer->GetTick();
        const Tick start = now + width;
        bool passed = false;
        if (Schedule(channel, 0, {start, start + width, width, width, Mode::ConstantPulseWidth}))
        {
            for (unsigned i = 0; i < 10000 && _timer->GetTick() - now < 4 * width; ++i)
            {
                const auto capture = Captures(channel);
                if (capture.Sequence != 2) continue;
                passed = capture.On - start + 2 * Divider <= 4 * Divider &&
                    capture.Off - capture.On == width && !Read(channel);
                break;
            }
        }
        Release(channel);
        Registers(channel).CR.B.CPR = 0;
        return passed && !Claimed(channel);
    }

    bool MPC5xxxETPUService::Claimed(uint16_t channel) const
    {
        return channel < 64 && (_claimed[channel / 32] & (1u << (channel % 32)));
    }

    bool MPC5xxxETPUService::Read(uint16_t channel) const
    {
        return _timer && channel < 64 && Registers(channel).SCR.B.OPS;
    }

    unsigned MPC5xxxETPUService::FindSlot(unsigned &slots) const
    {
        unsigned offset = QueueBase;
        while (_queueSlots & slots)
        {
            slots <<= 1;
            offset += SlotWords;
        }
        return slots <= 0xff ? offset : 0;
    }

    namespace
    {
        bool InputChannel(unsigned channel, unsigned function)
        {
            return channel < 64 && Registers(channel).CR.B.CPR && Registers(channel).CR.B.CFS == function;
        }

        // Primary eTPU pad ranges shared with the digital interrupt service.
        unsigned InputPad(unsigned channel)
        {
            if (channel < 20) return 114 + channel;
            if (channel >= 30 && channel < 32) return 144 + channel - 30;
            if (channel >= 32 && channel < 64) return 147 + channel - 32;
            return 0;
        }
    }

    bool MPC5xxxETPUService::StartInput(uint16_t channel, unsigned function, unsigned offset)
    {
        auto &reg = Registers(channel);
        const auto pad = InputPad(channel);
        SIU.PCR[pad].B.OBE = 0;
        SIU.PCR[pad].B.IBE = 1;
        SIU.PCR[pad].B.PA = 1;
        asm volatile("mbar" ::: "memory");
        reg.CR.R = (function << 16) | (offset / 2);
        reg.SCR.R = 0;
        reg.HSRR.R = function == Input::PWM ? ETPUGPIOCode::InputEitherEdgesHSR : 3; // falling
        reg.CR.B.CPR = 2;
        if (Wait(channel)) return true;
        reg.CR.B.CPR = 0;
        reg.HSRR.R = 0;
        SIU.PCR[pad].B.PA = 0;
        return false;
    }

    bool MPC5xxxETPUService::InitPWMInput(uint16_t channel, float minFrequency)
    {
        if (_timer && InputPad(channel) && minFrequency >= 0 && minFrequency < _frequency / 2)
        {
            // Allow one tick of rounding at the minimum frequency. The
            // greater-or-equal comparator must stay within half a TCR1 wrap.
            const float limit = minFrequency > 0 ? _frequency / minFrequency + 2.f : HalfRange;
            const uint32_t timeout = limit >= HalfRange ? HalfRange - 1 : uint32_t(limit);
            auto *frame = Frame(channel);
            if (!Registers(channel).CR.B.CPR)
            {
                for (unsigned i = 0; i < FrameWords; ++i) frame[i] = 0;
                frame[Input::Timeout] = timeout;
                if (StartInput(channel, Input::PWM, FrameOffset(channel))) return true;
            }
            else if (InputChannel(channel, Input::PWM) && frame[Input::Timeout] == timeout) return true;
        }
        _inputFailed = true;
        return false;
    }

    bool MPC5xxxETPUService::InitSENT(uint16_t channel, uint16_t tickNanoseconds, uint8_t nibbles, bool legacyCRC)
    {
        if (!_timer || !InputPad(channel) || tickNanoseconds < 3000 || !nibbles || nibbles > 6 ||
            Registers(channel).CR.B.CPR) return false;
        unsigned slots = 1;
        const unsigned offset = FindSlot(slots);
        if (!offset) return false;
        auto *frame = &ETPU_DATA_RAM + offset;
        for (unsigned i = 0; i < SlotWords; ++i) frame[i] = 0;
        const float tick = float(_frequency) * (tickNanoseconds * 1.e-9f);
        frame[Input::Timeout] = uint32_t(tick * 1024.f);
        frame[Input::MinSync] = uint32_t(tick * (56.f * .8f));
        frame[Input::MaxSync] = uint32_t(tick * (56.f * 1.2f)) + 1;
        frame[Input::Length] = nibbles + 2;
        frame[Input::Legacy] = legacyCRC;
        if (!StartInput(channel, Input::SENT, offset)) return false;
        Frame(channel)[0] = slots;
        _queueSlots |= slots;
        return true;
    }

    EmbeddedIOServices::ISENTService::Frame MPC5xxxETPUService::ReadSENT(uint16_t channel) const
    {
        if (!_timer || !InputChannel(channel, Input::SENT)) return {};
        return Input::ReadFrame(PulseFrame(channel));
    }

    void MPC5xxxETPUService::StopInputs()
    {
        _inputFailed = false;
        if (!_timer) return;
        for (unsigned channel = 0; channel < 64; ++channel)
        {
            const bool sent = InputChannel(channel, Input::SENT);
            if (!sent && !InputChannel(channel, Input::PWM)) continue;
            Registers(channel).HSRR.R = 7;
            if (!Wait(channel))
            {
                _inputFailed = true;
                continue;
            }
            Registers(channel).CR.B.CPR = 0;
            SIU.PCR[InputPad(channel)].B.PA = 0;
            if (sent) _queueSlots &= ~Frame(channel)[0];
        }
    }

    bool MPC5xxxETPUService::Write(uint16_t channel, bool high)
    {
        if (!_timer || channel >= 64 || Claimed(channel) ||
            InputChannel(channel, Input::PWM) || InputChannel(channel, Input::SENT) || !Wait(channel)) return false;
        _pwm[channel / 32] &= ~(1u << (channel % 32));
        auto &reg = Registers(channel);
        if (reg.CR.B.CPR && reg.CR.B.CFS == Function && Read(channel) == high) return true;
        return Configure(channel, false, high) && Read(channel) == high;
    }

    bool MPC5xxxETPUService::WritePWM(uint16_t channel, float period, float width)
    {
        if (!_timer || channel >= 64 || Claimed(channel) ||
            InputChannel(channel, Input::PWM) || InputChannel(channel, Input::SENT) ||
            !(width >= 0 && width <= period && period > 0 && period * _frequency < HalfRange - 1))
            return false;
        const uint32_t ticks = static_cast<uint32_t>(period * _frequency + 0.5f);
        const uint32_t active = static_cast<uint32_t>(width * _frequency + 0.5f);
        if (!ticks || !Wait(channel)) return false;
        auto frame = Frame(channel);
        auto &outputs = _pwm[channel / 32];
        const uint32_t mask = 1u << (channel % 32);
        if (active == 0 || active == ticks)
        {
            if (!Write(channel, active != 0)) return false;
        }
        else if ((outputs & mask) && frame[PWMWidth] && frame[PWMWidth] < frame[PWMPeriod])
        {
            // Set 1 PWM coherent update (HSR 5).
            frame[2] = ticks;
            frame[3] = active;
            asm volatile("mbar" ::: "memory");
            Registers(channel).HSRR.R = 5;
        }
        else
        {
            frame[0] = ticks;
            frame[1] = active;
            if (!Configure(channel, true, false)) return false;
        }
        frame[PWMPeriod] = ticks;
        frame[PWMWidth] = active;
        outputs |= mask;
        return true;
    }

    void MPC5xxxETPUService::ReadPWM(uint16_t channel, float &period, float &width) const
    {
        period = width = 0;
        if (_timer && InputChannel(channel, Input::PWM))
        {
            uint32_t ticks;
            uint32_t high;
            if (Input::ReadCycle(Frame(channel), ticks, high))
            {
                period = float(ticks) / _frequency;
                width = float(high) / _frequency;
            }
            return;
        }
        if (channel >= 64 || !(_pwm[channel / 32] & (1u << (channel % 32)))) return;
        auto frame = Frame(channel);
        period = float(frame[PWMPeriod]) / _frequency;
        width = float(frame[PWMWidth]) / _frequency;
    }

    void MPC5xxxETPUService::StopPWM()
    {
        for (unsigned channel = 0; channel < 64; ++channel)
            if (_pwm[channel / 32] & (1u << (channel % 32))) Write(channel, false);
    }

    bool MPC5xxxETPUService::Acquire(uint16_t channel, bool activeLow, unsigned following)
    {
        if (following > MaxFollowing || channel >= 64 || !Write(channel, activeLow)) return false;
        if (following)
        {
            unsigned slots = QueueWords(following) > SlotWords ? 3u : 1u;
            const auto offset = FindSlot(slots);
            if (!offset) return false;
            (&ETPU_DATA_RAM)[offset + LiveCount] = 0;
            if (!Configure(channel, false, activeLow, offset))
            {
                Configure(channel, false, activeLow);
                return false;
            }
            // The ordinary channel frame is unused until Release.
            Frame(channel)[0] = slots;
            Frame(channel)[1] = following;
            _queueSlots |= slots;
        }
        const auto mask = 1u << (channel % 32);
        _claimed[channel / 32] |= mask;
        if (activeLow) _inverted[channel / 32] |= mask;
        return true;
    }

    void MPC5xxxETPUService::Release(uint16_t channel)
    {
        if (!Claimed(channel)) return;
        const auto mask = 1u << (channel % 32);
        const auto slots = Registers(channel).CR.B.CFS == QueueFunction ? Frame(channel)[0] : 0;
        if (!Wait(channel) || !Configure(channel, false, _inverted[channel / 32] & mask)) return;
        _queueSlots &= ~slots;
        _claimed[channel / 32] &= ~mask;
        _inverted[channel / 32] &= ~mask;
    }

    IETPUService::Tick MPC5xxxETPUService::InputCapture(uint16_t channel, EmbeddedIOServices::ITimerService &timer)
    {
        // Standalone GPIO users may register a timer unrelated to the eTPU.
        if (&timer != _timer || channel >= 64) return timer.GetTick();
        const uint32_t capture = Frame(channel)[ETPUGPIOCode::CaptureWord];
        return Expand(capture, _offset[channel / 32], timer.GetTick());
    }

    IETPUService::Capture MPC5xxxETPUService::Captures(uint16_t channel) const
    {
        if (!Claimed(channel)) return {};
        const auto frame = PulseFrame(channel);
        const bool queued = Registers(channel).CR.B.CFS == QueueFunction;
        uint32_t sequence;
        uint32_t completedOn;
        uint32_t on;
        uint32_t off;
        do
        {
            sequence = frame[Sequence];
            on = frame[On];
            off = frame[Off];
            completedOn = queued ? frame[CompletedOn] : on;
        } while ((sequence & 1u) || sequence != frame[Sequence]);
        const Tick now = _timer->GetTick();
        const auto offset = _offset[channel / 32];
        return {Expand(on, offset, now), Expand(off, offset, now), (sequence & Mask) >> 1, Expand(completedOn, offset, now)};
    }

    bool MPC5xxxETPUService::Schedule(uint16_t channel, uint32_t sequence, const Pulse &pulse,
                                      const Edges *next, unsigned count)
    {
        if (!Claimed(channel) || Registers(channel).HSRR.R) return false;
        const bool active = sequence & 1;
        const bool refresh = pulse.Timing == Mode::RefreshDeadline;
        const bool fixed = pulse.Timing == Mode::ConstantPulseWidth;
        const Tick minimum = fixed ? pulse.Off - pulse.On : pulse.MinimumWidth;
        const Tick maximum = fixed ? minimum : pulse.MaximumWidth;
        const Tick now = _timer->GetTick();
        const auto inRange = [now](Tick tick) {
            constexpr Tick limit = (HalfRange - 1) * Divider;
            return tick - now + limit < 2 * limit;
        };
        if ((!active && !inRange(pulse.On)) || !inRange(pulse.Off)) return false;
        if (refresh ? !active : (!maximum || minimum > maximum ||
            maximum > (HalfRange - 1) * Divider)) return false;
        const auto offset = _offset[channel / 32];
        auto frame = PulseFrame(channel);
        const bool queued = Registers(channel).CR.B.CFS == QueueFunction;
        if (count)
        {
            if (!queued || count > Frame(channel)[1] || !next || fixed || refresh) return false;
            Tick previous = pulse.Off;
            unsigned available = 0;
            for (; available < count; ++available)
            {
                const auto &edges = next[available];
                if (static_cast<int32_t>(edges.On - previous) <= 0 ||
                    edges.Off - edges.On < minimum || edges.Off - edges.On > maximum) return false;
                // Keep an in-range prefix when cranking below the queue horizon.
                if (!inRange(edges.On) || !inRange(edges.Off)) break;
                previous = edges.Off;
            }
            count = available;
            for (unsigned i = 0; i < count; ++i)
            {
                const auto &edges = next[count - i - 1];
                frame[Start1 + 4 * i] = (edges.On / Divider + offset) & Mask;
                frame[End1 + 4 * i] = (edges.Off / Divider + offset) & Mask;
            }
        }
        frame[Start] = (pulse.On / Divider + offset) & Mask;
        frame[End] = (pulse.Off / Divider + offset) & Mask;
        const Tick lower = (minimum + Divider - 1) / Divider;
        const Tick upper = maximum / Divider;
        frame[Minimum] = lower;
        frame[Maximum] = fixed || upper < lower ? lower : upper;
        frame[Expected] = RawSequence(sequence);
        frame[Command] = queued ? QueueCommand(active, count) : refresh ? Extend : active ? Adjust : Arm;
        asm volatile("mbar" ::: "memory");
        Registers(channel).HSRR.R = Submit;
        return true;
    }

    void MPC5xxxETPUService::Cancel(uint16_t channel)
    {
        if (!Claimed(channel) || !Wait(channel)) return;
        auto frame = PulseFrame(channel);
        const auto sequence = frame[Sequence];
        // An even sequence can be disarmed. If a dwell is active, clear
        // its tail and let the existing off compare finish it.
        frame[Expected] = IdleSequence(sequence);
        frame[Command] = PulseCode::Cancel;
        asm volatile("mbar" ::: "memory");
        Registers(channel).HSRR.R = Submit;
    }
}
