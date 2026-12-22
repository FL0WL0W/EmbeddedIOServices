#include "CANService_GSUSB.h"
#include "CommunicationService_ISOTP.h"
#include <cstring>

namespace EmbeddedIOServices {
namespace {
uint32_t ReadWord(const uint8_t *bytes) {
    return uint32_t(bytes[0]) | (uint32_t(bytes[1]) << 8) |
        (uint32_t(bytes[2]) << 16) | (uint32_t(bytes[3]) << 24);
}
void WriteWord(uint8_t *bytes, uint32_t value) {
    for (unsigned i = 0; i < 4; ++i) bytes[i] = uint8_t(value >> (8 * i));
}
}

CANService_GSUSB::CANService_GSUSB(ICommunicationService *transport, bool trackCompletions)
    : _transport(transport), _trackCompletions(trackCompletions) {
    _callback = transport->RegisterReceiveCallBack([this](auto *, const void *data, size_t length) -> size_t {
        if (length < 20) return 0;
        auto bytes = static_cast<const uint8_t *>(data);
        const uint32_t echo = ReadWord(bytes), id = ReadWord(bytes + 4);
        if (bytes[9] != 0 || bytes[8] > 8) return 20;
        if (echo != 0xFFFFFFFFU) {
            auto it = _completions.find(echo);
            if (it != _completions.end()) {
                auto completion = std::move(it->second);
                _completions.erase(it);
                completion();
            }
        } else if (!(id & 0x60000000U) && !(bytes[10] & 2)) {
            CANData_t frame{};
            std::memcpy(frame.Data, bytes + 12, bytes[8]);
            Receive({id & 0x1FFFFFFFU, 0}, frame, bytes[8]);
        }
        return 20;
    });
}

CANService_GSUSB::~CANService_GSUSB() {
    _transport->UnRegisterReceiveCallBack(_callback);
}

bool CANService_GSUSB::Ready() { return _transport->Ready(); }

ICommunicationService *CANService_GSUSB::GetISOTPService(CANIdentifier_t listenId, CANIdentifier_t transmitId,
                                                        ITimerService *timerService) {
    auto *service = static_cast<CommunicationService_ISOTP *>(
        ICANService::GetISOTPService(listenId, transmitId, timerService));
    // The legacy single-channel adapter has a shared 64-frame pool.
    service->SetReceiveFlowControl(16);
    service->SetTransmitWindow(10);
    service->SetReceiveDuplicateTolerance(true);
    return service;
}

void CANService_GSUSB::Send(CANIdentifier_t id, CANData_t data, uint8_t length,
                            can_send_completion_callback_t completion) {
    if (id.CANBusNumber != 0 || length > 8) return;
    uint32_t echo = _nextEcho++;
    if (_nextEcho == 0xFFFFFFFFU) _nextEcho = 0;
    uint32_t identifier = id.CANIdentifier | (id.CANIdentifier > 0x7FF ? 0x80000000U : 0);
    uint8_t frame[20]{};
    WriteWord(frame, echo);
    WriteWord(frame + 4, identifier);
    frame[8] = length;
    std::memcpy(frame + 12, data.Data, length);
    if (_trackCompletions && completion) _completions.emplace(echo, std::move(completion));
    _transport->Send(frame, sizeof(frame));
}
}
