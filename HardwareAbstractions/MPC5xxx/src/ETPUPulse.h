#pragma once

#include <cstdint>

// eTPU1, standard entry table, function 3 in the unused part of Set 1.
// Word addresses and field encodings follow ETPURM chapters 7 and 9.
// ME=0 keeps a match from racing its own thread. The host owns the command
// until HSR clears. Only the eTPU writes live parameters and edge captures.
namespace MPC5xxx::PulseCode
{
    enum Parameter
    {
        Start, End, Minimum, Maximum, Expected, Command,
        LiveEnd, LiveMinimum, LiveMaximum, Sequence, On, Off,
        PWMPeriod, PWMWidth, FrameWords
    };
    enum Action { Cancel, Arm, Adjust, Extend };
    constexpr unsigned Function = 3;
    constexpr unsigned Submit = 5;
    constexpr unsigned Low = 6;
    constexpr unsigned High = 7;

    // Formats D2 (transfer a 24-bit parameter via P), B7 (24-bit ALU)
    // and E4 (absolute branch, flush delay slot).
    constexpr uint32_t Load(Parameter p) { return 0xcfeffa80 | p; }
    constexpr uint32_t Store(Parameter p) { return 0xcffffa80 | p; }
    constexpr uint32_t Clear(Parameter p) { return 0xcffffa00 | p; }
    enum Source { ERTB = 3, P = 8, A = 9, ERTA = 14, Zero = 15 };
    enum Destination { ToA, ToSR, ToERTA, ToERTB, ToDIOB, ToP = 7, Discard = 15 };
    constexpr uint32_t Move(Source s, Destination d)
    {
        return 0x7ff00fff | (s << 16) | (d << 12);
    }
    constexpr uint32_t Increment = Move(P, ToP) & ~(1u << 25);
    constexpr uint32_t Compare = 0x7c19fffb; // flags from A - P
    constexpr uint32_t Subtract = 0x7c380ffb; // A = P - A
    constexpr uint32_t Add = 0x7f383fff; // ERTB = P + A
    constexpr uint32_t Stop = 0x6fffffff;
    constexpr uint32_t Disable = 0x7ffffffd; // clear both MRLE
    constexpr uint32_t MatchA = Move(P, ToERTA) & ~0x10000180u;
    constexpr uint32_t MatchB = Move(P, ToERTB) & ~0x10000060u;
    enum Condition { Negative = 1, Equal = 3, PendingA = 10, PendingB = 11, Never = 31 };
    constexpr uint32_t Branch(Condition test, unsigned target, bool truth = true)
    {
        return 0xf000001f | (test << 22) | (truth << 19) | (target << 5);
    }

    constexpr unsigned Base = 0x510;
    constexpr unsigned InitLow = Base;
    constexpr unsigned InitHigh = InitLow + 3;
    constexpr unsigned Init = InitHigh + 2;
    constexpr unsigned Done = Init + 4;
    constexpr unsigned Request = Done + 1;
    constexpr unsigned Refresh = Request + 23;
    constexpr unsigned Disarm = Refresh + 2;
    constexpr unsigned SetStart = Disarm + 1;
    constexpr unsigned Rise = SetStart + 2;
    constexpr unsigned Fall = Rise + 6;
    constexpr unsigned Clamp = Fall + 6;
    constexpr unsigned UseMinimum = Clamp + 11;
    constexpr unsigned UseWidth = UseMinimum + 1;

    constexpr uint32_t Code[] = {
        // Enable output buffer and drive inactive before selecting TCR1.
        0x4ff8fdfe, 0x49500fff, Branch(Never, Init, false), // A high, B low
        0x4ff8fbfe, 0x4a300fff,                            // A low, B high
        Disable,
        0x581ff6a5, // no transitions, clear link and matches, either match nonblocking
        0xdf27fa80, // D6: enable match service, clear transition latches
        Clear(Sequence),
        Stop,

        // A pending edge wins over an HSR. A completed edge changes Sequence
        // and also invalidates a command prepared from the previous capture.
        Branch(PendingA, Done), Branch(PendingB, Done),
        Load(Expected), Move(P, ToA), Load(Sequence), Compare, Branch(Equal, Done, false),
        Load(Command), Move(P, ToA) & ~4u, Branch(Equal, Disarm),
        Load(End), Store(LiveEnd),
        Load(Minimum), Store(LiveMinimum),
        Load(Maximum), Store(LiveMaximum),
        Move(Zero, ToP), Increment, Compare, Branch(Equal, SetStart),
        Increment, Compare,
        Branch(Equal, Clamp),
        // Extend uses a rolling deadline for continuous duty.
        Load(LiveEnd), MatchB,
        Disable & ~0x10000000u,
        Load(Start), MatchA,

        // Capture the actual start, including a late greater-or-equal match.
        Move(ERTA, ToP) & ~0x100u, Store(On),
        Load(Sequence), Increment, Store(Sequence),
        Branch(Never, Clamp, false),
        Move(ERTB, ToP) & ~0x40u, Store(Off),
        Load(Sequence), Increment, Store(Sequence), Stop,

        // Bound (target - actual) before programming B. Equal min/max
        // produces a constant width regardless of the lateness of A.
        Load(On), Move(P, ToA), Load(LiveEnd), Subtract,
        Load(LiveMinimum), Compare, Branch(Negative, UseMinimum),
        Load(LiveMaximum), Compare, Branch(Negative, Refresh),
        Branch(Never, UseWidth, false),
        Load(LiveMinimum),
        Move(P, ToA), Load(On), Add & ~0x10000060u
    };

    static_assert(Code[Request - Base] == Branch(PendingA, Done));
    static_assert(Code[Disarm - Base] == (Disable & ~0x10000000u));
    static_assert(Code[Rise - Base + 1] == Store(On));
    static_assert(Code[Fall - Base + 1] == Store(Off));
    static_assert(Code[Clamp - Base] == Load(On));
    static_assert(UseWidth + 3 == Base + sizeof(Code) / sizeof(*Code));

    constexpr unsigned Entry(unsigned index)
    {
        if (index == 7) return Request;
        if (index == 8) return InitLow;
        if (index == 9) return InitHigh;
        if (index >= 12 && index < 16) return Fall;
        if (index >= 16 && index < 20) return Rise;
        return InitLow;
    }
}
