#include "WebCommunicationService.h"
#include <emscripten/bind.h>

namespace EmbeddedIOServices
{
    WebCommunicationService::WebCommunicationService(emscripten::val communicationService)
        : _communicationService(communicationService)
    {
    }

    void WebCommunicationService::Send(const void *data, size_t length)
    {
        _communicationService.call<void>("Send", emscripten::val(emscripten::typed_memory_view(
            length, static_cast<const uint8_t*>(data))));
    }

    bool WebCommunicationService::Ready()
    {
        return _communicationService.call<bool>("Ready");
    }
}
