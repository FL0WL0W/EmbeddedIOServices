#ifndef IPWMSERVICE_H
#define IPWMSERVICE_H

#include <cstdint>

namespace EmbeddedIOServices
{
    typedef uint16_t pwmpin_t;

    class IPwmService
    {
    public:
        virtual ~IPwmService() = default;

        // Period/pulse width are in seconds, frequency in Hz, and duty in [0, 1].
        // 0xFFFF is a null pin. Shared timer constraints belong to configuration.
        virtual void InitInput(pwmpin_t pin, float minFrequency) = 0;
        // Configure the initial waveform before enabling the output.
        virtual void InitOutput(pwmpin_t pin, float period, float pulseWidth) = 0;

        // Required hardware primitives. Inputs return a captured snapshot, or
        // zeros when no capture is available. Outputs return configured timing
        // (register readback or cached configuration), not physical measurement.
        virtual void ReadPeriodAndPulseWidth(
            pwmpin_t pin, float& period, float& pulseWidth) = 0;
        // Apply period and pulse width as a coordinated waveform update.
        // Period must be finite and positive; pulse width must be finite and in
        // [0, period]. Invalid writes leave the output unchanged. Zero/full duty
        // represent steady inactive/active output levels.
        virtual void WritePeriodAndPulseWidth(
            pwmpin_t pin, float period, float pulseWidth) = 0;

        // Virtual helpers may be overridden to use native peripheral features.
        virtual float ReadPeriod(pwmpin_t pin);
        virtual float ReadFrequency(pwmpin_t pin);
        virtual float ReadPulseWidth(pwmpin_t pin);
        virtual float ReadDuty(pwmpin_t pin);
        virtual void ReadPeriodAndDutyCycle(pwmpin_t pin, float& period, float& dutyCycle);
        virtual void ReadFrequencyAndPulseWidth(pwmpin_t pin, float& frequency, float& pulseWidth);
        virtual void ReadFrequencyAndDuty(pwmpin_t pin, float& frequency, float& duty);

        // Period/frequency changes preserve duty. Duty/pulse-width changes
        // preserve period. Partial writes require readable output configuration.
        virtual void WritePeriod(pwmpin_t pin, float period);
        virtual void WriteFrequency(pwmpin_t pin, float frequency);
        virtual void WritePulseWidth(pwmpin_t pin, float pulseWidth);
        virtual void WriteDuty(pwmpin_t pin, float duty);
        virtual void WritePeriodAndDutyCycle(pwmpin_t pin, float period, float dutyCycle);
        virtual void WriteFrequencyAndPulseWidth(pwmpin_t pin, float frequency, float pulseWidth);
        virtual void WriteFrequencyAndDuty(pwmpin_t pin, float frequency, float duty);

    protected:
        static bool IsValidOutput(float period, float pulseWidth);
    };
}
#endif
