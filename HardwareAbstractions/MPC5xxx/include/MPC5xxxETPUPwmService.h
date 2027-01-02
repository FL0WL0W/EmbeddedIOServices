#pragma once

#include "IPwmService.h"
#include "IETPUService.h"

namespace MPC5xxx
{
    class MPC5xxxETPUPwmService final : public EmbeddedIOServices::IPwmService
    {
        IETPUService &_service;
    public:
        explicit MPC5xxxETPUPwmService(IETPUService &service) : _service(service) {}
        void InitInput(uint16_t channel, float minFrequency) override
        {
            _service.InitPWMInput(channel, minFrequency);
        }
        void InitOutput(uint16_t channel, float period, float width) override
        {
            WritePeriodAndPulseWidth(channel, period, width);
        }
        void ReadPeriodAndPulseWidth(uint16_t channel, float &period, float &width) override
        {
            _service.ReadPWM(channel, period, width);
        }
        void WritePeriodAndPulseWidth(uint16_t channel, float period, float width) override
        {
            if (IsValidOutput(period, width)) _service.WritePWM(channel, period, width);
        }
    };
}
