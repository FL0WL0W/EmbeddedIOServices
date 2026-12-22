#pragma once
#include "IUSBHostService.h"
#include <emscripten/val.h>
#include <map>

namespace EmbeddedIOServices {

class WebUSBHostService final : public IUSBHostService {
public:
    explicit WebUSBHostService(emscripten::val host) : _host(std::move(host)) {}
    bool Ready() const override;
    void Open(USBDeviceFilter filter, Completion completion) override;
    void ControlIn(USBControlRequest request, size_t length, Completion completion) override;
    void ControlOut(USBControlRequest request, std::vector<uint8_t> data, Completion completion) override;
    void BulkIn(uint8_t endpoint, size_t length, Completion completion) override;
    void BulkOut(uint8_t endpoint, std::vector<uint8_t> data, Completion completion) override;
    void Close(Completion completion) override;
    void Complete(uint32_t id, emscripten::val result);

private:
    emscripten::val _host;
    uint32_t _nextId = 0;
    std::map<uint32_t, Completion> _pending;
    uint32_t Add(Completion completion);
};

// Register the generic USB host interface and WebUSB implementation.
void BindUSBHostServices();

}
