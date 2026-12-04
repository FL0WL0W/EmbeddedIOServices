#ifndef MPC56X_H
#define MPC56X_H

#include <cstddef>
#include <cstdint>

// MPC561RM Rev. 1.2, sections 15.6 and 16.7. Native big-endian accesses.
namespace MPC56x
{
    struct CANMessageBuffer
    {
        std::uint16_t ControlStatus;
        std::uint16_t IdentifierHigh;
        std::uint16_t IdentifierLow;
        std::uint8_t Data[8];
        std::uint16_t Reserved;
    };
    struct TouCANRegisters
    {
        std::uint16_t MCR, Test, InterruptControl;
        std::uint8_t Control0, Control1, Prescaler, Control2;
        std::uint16_t Timer;
        std::uint8_t Reserved0[4];
        std::uint16_t GlobalMaskHigh, GlobalMaskLow;
        std::uint16_t Mask14High, Mask14Low, Mask15High, Mask15Low;
        std::uint8_t Reserved1[4];
        std::uint16_t ErrorStatus, InterruptMask, InterruptFlags, ErrorCounters;
        std::uint8_t Reserved2[0x58];
        CANMessageBuffer Buffers[16];
    };
    struct QSMCMRegisters
    {
        std::uint16_t MCR, Test, SCIInterruptLevel, SPIInterruptLevel;
        std::uint8_t Reserved0[0x0C];
        std::uint16_t Port;
        std::uint8_t PinAssignment, DataDirection;
        std::uint16_t Control0, Control1, Control2;
        std::uint8_t Control3, Status;
        std::uint8_t Reserved1[0x120];
        std::uint16_t Receive[32], Transmit[32];
        std::uint8_t Command[32];
    };
    static_assert(sizeof(CANMessageBuffer) == 16U);
    static_assert(offsetof(TouCANRegisters, InterruptFlags) == 0x24U);
    static_assert(offsetof(TouCANRegisters, Buffers) == 0x80U);
    static_assert(offsetof(QSMCMRegisters, Control0) == 0x18U);
    static_assert(offsetof(QSMCMRegisters, Receive) == 0x140U);
    static_assert(offsetof(QSMCMRegisters, Command) == 0x1C0U);

    enum class CANModule : std::uint8_t { A, B, C };
    inline volatile TouCANRegisters& CANRegisters(CANModule module)
    {
        return *reinterpret_cast<volatile TouCANRegisters*>(
            0x00307080U + static_cast<std::uint32_t>(module) * 0x400U);
    }
    inline volatile QSMCMRegisters& QSMCM()
    {
        return *reinterpret_cast<volatile QSMCMRegisters*>(0x00305000U);
    }
}
#endif
