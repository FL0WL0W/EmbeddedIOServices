#include "PwmService.h"

namespace EmbeddedIOServices
{
    void PwmService::InitInput(pwmpin_t pin, float minFrequency)
    {
        // TODO: configure capture timing using minFrequency.
        (void)minFrequency;
        if (pin == 0xFFFF) return;
        _periods[pin] = 0.0f;
        _pulseWidths[pin] = 0.0f;
    }

    void PwmService::InitOutput(pwmpin_t pin, float periodSeconds, float pulseWidth)
    {
        // TODO: configure this waveform before enabling the physical output.
        WritePeriodAndPulseWidth(pin, periodSeconds, pulseWidth);
    }

    void PwmService::ReadPeriodAndPulseWidth(pwmpin_t pin, float& periodSeconds, float& pulseWidth)
    {
        const auto it = _periods.find(pin);
        periodSeconds = it == _periods.end() ? 0.0f : it->second;
        const auto pulse = _pulseWidths.find(pin);
        pulseWidth = pulse == _pulseWidths.end() ? 0.0f : pulse->second;
    }

    void PwmService::WritePeriodAndPulseWidth(pwmpin_t pin, float periodSeconds, float pulseWidth)
    {
        if (pin == 0xFFFF || !IsValidOutput(periodSeconds, pulseWidth)) return;
        _periods[pin] = periodSeconds;
        _pulseWidths[pin] = pulseWidth;
    }
}
