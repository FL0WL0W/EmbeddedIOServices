#pragma once

#include <array>
#include <cstdint>

// eTPU1, standard entry table, functions 3 and 4 in the unused part of Set 1.
// Word addresses and field encodings follow ETPURM chapters 7 and 9.
// ME=0 keeps a match from racing its own thread. The host owns the command
// until HSR clears. Only the eTPU writes live parameters and edge captures.
namespace MPC5xxx::PulseCode
{
    enum Parameter
    {
        Start, End, Minimum, Maximum, Expected, Command,
        LiveEnd, LiveMinimum, LiveMaximum, Sequence, On, Off,
        FrameWords,
        // Set 1 PWM uses six words and never runs alongside the pulse code.
        PWMPeriod = On, PWMWidth = Off,
        CompletedOn = FrameWords, LiveCount, Start1, End1, LiveStart1, LiveEnd1
    };
    enum Action { Cancel, Arm, Adjust, Extend };
    // Reserve bit 0 for an in-progress write of the completed tick pair.
    // The public sequence counts edges, with odd values indicating active.
    constexpr uint32_t RawSequence(uint32_t edges) { return (edges << 1) & 0xffffff; }
    // A cancellation targets idle, including when a fall is being published.
    constexpr uint32_t IdleSequence(uint32_t raw) { return (raw + 2u) & 0xfffffcu; }
    constexpr unsigned Function = 3;
    constexpr unsigned QueueFunction = 4;
    constexpr unsigned MaxFollowing = 8;
    constexpr unsigned QueueWords(unsigned following) { return Start1 + 4 * following; }
    // Keep the 30-word four-entry queue. The sign distinguishes adjust
    // from arm, and a magnitude of one means no following pulses.
    constexpr uint32_t QueueCommand(bool active, unsigned following)
    {
        return active ? 0xffffffu - following : 1u + following;
    }
    constexpr unsigned Submit = 5;
    constexpr unsigned Low = 6;
    constexpr unsigned High = 7;

    // Formats D2 (transfer a 24-bit parameter via P), B7 (24-bit ALU)
    // and E4 (absolute branch, flush delay slot).
    constexpr uint32_t Load(unsigned p) { return 0xcfeffa80 | p; }
    constexpr uint32_t Store(unsigned p) { return 0xcffffa80 | p; }
    constexpr uint32_t Clear(Parameter p) { return 0xcffffa00 | p; }
    enum Source { ERTB = 3, P = 8, A = 9, ERTA = 14, Zero = 15 };
    enum Destination { ToA, ToSR, ToERTA, ToERTB, ToDIOB, ToP = 7, Discard = 15 };
    constexpr uint32_t Move(Source s, Destination d)
    {
        return 0x7ff00fff | (s << 16) | (d << 12);
    }
    constexpr uint32_t Increment = Move(P, ToP) & ~(1u << 25);
    constexpr uint32_t Decrement = Move(P, ToP) & ~(1u << 24) & ~4u; // P + ~0, set flags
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
    constexpr unsigned Fall = Rise + 7;
    constexpr unsigned Clamp = Fall + 7;
    constexpr unsigned UseMinimum = Clamp + 11;
    constexpr unsigned UseWidth = UseMinimum + 1;

    constexpr uint32_t Single[] = {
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
        Load(Sequence), Increment, Increment, Store(Sequence),
        Branch(Never, Clamp, false),
        Move(ERTB, ToP) & ~0x40u, Store(Off),
        Load(Sequence), Increment, Increment, Store(Sequence), Stop,

        // Bound (target - actual) before programming B. Equal min/max
        // produces a constant width regardless of the lateness of A.
        Load(On), Move(P, ToA), Load(LiveEnd), Subtract,
        Load(LiveMinimum), Compare, Branch(Negative, UseMinimum),
        Load(LiveMaximum), Compare, Branch(Negative, Refresh),
        Branch(Never, UseWidth, false),
        Load(LiveMinimum),
        Move(P, ToA), Load(On), Add & ~0x10000060u
    };

    static_assert(Single[Request - Base] == Branch(PendingA, Done));
    static_assert(Single[Disarm - Base] == (Disable & ~0x10000000u));
    static_assert(Single[Rise - Base + 1] == Store(On));
    static_assert(Single[Fall - Base + 1] == Store(Off));
    static_assert(Single[Clamp - Base] == Load(On));
    static_assert(UseWidth + 3 == Base + sizeof(Single) / sizeof(*Single));

