#ifndef CANSERVICE_SLCAN_H
#define CANSERVICE_SLCAN_H

#include "ICANService.h"

namespace EmbeddedIOServices
{
    class CANService_SLCAN final : public ICANService
    {
    private:
        ICommunicationService * const _communicationService;
        communication_receive_callback_id_t _receiveCallbackID = 0;
    public:
        explicit CANService_SLCAN(ICommunicationService *transport);
        ~CANService_SLCAN() override;

        bool Initialize(uint32_t bitRate = 500000);
        bool Ready() override { return _communicationService->Ready(); }
        void Send(CANIdentifier_t identifier, CANData_t data, uint8_t dataLength, can_send_completion_callback_t completion = nullptr) override;
    };
}
#endif
