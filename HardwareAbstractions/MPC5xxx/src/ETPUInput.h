#pragma once

#include "ETPUPulse.h"
#include "ETPUTimeBase.h"
#include "ISENTService.h"
#include <iterator>

// Standard entry table, single match / single transition. The GPIO init
// threads select TCR1 and disable the output buffer. No host edge interrupts.
namespace MPC5xxx::InputCode
{
    using namespace PulseCode;
    constexpr unsigned PWM = 10;
    constexpr unsigned SENT = 11;
    constexpr unsigned Address = Base + Code.size() + 3; // after GPIO capture
    constexpr auto SampledHigh = static_cast<Condition>(16); // PSS at thread entry
    constexpr uint32_t ClearTransition = 1u << 20;
    constexpr uint32_t Finish = Stop & ~ClearTransition;
    constexpr uint32_t Expire = Finish & ~0x102u; // clear MRL_A and disable matches
    constexpr uint32_t Reset(unsigned word) { return Store(word) & ~128u; }
    constexpr uint32_t Test = Move(P, ToA) & ~4u;
    constexpr uint32_t AddToMatch = (Add & ~(0x10000180u | ClearTransition | 0xf000u)) | (ToERTA << 12);

    // A sequence counter protects the last complete cycle. Timeout runs on
    // the eTPU even when the CPU doesn't read this input for many TCR1 wraps.
    enum Word : unsigned {
        Timeout, Revision, Valid, Started, Previous, Falling, SawFall, Begin, Middle, EndTick
    };
    constexpr unsigned PwmTimeout = Address + 1;
    constexpr unsigned Edge = PwmTimeout + 5;
    constexpr unsigned Rising = Edge + 6;
    constexpr uint32_t PwmCode[] = {
        Branch(PendingA, Edge, false),
        Reset(Valid), Reset(Started), Reset(SawFall), Disable, Expire,
        Branch(SampledHigh, Rising),
        Move(ERTA, ToP), Store(Falling), Load(Started), Store(SawFall), Finish,
        Load(Revision), Increment, Store(Revision),
        Load(Previous), Store(Begin), Load(Falling), Store(Middle),
        Move(ERTA, ToP), Store(Previous), Store(EndTick),
        Load(SawFall), Store(Valid), Reset(SawFall),
        Move(Zero, ToP), Increment, Store(Started),
        Load(Revision), Increment, Store(Revision),
        Load(Timeout), Move(P, ToA), Load(Previous), AddToMatch
    };

    inline bool ReadCycle(const volatile uint32_t *frame, uint32_t &period, uint32_t &high)
    {
        for (unsigned attempt = 0; attempt < 3; ++attempt) {
            const auto revision = frame[Revision];
            const auto start = frame[Begin];
            const auto mid = frame[Middle];
            const auto end = frame[EndTick];
            if (!frame[Valid]) return false;
            if ((revision & 1) || revision != frame[Revision]) continue;
            period = (end - start) & ETPUTimeBase::Mask;
            high = (mid - start) & ETPUTimeBase::Mask;
            return high && high < period && period <= frame[Timeout];
        }
        return false;
    }

