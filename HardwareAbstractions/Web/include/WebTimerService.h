#ifndef WEBTIMERSERVICE_H
#define WEBTIMERSERVICE_H

#include "ITimerService.h"

namespace EmbeddedIOServices
{
    class WebTimerService : public ITimerService
    {
    private:
        long _timeoutID = 0;
    protected:
        void ScheduleCallBack(tick_t tick) override;
    public:
        ~WebTimerService();
        tick_t GetTick() override;
        tick_t GetTicksPerSecond() override { return 1000000; }
    };
}
#endif
