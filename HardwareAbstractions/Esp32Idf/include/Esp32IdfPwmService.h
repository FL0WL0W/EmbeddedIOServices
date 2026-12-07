#include "PinDirection.h"
#include "IPwmService.h"
#include "stdint.h"
#include <map>

#ifndef ESP32IDFPWMSERVICE_H
#define ESP32IDFPWMSERVICE_H

namespace Esp32
{
	struct Esp32IdfPwmHandle
	{
		uint8_t Timer;
		uint8_t Channel;
        uint8_t Resolution;
        float Duty;
	};
	class Esp32IdfPwmService : public EmbeddedIOServices::IPwmService
	{
	protected:
		std::map<EmbeddedIOServices::pwmpin_t, Esp32IdfPwmHandle> _pinHandleMap;
		uint8_t _ledcTimerIdx = 0;
	public:
        void InitInput(EmbeddedIOServices::pwmpin_t pin, float minFrequency) override;
        void InitOutput(EmbeddedIOServices::pwmpin_t pin, float periodSeconds, float pulseWidth) override;
        void ReadPeriodAndPulseWidth(EmbeddedIOServices::pwmpin_t pin, float& periodSeconds, float& pulseWidth) override;
        void WritePeriodAndPulseWidth(EmbeddedIOServices::pwmpin_t pin, float periodSeconds, float pulseWidth) override;
        void WriteDuty(EmbeddedIOServices::pwmpin_t pin, float duty) override;
        void WritePulseWidth(EmbeddedIOServices::pwmpin_t pin, float pulseWidth) override;
	};
}
#endif