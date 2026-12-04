#ifndef MPC56X_CAN_SERVICE_H
#define MPC56X_CAN_SERVICE_H

#include "ICANService.h"
#include "MPC56x.h"

namespace MPC56x
{
    enum class CANBaudRate : std::uint32_t
    { Kbps125 = 125000, Kbps250 = 250000, Kbps500 = 500000, Mbps1 = 1000000 };

    // Single-threaded polling service. Bus numbers 0, 1, 2 select A, B, C.
    // CAN C pin multiplexing must be established by the board/loader.
    class MPC56xCANService final : public EmbeddedIOServices::ICANService
    {
        struct TransmitQueue
        {
            EmbeddedIOServices::can_send_completion_callback_t Callbacks[8];
            std::uint8_t Head = 0, Tail = 0, Count = 0;
            bool Initialized = false;
            std::uint32_t OverflowCount = 0;
        };
        TransmitQueue _queues[3];
        MPC56xCANService() = default;
    public:
        static MPC56xCANService& Instance()
        {
            static MPC56xCANService instance;
            return instance;
        }
        // systemClockHz is the actual IMB3 clock inherited from the loader.
        bool Initialize(CANModule module, std::uint32_t systemClockHz,
            CANBaudRate baudRate = CANBaudRate::Kbps500,
            bool preserveBootloaderConfiguration = false);
        void Poll(CANModule module);
        void Send(EmbeddedIOServices::CANIdentifier_t identifier,
            EmbeddedIOServices::CANData_t data, std::uint8_t dataLength,
            EmbeddedIOServices::can_send_completion_callback_t completion = nullptr) override;
    };
}
#endif
