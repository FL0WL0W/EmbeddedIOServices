#include "PwmService.h"

namespace EmbeddedIOServices
{
    void PwmService::InitInput(pwmpin_t pin, float minFrequency)
    {
        // TODO: configure capture timing using minFrequency.
        (void)minFrequency;
        if (pin == 0xFFFF) return;
        _frequencies[pin] = 0.0f;
        _pulseWidths[pin] = 0.0f;
    }

    void PwmService::InitOutput(pwmpin_t pin, float frequency, float pulseWidth)
    {
        // TODO: configure this waveform before enabling the physical output.
        WriteFrequencyAndPulseWidth(pin, frequency, pulseWidth);
    }

    void PwmService::ReadFrequencyAndPulseWidth(pwmpin_t pin, float& frequency, float& pulseWidth)
    {
        const auto it = _frequencies.find(pin);
        frequency = it == _frequencies.end() ? 0.0f : it->second;
        const auto pulse = _pulseWidths.find(pin);
        pulseWidth = pulse == _pulseWidths.end() ? 0.0f : pulse->second;
    }

    void PwmService::WriteFrequencyAndPulseWidth(pwmpin_t pin, float frequency, float pulseWidth)
    {
        if (pin == 0xFFFF || !IsValidOutput(frequency, pulseWidth)) return;
        _frequencies[pin] = frequency;
        _pulseWidths[pin] = pulseWidth;
    }
}
