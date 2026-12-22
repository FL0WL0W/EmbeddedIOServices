#pragma once
#include "ICommunicationService.h"
#include "IUSBHostService.h"
#include <deque>

namespace EmbeddedIOServices {

// Handles the gs_usb device protocol over any USB host implementation.
// The byte-oriented interface carries classic 20-byte gs_usb host frames.
class CommunicationService_GSUSB final : public ICommunicationService {
public:
    using Completion = std::function<void(std::string)>;
    static constexpr size_t FrameSize = 20;
    static constexpr size_t ReadsInFlight = 16;
    static constexpr size_t WritesInFlight = 10;
    static constexpr USBDeviceFilter Filter{0x1D50, 0x606F, 0xFF};

    struct Counters {
        uint32_t Sent = 0, Received = 0, Echoes = 0, FlowControls = 0, WritesCompleted = 0;
    };

    explicit CommunicationService_GSUSB(IUSBHostService *usb) : _usb(usb) {}
    bool Ready() override;
    const std::string &Error() const { return _error; }
    size_t PendingWrites() const { return _activeWrites + _writes.size(); }
    const Counters &Stats() const { return _counters; }
    void Flush(Completion completion);
    void SetErrorHandler(Completion handler) { _errorHandler = std::move(handler); }
    void Connect(Completion completion);
    void Configure(uint32_t bitRate, bool oneShot, bool recovery, Completion completion);
    void StopCAN(Completion completion);
    void Close(Completion completion);
    void Send(const void *data, size_t length) override;
    void SendAsync(std::vector<uint8_t> data, Completion completion);
    static std::string BitTiming(const std::vector<uint8_t> &constraints, uint32_t bitRate,
                                 bool recovery, std::vector<uint8_t> &timing);

private:
    struct Write {
        std::vector<uint8_t> Data;
        Completion Done;
    };
    IUSBHostService *_usb;
    USBInterface _interface;
    bool _opened = false, _started = false, _closing = false;
    std::string _error;
    Completion _errorHandler, _drained;
    std::deque<Write> _writes;
    size_t _activeWrites = 0;
    Counters _counters;
    size_t _nextRead = 0, _expectedRead = 0;
    std::map<size_t, USBTransferResult> _reads;

    void Fail(std::string error);
    USBControlRequest Setup(uint8_t request) const;
    void ControlOut(uint8_t request, std::vector<uint8_t> data, Completion completion);
    void SubmitRead();
    void PumpWrites();
    void DrainWrites(Completion completion);
};

}
