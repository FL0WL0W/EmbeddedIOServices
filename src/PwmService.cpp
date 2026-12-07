#include "IPwmService.h"
#include <cmath>

namespace
{
    float ReciprocalOrZero(float value)
    {
        if (!std::isfinite(value) || value <= 0.0f) return 0.0f;
        const float result = 1.0f / value;
        return std::isfinite(result) && result > 0.0f ? result : 0.0f;
    }
}

namespace EmbeddedIOServices
{
    bool IPwmService::IsValidOutput(float period, float pulseWidth)
    {
        return std::isfinite(period) && period > 0.0f
            && std::isfinite(pulseWidth) && pulseWidth >= 0.0f && pulseWidth <= period;
    }

    float IPwmService::ReadPeriod(pwmpin_t pin)
    {
        float period, pulseWidth;
        ReadPeriodAndPulseWidth(pin, period, pulseWidth);
        return period;
    }

    float IPwmService::ReadFrequency(pwmpin_t pin)
    {
        return ReciprocalOrZero(ReadPeriod(pin));
    }

    float IPwmService::ReadPulseWidth(pwmpin_t pin)
    {
        float period, pulseWidth;
        ReadPeriodAndPulseWidth(pin, period, pulseWidth);
        return pulseWidth;
    }

    float IPwmService::ReadDuty(pwmpin_t pin)
    {
        float period, duty;
        ReadPeriodAndDutyCycle(pin, period, duty);
        return duty;
    }

    void IPwmService::ReadPeriodAndDutyCycle(pwmpin_t pin, float& period, float& dutyCycle)
    {
        float pulseWidth;
        ReadPeriodAndPulseWidth(pin, period, pulseWidth);
        dutyCycle = IsValidOutput(period, pulseWidth) ? pulseWidth / period : 0.0f;
    }

    void IPwmService::ReadFrequencyAndPulseWidth(pwmpin_t pin, float& frequency, float& pulseWidth)
    {
        float period;
        ReadPeriodAndPulseWidth(pin, period, pulseWidth);
        frequency = ReciprocalOrZero(period);
    }

    void IPwmService::ReadFrequencyAndDuty(pwmpin_t pin, float& frequency, float& duty)
    {
        float period;
        ReadPeriodAndDutyCycle(pin, period, duty);
        frequency = ReciprocalOrZero(period);
    }

    void IPwmService::WritePeriod(pwmpin_t pin, float period)
    {
        float previousPeriod, duty;
        ReadPeriodAndDutyCycle(pin, previousPeriod, duty);
        if (std::isfinite(previousPeriod) && previousPeriod > 0.0f)
            WritePeriodAndDutyCycle(pin, period, duty);
    }

    void IPwmService::WriteFrequency(pwmpin_t pin, float frequency)
    {
        const float period = ReciprocalOrZero(frequency);
        if (period > 0.0f) WritePeriod(pin, period);
    }

    void IPwmService::WritePulseWidth(pwmpin_t pin, float pulseWidth)
    {
        const float period = ReadPeriod(pin);
        if (IsValidOutput(period, pulseWidth))
            WritePeriodAndPulseWidth(pin, period, pulseWidth);
    }

    void IPwmService::WriteDuty(pwmpin_t pin, float duty)
    {
        WritePeriodAndDutyCycle(pin, ReadPeriod(pin), duty);
    }

    void IPwmService::WritePeriodAndDutyCycle(pwmpin_t pin, float period, float dutyCycle)
    {
        if (!std::isfinite(dutyCycle) || dutyCycle < 0.0f || dutyCycle > 1.0f) return;
        const float pulseWidth = period * dutyCycle;
        if (IsValidOutput(period, pulseWidth))
            WritePeriodAndPulseWidth(pin, period, pulseWidth);
    }

    void IPwmService::WriteFrequencyAndPulseWidth(pwmpin_t pin, float frequency, float pulseWidth)
    {
        const float period = ReciprocalOrZero(frequency);
        if (IsValidOutput(period, pulseWidth))
            WritePeriodAndPulseWidth(pin, period, pulseWidth);
    }

    void IPwmService::WriteFrequencyAndDuty(pwmpin_t pin, float frequency, float duty)
    {
        WritePeriodAndDutyCycle(pin, ReciprocalOrZero(frequency), duty);
    }
}
