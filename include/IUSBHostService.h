#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace EmbeddedIOServices {

struct USBDeviceFilter {
    uint16_t VendorId;
    uint16_t ProductId;
    uint8_t InterfaceClass;
};

struct USBInterface {
    uint8_t Number = 0;
    uint8_t InputEndpoint = 0;
    uint16_t InputPacketSize = 0;
    uint8_t OutputEndpoint = 0;
};

struct USBControlRequest {
    enum class Type { Standard, Class, Vendor };
    enum class Recipient { Device, Interface, Endpoint, Other };
    Type RequestType;
    Recipient RequestRecipient;
    uint8_t Request;
    uint16_t Value;
    uint16_t Index;
};

struct USBTransferResult {
    std::string Error;
    std::vector<uint8_t> Data;
    size_t Transferred = 0;
    USBInterface Interface;
    bool Ok() const { return Error.empty(); }
};

// Asynchronous USB host interface. The platform owns the USB device and
// completes operations on its service/event-loop context, in serialized
// callbacks. TransferOut takes ownership of its bytes until completion.
// Endpoint numbers omit the direction bit. Open selects and claims the
// matching bulk interface. Close cancels outstanding operations and completes
// only after their callbacks have run, so clients can then be destroyed.
class IUSBHostService {
public:
    using Completion = std::function<void(USBTransferResult)>;
    virtual ~IUSBHostService() = default;
    virtual bool Ready() const = 0;
    virtual void Open(USBDeviceFilter filter, Completion completion) = 0;
    virtual void ControlIn(USBControlRequest request, size_t length, Completion completion) = 0;
    virtual void ControlOut(USBControlRequest request, std::vector<uint8_t> data, Completion completion) = 0;
    virtual void BulkIn(uint8_t endpoint, size_t length, Completion completion) = 0;
    virtual void BulkOut(uint8_t endpoint, std::vector<uint8_t> data, Completion completion) = 0;
    virtual void Close(Completion completion) = 0;
};

}
