#pragma once

#include "IETPUService.h"
#include "ISENTService.h"

namespace MPC5xxx
{
    class MPC5xxxETPUService final : public IETPUService, public EmbeddedIOServices::ISENTService
    {
    public:
        // GPIO input interrupts can also use the common loader on their own.
        static bool Initialize();
        static bool Initialized();
        static volatile uint32_t *Frame(uint16_t channel);
        static Tick InputCapture(uint16_t channel, EmbeddedIOServices::ITimerService &timer);
        bool Synchronize(EmbeddedIOServices::ITimerService &timer) override;
        bool Write(uint16_t channel, bool high) override;
        bool Read(uint16_t channel) const override;
        bool InitPWMInput(uint16_t channel, float minFrequency) override;
        bool InitSENT(uint16_t channel, uint16_t tickNanoseconds, uint8_t nibbles, bool legacyCRC) override;
        EmbeddedIOServices::ISENTService::Frame ReadSENT(uint16_t channel) const override;
        bool WritePWM(uint16_t channel, float period, float width) override;
        void ReadPWM(uint16_t channel, float &period, float &width) const override;
        bool Acquire(uint16_t channel, bool activeLow, unsigned following = 0) override;
        void Release(uint16_t channel) override;
        Capture Captures(uint16_t channel) const override;
        bool Schedule(uint16_t channel, uint32_t sequence, const Pulse &pulse,
                      const Edges *next = nullptr, unsigned count = 0) override;
        void Cancel(uint16_t channel) override;
        void StopPWM();
        void StopInputs();
        bool InputFailed() const { return _inputFailed; }
        // The board must keep the test channel disconnected from all pads.
        bool TestPulse(uint16_t channel);

    private:
        // The two hardware time bases are shared by GPIO interrupts and pulse outputs.
        inline static EmbeddedIOServices::ITimerService *_timer = nullptr;
        inline static uint32_t _offset[2]{};
        inline static uint32_t _frequency = 0;
        uint32_t _claimed[2]{};
        uint32_t _inverted[2]{};
        uint32_t _pwm[2]{};
        uint8_t _queueSlots = 0;
        bool _inputFailed = false;
        bool StartInput(uint16_t channel, unsigned function, unsigned offset);
        unsigned FindSlot(unsigned &slots) const;
        bool Claimed(uint16_t channel) const;
    };
}
