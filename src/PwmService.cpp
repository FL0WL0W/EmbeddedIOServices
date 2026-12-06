#include "IPwmService.h"
#include <cmath>

namespace EmbeddedIOServices
{
    bool IPwmService::IsValidOutput(float frequency, float pulseWidth)
    {
        return std::isfinite(frequency) && frequency > 0.0f
            && std::isfinite(pulseWidth) && pulseWidth >= 0.0f
            && pulseWidth <= 1.0f / frequency;
    }

    float IPwmService::ReadFrequency(pwmpin_t pin)
    {
        float frequency, pulseWidth;
        ReadFrequencyAndPulseWidth(pin, frequency, pulseWidth);
        return frequency;
    }

    float IPwmService::ReadPulseWidth(pwmpin_t pin)
    {
        float frequency, pulseWidth;
        ReadFrequencyAndPulseWidth(pin, frequency, pulseWidth);
        return pulseWidth;
    }

    float IPwmService::ReadDuty(pwmpin_t pin)
    {
        float frequency, duty;
        ReadFrequencyAndDuty(pin, frequency, duty);
        return duty;
    }

    void IPwmService::ReadFrequencyAndDuty(pwmpin_t pin, float& frequency, float& duty)
    {
        float pulseWidth;
        ReadFrequencyAndPulseWidth(pin, frequency, pulseWidth);
        duty = frequency * pulseWidth;
    }

    void IPwmService::WriteFrequency(pwmpin_t pin, float frequency)
    {
        float previousFrequency, duty;
        ReadFrequencyAndDuty(pin, previousFrequency, duty);
        if (previousFrequency > 0.0f && std::isfinite(previousFrequency))
            WriteFrequencyAndDuty(pin, frequency, duty);
    }

    void IPwmService::WritePulseWidth(pwmpin_t pin, float pulseWidth)
    {
        const float frequency = ReadFrequency(pin);
        if (IsValidOutput(frequency, pulseWidth))
            WriteFrequencyAndPulseWidth(pin, frequency, pulseWidth);
    }

    void IPwmService::WriteDuty(pwmpin_t pin, float duty)
    {
        WriteFrequencyAndDuty(pin, ReadFrequency(pin), duty);
    }

    void IPwmService::WriteFrequencyAndDuty(pwmpin_t pin, float frequency, float duty)
    {
        if (!std::isfinite(frequency) || frequency <= 0.0f
            || !std::isfinite(duty) || duty < 0.0f || duty > 1.0f)
            return;
        WriteFrequencyAndPulseWidth(pin, frequency, duty / frequency);
    }
}
