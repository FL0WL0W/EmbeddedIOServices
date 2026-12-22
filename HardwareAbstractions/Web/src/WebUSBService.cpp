#include "WebUSBService.h"
#include "CommunicationService_GSUSB.h"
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
CommunicationService_GSUSB::Completion Done(val callback) {
    return [callback](std::string error) { callback(error); };
}
}

uint32_t WebUSBService::Add(Completion completion) {
    const auto id = _nextId++;
    _pending.emplace(id, std::move(completion));
    return id;
}
bool WebUSBService::Ready() const { return _host.call<bool>("Ready"); }
void WebUSBService::Open(USBDeviceFilter filter, Completion completion) {
    _host.call<void>("Open", Add(std::move(completion)), filter.VendorId, filter.ProductId, filter.InterfaceClass);
}
void WebUSBService::ControlIn(USBControlRequest request, size_t length, Completion completion) {
    _host.call<void>("ControlIn", Add(std::move(completion)), Setup(request), length);
}
void WebUSBService::ControlOut(USBControlRequest request, std::vector<uint8_t> data, Completion completion) {
    _host.call<void>("ControlOut", Add(std::move(completion)), Setup(request), Bytes(data));
}
void WebUSBService::BulkIn(uint8_t endpoint, size_t length, Completion completion) {
    _host.call<void>("BulkIn", Add(std::move(completion)), endpoint, length);
}
void WebUSBService::BulkOut(uint8_t endpoint, std::vector<uint8_t> data, Completion completion) {
    _host.call<void>("BulkOut", Add(std::move(completion)), endpoint, Bytes(data));
}
void WebUSBService::Close(Completion completion) {
    _host.call<void>("Close", Add(std::move(completion)));
}
void WebUSBService::Complete(uint32_t id, val input) {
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

void BindUSBServices() {
    class_<IUSBService>("IUSBService");
    class_<WebUSBService, base<IUSBService>>("WebUSBService")
        .constructor<val>()
        .function("Complete", &WebUSBService::Complete);
    class_<CommunicationService_GSUSB, base<ICommunicationService>>("CommunicationService_GSUSB")
        .constructor(+[](IUSBService *usb) { return new CommunicationService_GSUSB(usb); }, allow_raw_pointers())
        .function("Error", &CommunicationService_GSUSB::Error)
        .function("PendingWrites", &CommunicationService_GSUSB::PendingWrites)
        .function("Stats", optional_override([](CommunicationService_GSUSB &service) {
            const auto &stats = service.Stats();
            val out = val::object();
            out.set("sent", stats.Sent);
            out.set("received", stats.Received);
            out.set("echoes", stats.Echoes);
            out.set("flowControls", stats.FlowControls);
            out.set("writesCompleted", stats.WritesCompleted);
            return out;
        }))
        .function("Flush", optional_override([](CommunicationService_GSUSB &service, val callback) {
            service.Flush(Done(callback));
        }))
        .function("SetErrorHandler", optional_override([](CommunicationService_GSUSB &service, val callback) {
            service.SetErrorHandler(Done(callback));
        }))
        .function("Connect", optional_override([](CommunicationService_GSUSB &service, val callback) {
            service.Connect(Done(callback));
        }))
        .function("Configure", optional_override([](CommunicationService_GSUSB &service, uint32_t rate, bool oneShot, bool recovery, val callback) {
            service.Configure(rate, oneShot, recovery, Done(callback));
        }))
        .function("StopCAN", optional_override([](CommunicationService_GSUSB &service, val callback) {
            service.StopCAN(Done(callback));
        }))
        .function("Close", optional_override([](CommunicationService_GSUSB &service, val callback) {
            service.Close(Done(callback));
        }))
        .function("SendAsync", optional_override([](CommunicationService_GSUSB &service, val bytes, val callback) {
            service.SendAsync(convertJSArrayToNumberVector<uint8_t>(bytes), Done(callback));
        }));
    function("GSUSBBitTiming", +[](val bytes, uint32_t rate, bool recovery) {
        std::vector<uint8_t> timing;
        auto error = CommunicationService_GSUSB::BitTiming(convertJSArrayToNumberVector<uint8_t>(bytes), rate, recovery, timing);
        val result = val::object();
        result.set("error", error);
        result.set("data", Bytes(timing).call<val>("slice"));
        return result;
    });
}
}
