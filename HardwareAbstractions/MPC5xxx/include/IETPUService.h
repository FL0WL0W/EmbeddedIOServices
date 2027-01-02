#pragma once

#include "ITimerService.h"

namespace MPC5xxx
{
    // Channels 0..31 are engine A, 32..63 are engine B. All public times
    // use the synchronized timer's ticks, including executed edge captures.
    class IETPUService
    {
    public:
        using Tick = EmbeddedIOServices::tick_t;
        enum class Mode { ConstantPulseWidth, PreciseTimestamp, RefreshDeadline };
        // A submission replaces the remaining queue. All following pulses
        // share the same dwell bounds and have absolute timer timestamps.
        static constexpr unsigned MaxFollowing = 8;
        struct Edges
        {
            Tick On;
            Tick Off;
        };
        struct Pulse
        {
            Tick On;
            Tick Off;
            Tick MinimumWidth;
            Tick MaximumWidth;
            Mode Timing;
        };
        struct Capture
        {
            Tick On;
            Tick Off;
            uint32_t Sequence; // Incremented at each edge. Odd while active.
            // Queued channels can start the next pulse before the host reads Off.
            Tick CompletedOn = 0;
            bool Active() const { return Sequence & 1U; }
        };

        virtual ~IETPUService() = default;
        virtual bool Synchronize(EmbeddedIOServices::ITimerService &timer) = 0;
        virtual bool Write(uint16_t channel, bool high) = 0;
        virtual bool Read(uint16_t channel) const = 0;
        virtual bool InitPWMInput(uint16_t channel, float minFrequency) = 0;
        virtual bool WritePWM(uint16_t channel, float period, float width) = 0;
        virtual void ReadPWM(uint16_t channel, float &period, float &width) const = 0;

        virtual bool Acquire(uint16_t channel, bool activeLow, unsigned following = 0) = 0;
        virtual void Release(uint16_t channel) = 0;
        virtual Capture Captures(uint16_t channel) const = 0;
        // Reject a stale update if an edge occurred since reading Captures.
        // While active, preserve the captured start and update the closing
        // edge and tail. Cancel drops the tail and lets that pulse finish.
        virtual bool Schedule(uint16_t channel, uint32_t sequence, const Pulse &pulse,
                              const Edges *next = nullptr, unsigned count = 0) = 0;
        virtual void Cancel(uint16_t channel) = 0;
    };
}