    // SENT uses one 30-word extension. A falling edge completes one interval.
    // Count down through status, data and CRC into the private working area,
    // then publish all intervals together. A pause needs no special handling.
    enum SentWord : unsigned {
        MinSync = 5, MaxSync, Length, Legacy, Remaining, Interval,
        Sync, Working, PublishedSync = Working + 8, Published
    };
    constexpr unsigned SentAddress = Address + std::size(PwmCode);
    constexpr unsigned SentEdge = SentAddress + 5;
    constexpr unsigned CheckSync = SentEdge + 9;
    constexpr unsigned Nibble = CheckSync + 18;
    constexpr unsigned Save = Nibble + 21;
    constexpr unsigned Complete = Save + 7 * 3;
    constexpr auto SentProgram()
    {
        std::array<uint32_t, Complete - SentAddress + 29> code{};
        unsigned pc = 0;
        constexpr uint32_t start[] = {
            Branch(PendingA, SentEdge, false),
            Reset(Valid), Reset(Remaining), Reset(Started), Expire,
            Load(Started), Test, Branch(Equal, CheckSync, false),
            Move(Zero, ToP), Increment, Store(Started), Move(ERTA, ToP), Store(Previous),
            Finish,
            Load(Previous), Move(P, ToA), Move(ERTA, ToP), Store(Previous), Subtract,
            Move(A, ToP), Store(Interval), Load(MinSync), Compare, Branch(Negative, Nibble),
            Load(MaxSync), Compare, Branch(Negative, Nibble, false), Load(Length),
            Store(Remaining), Load(Interval), Store(Sync), Finish,
            Load(Remaining), Test, Branch(Equal, CheckSync - 1),
            Decrement, Store(Remaining), Branch(Equal, Complete),
        };
        for (auto word : start) code[pc++] = word;
        for (unsigned i = 1; i < 8; ++i) {
            code[pc++] = Decrement;
            code[pc++] = Branch(Equal, Save + (i - 1) * 3);
        }
        code[pc++] = Finish;
        for (unsigned i = 1; i < 8; ++i) {
            code[pc++] = Load(Interval);
            code[pc++] = Store(Working + i);
            code[pc++] = Finish;
        }
        constexpr uint32_t publish[] = {
            Load(Revision), Increment, Store(Revision),
            Load(Interval), Store(Published),
            Load(Sync), Store(PublishedSync), Store(Valid)
        };
        for (auto word : publish) code[pc++] = word;
        for (unsigned i = 1; i < 8; ++i) {
            code[pc++] = Load(Working + i);
            code[pc++] = Store(Published + i);
        }
        code[pc++] = Load(Revision);
        code[pc++] = Increment;
        code[pc++] = Store(Revision);
        code[pc++] = Load(Timeout);
        code[pc++] = Move(P, ToA);
        code[pc++] = Load(Previous);
        code[pc++] = AddToMatch;
        return code;
    }
    constexpr auto SentCode = SentProgram();
    static_assert(PwmCode[Rising - Address] == Load(Revision));
    static_assert(SentCode[CheckSync - SentAddress] == Load(Previous));
    static_assert(SentCode[Nibble - SentAddress] == Load(Remaining));
    static_assert(SentCode[Save - SentAddress] == Load(Interval));
    static_assert(SentCode[Complete - SentAddress] == Load(Revision));
    static_assert(SentCode.back() == AddToMatch);
    static_assert(Published + 8 <= QueueWords(4));

    // Service a stop request before reusing the frame. Setting CPR to zero
    // alone doesn't stop a running thread or cancel an armed timeout.
    constexpr unsigned HaltAddress = SentAddress + SentCode.size();
    constexpr uint32_t HaltCode[] = { Disable, 0x581ff6a5, Expire };

    using SentFrame = EmbeddedIOServices::ISENTService::Frame;

    inline SentFrame ReadFrame(const volatile uint32_t *frame)
    {
        constexpr uint8_t crc[] = {0,13,7,10,14,3,9,4,1,12,6,11,15,2,8,5};
        const unsigned length = frame[Length];
        if (length < 3 || length > 8) return {};
        for (unsigned attempt = 0; attempt < 3; ++attempt) {
            const auto revision = frame[Revision];
            const auto sync = frame[PublishedSync] & ETPUTimeBase::Mask;
            uint32_t intervals[8];
            for (unsigned i = 0; i < length; ++i)
                intervals[i] = frame[Published + length - 1 - i] & ETPUTimeBase::Mask;
            if (!frame[Valid]) return {};
            if ((revision & 1) || revision != frame[Revision]) continue;
            if (!sync || sync < frame[MinSync] || sync >= frame[MaxSync]) return {};
            SentFrame result{};
            uint8_t checksum = 5;
            for (unsigned i = 0; i < length; ++i) {
                const auto ticks = (intervals[i] * 56u + sync / 2) / sync;
                if (ticks < 12 || ticks > 27) return {};
                const uint8_t nibble = ticks - 12;
                if (!i) result.Status = nibble;
                else if (i + 1 == length) {
                    if (!frame[Legacy]) checksum = crc[checksum];
                    if (checksum != nibble) return {};
                    result.Valid = true;
                } else {
                    result.Data = (result.Data << 4) | nibble;
                    checksum = crc[checksum] ^ nibble;
                }
            }
            return result;
        }
        return {};
    }
}
