#include "IPwmService.h"

#ifndef PWMSERVICE_W80X_H
#define PWMSERVICE_W80X_H
namespace EmbeddedIOServices
{
	class PwmService_W80x : public IPwmService
	{
    protected:
        uint8_t _outputChannels = 0;
	public:
        void InitInput(pwmpin_t pin, float minFrequency) override;
        void InitOutput(pwmpin_t pin, float periodSeconds, float pulseWidth) override;
        void ReadPeriodAndPulseWidth(pwmpin_t pin, float& periodSeconds, float& pulseWidth) override;
        void WritePeriodAndPulseWidth(pwmpin_t pin, float periodSeconds, float pulseWidth) override;
		static uint8_t PinToChannel(pwmpin_t pin);
	};
}
#endif
