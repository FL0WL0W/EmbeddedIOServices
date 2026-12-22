#include "WebUSBHostService.h"
#include <emscripten/bind.h>

using namespace emscripten;
namespace EmbeddedIOServices {
namespace {
val Setup(USBControlRequest request) {
    const char *types[] = {"standard", "class", "vendor"};
    const char *recipients[] = {"device", "interface", "endpoint", "other"};
    val setup = val::object();
    setup.set("requestType", std::string(types[unsigned(request.RequestType)]));
    setup.set("recipient", std::string(recipients[unsigned(request.RequestRecipient)]));
    setup.set("request", request.Request);
    setup.set("value", request.Value);
    setup.set("index", request.Index);
    return setup;
}
val Bytes(const std::vector<uint8_t> &data) {
    return val(typed_memory_view(data.size(), data.data()));
}
}

uint32_t WebUSBHostService::Add(Completion completion) {
    const auto id = _nextId++;
    _pending.emplace(id, std::move(completion));
    return id;
}
bool WebUSBHostService::Ready() const { return _host.call<bool>("Ready"); }
void WebUSBHostService::Open(USBDeviceFilter filter, Completion completion) {
    _host.call<void>("Open", Add(std::move(completion)), filter.VendorId, filter.ProductId, filter.InterfaceClass);
}
void WebUSBHostService::ControlIn(USBControlRequest request, size_t length, Completion completion) {
    _host.call<void>("ControlIn", Add(std::move(completion)), Setup(request), length);
}
void WebUSBHostService::ControlOut(USBControlRequest request, std::vector<uint8_t> data, Completion completion) {
    _host.call<void>("ControlOut", Add(std::move(completion)), Setup(request), Bytes(data));
}
void WebUSBHostService::BulkIn(uint8_t endpoint, size_t length, Completion completion) {
    _host.call<void>("BulkIn", Add(std::move(completion)), endpoint, length);
}
void WebUSBHostService::BulkOut(uint8_t endpoint, std::vector<uint8_t> data, Completion completion) {
    _host.call<void>("BulkOut", Add(std::move(completion)), endpoint, Bytes(data));
}
void WebUSBHostService::Close(Completion completion) {
    _host.call<void>("Close", Add(std::move(completion)));
}
void WebUSBHostService::Complete(uint32_t id, val input) {
    auto it = _pending.find(id);
    if (it == _pending.end()) return;
    auto completion = std::move(it->second);
    _pending.erase(it);
    USBTransferResult result;
    if (!input["error"].isUndefined()) result.Error = input["error"].as<std::string>();
    if (!input["data"].isUndefined()) result.Data = convertJSArrayToNumberVector<uint8_t>(input["data"]);
    if (!input["transferred"].isUndefined()) result.Transferred = input["transferred"].as<size_t>();
    const auto iface = input["interface"];
    if (!iface.isUndefined()) {
        result.Interface = {iface["number"].as<uint8_t>(), iface["inputEndpoint"].as<uint8_t>(),
            iface["inputPacketSize"].as<uint16_t>(), iface["outputEndpoint"].as<uint8_t>()};
    }
    completion(std::move(result));
}

void BindUSBHostServices() {
    class_<IUSBHostService>("IUSBHostService");
    class_<WebUSBHostService, base<IUSBHostService>>("WebUSBHostService")
        .constructor<val>()
        .function("Complete", &WebUSBHostService::Complete);
}
}
