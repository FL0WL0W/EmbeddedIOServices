#include "IPwmService.h"
#include "stdint.h"

#ifndef STM32DUINOPWMSERVICE_H
#define STM32DUINOPWMSERVICE_H

namespace Stm32
{
	class Stm32duinoPwmService : public EmbeddedIOServices::IPwmService
	{
	public:
        void InitInput(uint16_t pin, float minFrequency) override;
        void InitOutput(uint16_t pin, float periodSeconds, float pulseWidth) override;
        void ReadPeriodAndPulseWidth(uint16_t pin, float& periodSeconds, float& pulseWidth) override;
        void WriteDuty(uint16_t pin, float duty) override;
        void WritePulseWidth(uint16_t pin, float pulseWidth) override;
        void WritePeriodAndPulseWidth(uint16_t pin, float periodSeconds, float pulseWidth) override;
	};
}
#endif
