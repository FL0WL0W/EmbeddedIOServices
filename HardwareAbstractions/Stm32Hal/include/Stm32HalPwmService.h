#include "IPwmService.h"
#include "Stm32HalGpio.h"
#include "stdint.h"

#ifndef STM32HALPWMSERVICE_H
#define STM32HALPWMSERVICE_H
namespace Stm32
{
	class Stm32HalPwmService : public EmbeddedIOServices::IPwmService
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