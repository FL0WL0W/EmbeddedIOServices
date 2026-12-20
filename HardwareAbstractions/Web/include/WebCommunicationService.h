#ifndef WEBCOMMUNICATIONSERVICE_H
#define WEBCOMMUNICATIONSERVICE_H

#include "ICommunicationService.h"
#include <emscripten/val.h>

namespace EmbeddedIOServices
{
    // The supplied JavaScript object implements Send(Uint8Array) and Ready().
    // It owns connection lifetime and copies Send's borrowed bytes immediately.
    class WebCommunicationService : public ICommunicationService
    {
    private:
        emscripten::val _communicationService;
    public:
        explicit WebCommunicationService(emscripten::val communicationService);
        void Send(const void *data, size_t length) override;
        bool Ready() override;
    };
}
#endif
