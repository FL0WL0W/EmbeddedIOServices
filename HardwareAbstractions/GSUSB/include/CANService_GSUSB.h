#pragma once
#include "ICANService.h"
#include <map>

namespace EmbeddedIOServices {
class CANService_GSUSB final : public ICANService {
    ICommunicationService *_transport;
    communication_receive_callback_id_t _callback;
    uint32_t _nextEcho = 0;
    bool _trackCompletions;
    std::map<uint32_t, can_send_completion_callback_t> _completions;

public:
    explicit CANService_GSUSB(ICommunicationService *transport, bool trackCompletions = true);
    ~CANService_GSUSB() override;
    bool Ready() override;
    ICommunicationService *GetISOTPService(CANIdentifier_t listenId, CANIdentifier_t transmitId,
                                           ITimerService *timerService = nullptr) override;
    void Send(CANIdentifier_t id, CANData_t data, uint8_t length,
              can_send_completion_callback_t completion = nullptr) override;
};
}
