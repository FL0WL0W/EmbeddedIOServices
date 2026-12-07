#ifndef PWMSERVICEROUTER_H
#define PWMSERVICEROUTER_H

#include "IPwmService.h"
#include "PinRouter.h"

namespace EmbeddedIOServices
{
    template<typename Mapper>
    class PwmServiceRouter final : public IPwmService,
        private Detail::PinRouter<IPwmService, Mapper>
    {
        using Base = Detail::PinRouter<IPwmService, Mapper>;
    public:
        explicit PwmServiceRouter(Mapper mapper) : Base(std::move(mapper)) {}

        void InitInput(pwmpin_t pin, float minFrequency) override
        {
            this->template Forward<&IPwmService::InitInput>(pin, PinAccess::Input, minFrequency);
        }

        void InitOutput(pwmpin_t pin, float period, float pulseWidth) override
        {
            this->template Forward<&IPwmService::InitOutput>(pin, PinAccess::Output, period, pulseWidth);
        }

        void ReadPeriodAndPulseWidth(pwmpin_t pin, float& period, float& pulseWidth) override
        {
            if (!this->template Forward<&IPwmService::ReadPeriodAndPulseWidth>(pin, PinAccess::Read, period, pulseWidth))
            {
                period = 0.0f;
                pulseWidth = 0.0f;
            }
        }

        void WritePeriodAndPulseWidth(pwmpin_t pin, float period, float pulseWidth) override
        {
            this->template Forward<&IPwmService::WritePeriodAndPulseWidth>(pin, PinAccess::Output, period, pulseWidth);
        }

        float ReadPeriod(pwmpin_t pin) override
        {
            return this->template Forward<&IPwmService::ReadPeriod>(pin, PinAccess::Read);
        }

        float ReadFrequency(pwmpin_t pin) override
        {
            return this->template Forward<&IPwmService::ReadFrequency>(pin, PinAccess::Read);
        }

        float ReadPulseWidth(pwmpin_t pin) override
        {
            return this->template Forward<&IPwmService::ReadPulseWidth>(pin, PinAccess::Read);
        }

        float ReadDuty(pwmpin_t pin) override
        {
            return this->template Forward<&IPwmService::ReadDuty>(pin, PinAccess::Read);
        }

        void ReadPeriodAndDutyCycle(pwmpin_t pin, float& period, float& dutyCycle) override
        {
            if (!this->template Forward<&IPwmService::ReadPeriodAndDutyCycle>(pin, PinAccess::Read, period, dutyCycle))
            {
                period = 0.0f;
                dutyCycle = 0.0f;
            }
        }

        void ReadFrequencyAndPulseWidth(pwmpin_t pin, float& frequency, float& pulseWidth) override
        {
            if (!this->template Forward<&IPwmService::ReadFrequencyAndPulseWidth>(pin, PinAccess::Read, frequency, pulseWidth))
            {
                frequency = 0.0f;
                pulseWidth = 0.0f;
            }
        }

        void ReadFrequencyAndDuty(pwmpin_t pin, float& frequency, float& duty) override
        {
            if (!this->template Forward<&IPwmService::ReadFrequencyAndDuty>(pin, PinAccess::Read, frequency, duty))
            {
                frequency = 0.0f;
                duty = 0.0f;
            }
        }

        void WritePeriod(pwmpin_t pin, float period) override
        {
            this->template Forward<&IPwmService::WritePeriod>(pin, PinAccess::Output, period);
        }

        void WriteFrequency(pwmpin_t pin, float frequency) override
        {
            this->template Forward<&IPwmService::WriteFrequency>(pin, PinAccess::Output, frequency);
        }

        void WritePulseWidth(pwmpin_t pin, float pulseWidth) override
        {
            this->template Forward<&IPwmService::WritePulseWidth>(pin, PinAccess::Output, pulseWidth);
        }

        void WriteDuty(pwmpin_t pin, float duty) override
        {
            this->template Forward<&IPwmService::WriteDuty>(pin, PinAccess::Output, duty);
        }

        void WritePeriodAndDutyCycle(pwmpin_t pin, float period, float dutyCycle) override
        {
            this->template Forward<&IPwmService::WritePeriodAndDutyCycle>(pin, PinAccess::Output, period, dutyCycle);
        }

        void WriteFrequencyAndPulseWidth(pwmpin_t pin, float frequency, float pulseWidth) override
        {
            this->template Forward<&IPwmService::WriteFrequencyAndPulseWidth>(pin, PinAccess::Output, frequency, pulseWidth);
        }

        void WriteFrequencyAndDuty(pwmpin_t pin, float frequency, float duty) override
        {
            this->template Forward<&IPwmService::WriteFrequencyAndDuty>(pin, PinAccess::Output, frequency, duty);
        }
    };
}
#endif