    // Queued channels share the original init, rise and dwell clamp.
    // Unlike a normal pulse their parameter frame includes staging and live
    // edge pairs. Never access a slot beyond the count sent by the host.
    constexpr unsigned QueueRequest = UseWidth + 3;
    constexpr unsigned QueueSubmit = QueueRequest + 12;
    constexpr unsigned Copy = QueueSubmit + 17;
    constexpr unsigned Apply = Copy + 8 * MaxFollowing;
    constexpr unsigned QueueFall = Apply + 8;
    constexpr unsigned Select = QueueFall + 16;
    constexpr unsigned ArmSlot = Select + 2 * (MaxFollowing - 1);

    constexpr auto BuildCode()
    {
        std::array<uint32_t, ArmSlot + 4 * MaxFollowing - Base> code{};
        unsigned pc = 0;
        for (auto word : Single) code[pc++] = word;
        constexpr uint32_t request[] = {
            // Cancel always discards the tail. Only disable the compares
            // if the channel is still idle at the expected even sequence.
            Load(Command), Move(P, ToA) & ~4u, Branch(Equal, QueueSubmit, false),
            Clear(LiveCount), Branch(PendingA, Done), Branch(PendingB, Done),
            Load(Expected), Move(P, ToA), Load(Sequence), Compare, Branch(Equal, Disarm), Stop,
            Branch(PendingA, Done), Branch(PendingB, Done),
            Load(Expected), Move(P, ToA), Load(Sequence), Compare, Branch(Equal, Done, false),
            // P = abs(command) - 1, with A holding the copy count.
            Load(Command), Move(P, ToA) & ~4u, Branch(Negative, Copy - 4, false),
            Move(Zero, ToP), Subtract, Move(A, ToP),
            Decrement, Store(LiveCount), Branch(Equal, Apply), Move(P, ToA)
        };
        for (auto word : request) code[pc++] = word;
        for (unsigned i = 0; i < MaxFollowing; ++i)
        {
            const unsigned offset = 4 * i;
            code[pc++] = Load(Start1 + offset);
            code[pc++] = Store(LiveStart1 + offset);
            code[pc++] = Load(End1 + offset);
            code[pc++] = Store(LiveEnd1 + offset);
            code[pc++] = Move(A, ToP);
            code[pc++] = Decrement;
            code[pc++] = Branch(Equal, Apply);
            code[pc++] = Move(P, ToA);
        }
        // Restore Arm (1) or Adjust (2) in A for the shared request path.
        code[pc++] = Load(Command);
        code[pc++] = Move(P, ToA) & ~4u;
        code[pc++] = Move(Zero, ToP);
        code[pc++] = Increment;
        code[pc++] = Branch(Negative, Apply + 6, false);
        code[pc++] = Increment;
        code[pc++] = Move(P, ToA);
        code[pc++] = Branch(Never, Request + 10, false); // load live end and limits
        constexpr uint32_t fall[] = {
            Load(Sequence), Increment, Store(Sequence),
            Load(On), Store(CompletedOn),
            Move(ERTB, ToP) & ~0x40u, Store(Off),
            Load(Sequence), Increment, Store(Sequence),
            Load(LiveCount), Move(P, ToA) & ~4u, Branch(Equal, Done),
            Decrement, Store(LiveCount), Branch(Equal, ArmSlot)
        };
        for (auto word : fall) code[pc++] = word;
        // Reverse order gives a constant-size pop with no parameter shifts.
        for (unsigned i = 1; i < MaxFollowing; ++i)
        {
            code[pc++] = Decrement;
            code[pc++] = Branch(Equal, ArmSlot + 4 * i);
        }
        for (unsigned i = 0; i < MaxFollowing; ++i)
        {
            code[pc++] = Load(LiveEnd1 + 4 * i);
            code[pc++] = Store(LiveEnd);
            code[pc++] = Load(LiveStart1 + 4 * i);
            code[pc++] = MatchA;
        }
        return code;
    }
    constexpr auto Code = BuildCode();
    static_assert(Code[Request + 10 - Base] == Load(End));
    static_assert(Code[QueueSubmit - Base] == Branch(PendingA, Done));
    static_assert(Code[Copy - Base] == Load(Start1));
    static_assert(Code[QueueFall - Base + 4] == Store(CompletedOn) && Code[QueueFall - Base + 6] == Store(Off));
    static_assert(Code[ArmSlot - Base] == Load(LiveEnd1));
    static_assert(Code.back() == MatchA);

    constexpr unsigned Entry(unsigned index, bool queued = false)
    {
        if (index == 7) return queued ? QueueRequest : Request;
        if (index == 8) return InitLow;
        if (index == 9) return InitHigh;
        if (index >= 12 && index < 16) return queued ? QueueFall : Fall;
        if (index >= 16 && index < 20) return Rise;
        return InitLow;
    }
}
