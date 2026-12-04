#include "MPC56xCANService.h"
#include <utility>

using namespace EmbeddedIOServices;
namespace MPC56x
{
    MPC56xCANService MPC56xCANService::_instance;
    namespace
    {
        // TouCAN flags are read-one/write-zero, unlike FlexCAN2's W1C flags.
        void ClearFlag(volatile TouCANRegisters& can, std::uint8_t mailbox)
        {
            (void)can.InterruptFlags;
            can.InterruptFlags = static_cast<std::uint16_t>(~(1U << mailbox));
        }
        bool WaitForFreeze(volatile TouCANRegisters& can, bool frozen)
        {
            for (std::uint32_t timeout = 1000000U; timeout != 0U; --timeout)
                if (((can.MCR & 0x0100U) != 0U) == frozen) return true;
            return false;
        }
    }
    bool MPC56xCANService::Initialize(CANModule module, std::uint32_t clock,
        CANBaudRate baudRate, bool preserveBootloaderConfiguration)
    {
        const auto bus = static_cast<std::uint8_t>(module);
        if (bus >= 3U || _queues[bus].Initialized) return false;
        // Prefer 16 time quanta; also accommodate clocks requiring 8..25 TQ.
        std::uint32_t prescaler = 0U, tq = 0U;
        for (std::uint32_t candidate = 25U; candidate >= 8U; --candidate)
        {
            const std::uint32_t divisor = static_cast<std::uint32_t>(baudRate) * candidate;
            if (clock != 0U && clock % divisor == 0U &&
                clock / divisor >= 1U && clock / divisor <= 256U)
            {
                tq = candidate;
                prescaler = clock / divisor;
                if (candidate == 16U) break;
            }
        }
        if (tq == 0U) return false;
        const std::uint32_t quarter = (tq + 3U) / 4U;
        const std::uint32_t phase2 = tq > 17U + quarter ? tq - 17U : quarter;
        const std::uint32_t phase1 = (tq - 1U - phase2) / 2U;
        const std::uint32_t propagation = tq - 1U - phase2 - phase1;
        auto& can = CANRegisters(module);
        can.MCR = static_cast<std::uint16_t>((can.MCR & ~0x8000U) | 0x5000U);
        if (!WaitForFreeze(can, true)) return false;
        can.InterruptMask = 0U;
        can.InterruptControl = 0U;
        if (preserveBootloaderConfiguration)
        {
            // Retain the loader's working pin drive, sampling, and bit timing.
            // Only the kernel's polled mailbox/error interrupt ownership changes.
            can.Control0 &= 0x3FU;
        }
        else
        {
            can.Control0 = 0U; // Normal polarity, CMOS drive, no error IRQs.
            can.Control1 = static_cast<std::uint8_t>(0x10U | (propagation - 1U));
            can.Prescaler = static_cast<std::uint8_t>(prescaler - 1U);
            can.Control2 = static_cast<std::uint8_t>(((phase1 - 1U) << 3U) | (phase2 - 1U));
        }
        can.GlobalMaskHigh = can.GlobalMaskLow = 0U;
        can.Mask14High = can.Mask14Low = can.Mask15High = can.Mask15Low = 0U;
        for (std::uint8_t i = 0U; i < 16U; ++i)
        {
            auto& mb = can.Buffers[i];
            mb.ControlStatus = 0U;
            // Four standard RX buffers and four extended RX buffers.
            mb.IdentifierHigh = (i >= 4U && i < 8U) ? 0x0008U : 0U;
            mb.IdentifierLow = 0U;
            mb.ControlStatus = i < 8U ? 0x0040U : 0x0080U;
        }
        (void)can.InterruptFlags;
        can.InterruptFlags = 0U;
        can.MCR &= static_cast<std::uint16_t>(~0x1000U);
        if (!WaitForFreeze(can, false)) return false;
        _queues[bus].Initialized = true;
        return true;
    }
    void MPC56xCANService::Poll(CANModule module)
    {
        const auto bus = static_cast<std::uint8_t>(module);
        if (bus >= 3U || !_queues[bus].Initialized) return;
        auto& can = CANRegisters(module);
        auto& queue = _queues[bus];
        if (queue.Count != 0U && (can.InterruptFlags & (1U << (8U + queue.Head))) != 0U)
        {
            ClearFlag(can, 8U + queue.Head);
            auto callback = std::move(queue.Callbacks[queue.Head]);
            queue.Callbacks[queue.Head] = nullptr;
            queue.Head = (queue.Head + 1U) % 8U;
            --queue.Count;
            if (queue.Count != 0U)
            {
                auto& next = can.Buffers[8U + queue.Head];
                ClearFlag(can, 8U + queue.Head);
                next.ControlStatus = static_cast<std::uint16_t>(0x00C0U | (next.ControlStatus & 0xFU));
            }
            if (callback) callback();
        }
        const std::uint16_t pending = can.InterruptFlags & 0x00FFU;
        for (std::uint8_t i = 0U; i < 8U; ++i)
        {
            if ((pending & (1U << i)) == 0U) continue;
            auto& mb = can.Buffers[i];
            const auto cs = mb.ControlStatus; // Locks buffer; don't read reserved word.
            if ((cs & 0x0010U) != 0U) continue; // BUSY: retry next poll.
            const auto high = mb.IdentifierHigh;
            const auto low = mb.IdentifierLow;
            CANData_t data = {};
            for (std::uint8_t j = 0U; j < 8U; ++j) data.Data[j] = mb.Data[j];
            const bool extended = (high & 8U) != 0U;
            const CANIdentifier_t id = {
                extended ? ((std::uint32_t(high >> 5U) << 18U) |
                    (std::uint32_t(high & 7U) << 15U) | (low >> 1U)) : std::uint32_t(high >> 5U), bus};
            ClearFlag(can, i);
            mb.ControlStatus = 0x0040U;
            (void)can.Timer; // Unlock before invoking protocol callbacks.
            if ((extended ? (low & 1U) : (high & 0x10U)) == 0U)
                Receive(id, data, (cs & 0xFU) > 8U ? 8U : (cs & 0xFU));
        }
    }
    void MPC56xCANService::Send(CANIdentifier_t id, CANData_t data,
        std::uint8_t length, can_send_completion_callback_t completion)
    {
        const auto bus = id.CANBusNumber;
        if (bus >= 3U || !_queues[bus].Initialized) return;
        auto& queue = _queues[bus];
        if (queue.Count == 8U) { ++queue.OverflowCount; return; }
        auto& can = CANRegisters(static_cast<CANModule>(bus));
        const auto slot = queue.Tail;
        auto& mb = can.Buffers[8U + slot];
        mb.ControlStatus = 0x0080U;
        const auto identifier = id.CANIdentifier;
        const bool extended = identifier > 0x7FFU;
        mb.IdentifierHigh = static_cast<std::uint16_t>(extended
            ? ((identifier >> 18U) << 5U) | 0x18U | ((identifier >> 15U) & 7U)
            : identifier << 5U);
        mb.IdentifierLow = extended ? static_cast<std::uint16_t>((identifier & 0x7FFFU) << 1U) : 0U;
        if (length > 8U) length = 8U;
        for (std::uint8_t i = 0U; i < length; ++i) mb.Data[i] = data.Data[i];
        queue.Callbacks[slot] = std::move(completion);
        queue.Tail = (queue.Tail + 1U) % 8U;
        const bool start = queue.Count++ == 0U;
        mb.ControlStatus = static_cast<std::uint16_t>(0x0080U | length);
        if (start)
        {
            ClearFlag(can, 8U + slot);
            mb.ControlStatus = static_cast<std::uint16_t>(0x00C0U | length);
        }
    }
}
