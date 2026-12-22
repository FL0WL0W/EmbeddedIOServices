#include "GSUSBBindings.h"
#include "CommunicationService_GSUSB.h"
#include <emscripten/bind.h>

using namespace emscripten;
namespace EmbeddedIOServices {
namespace {
val Bytes(const std::vector<uint8_t> &data) {
    return val(typed_memory_view(data.size(), data.data()));
}
CommunicationService_GSUSB::Completion Done(val callback) {
    return [callback](std::string error) { callback(error); };
}
}

void BindGSUSBServices() {
    class_<CommunicationService_GSUSB, base<ICommunicationService>>("CommunicationService_GSUSB")
        .constructor(+[](IUSBHostService *usb) { return new CommunicationService_GSUSB(usb); }, allow_raw_pointers())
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
