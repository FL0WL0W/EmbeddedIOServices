#include "WebTimerService.h"
#include <emscripten/emscripten.h>
#include <emscripten/eventloop.h>

namespace EmbeddedIOServices
{
    WebTimerService::~WebTimerService()
    {
        if (_timeoutID != 0) emscripten_clear_timeout(_timeoutID);
    }

    tick_t WebTimerService::GetTick()
    {
        return static_cast<tick_t>(static_cast<uint64_t>(emscripten_get_now() * 1000.0));
    }

    void WebTimerService::ScheduleCallBack(tick_t tick)
    {
        if (_timeoutID != 0) emscripten_clear_timeout(_timeoutID);
        const tick_t now = GetTick();
        const double delay = TickLessThanTick(now, tick) ? static_cast<double>(tick - now) / 1000.0 : 0.0;
        _timeoutID = emscripten_set_timeout([](void *context) {
            auto service = static_cast<WebTimerService*>(context);
            service->_timeoutID = 0;
            service->ReturnCallBack();
        }, delay, this);
    }
}
