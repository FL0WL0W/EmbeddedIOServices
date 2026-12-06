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

        // Frequencies are in Hz, pulse widths in seconds, and duty is 0..1.
        // 0xFFFF is a null pin. Shared timer constraints belong to configuration.
        virtual void InitInput(pwmpin_t pin, float minFrequency) = 0;
        // Configure the initial waveform before enabling the output.
        virtual void InitOutput(pwmpin_t pin, float frequency, float pulseWidth) = 0;

        // Inputs: latest captured waveform, or zeros when no capture is available.
        // Outputs: configured waveform (register readback or cached configuration),
        // not physical pin measurement. Return both values from one snapshot.
        virtual void ReadFrequencyAndPulseWidth(
            pwmpin_t pin, float& frequency, float& pulseWidth) = 0;
        // Apply period and pulse width as a coordinated waveform update.
        // Output frequencies must be finite and positive; pulse widths must be
        // finite and in [0, 1/frequency]. Invalid writes leave the output unchanged.
        // Zero/full duty represent steady inactive/active output levels.
        virtual void WriteFrequencyAndPulseWidth(
            pwmpin_t pin, float frequency, float pulseWidth) = 0;

        virtual float ReadFrequency(pwmpin_t pin);
        virtual float ReadPulseWidth(pwmpin_t pin);
        virtual float ReadDuty(pwmpin_t pin);
        virtual void ReadFrequencyAndDuty(pwmpin_t pin, float& frequency, float& duty);

        // Frequency changes preserve duty; duty/pulse-width changes preserve frequency.
        // Partial writes require an initialized output with readable configuration.
        virtual void WriteFrequency(pwmpin_t pin, float frequency);
        virtual void WritePulseWidth(pwmpin_t pin, float pulseWidth);
        virtual void WriteDuty(pwmpin_t pin, float duty);
        virtual void WriteFrequencyAndDuty(pwmpin_t pin, float frequency, float duty);

    protected:
        static bool IsValidOutput(float frequency, float pulseWidth);
    };
}
#endif
