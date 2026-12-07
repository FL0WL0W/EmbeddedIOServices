#ifndef PWMSERVICE_H
#define PWMSERVICE_H
#include "IPwmService.h"
#include <map>

namespace EmbeddedIOServices
{
    // Example backend: replace cached state with hardware configuration/capture.
    class PwmService : public IPwmService
    {
        std::map<pwmpin_t, float> _periods;
        std::map<pwmpin_t, float> _pulseWidths;
    public:
        void InitInput(pwmpin_t pin, float minFrequency) override;
        void InitOutput(pwmpin_t pin, float periodSeconds, float pulseWidth) override;
        void ReadPeriodAndPulseWidth(pwmpin_t pin, float& periodSeconds, float& pulseWidth) override;
        void WritePeriodAndPulseWidth(pwmpin_t pin, float periodSeconds, float pulseWidth) override;
    };
}
#endif
