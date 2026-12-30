#include "DigitalService.h"

#ifdef DIGITALSERVICE_H
namespace EmbeddedIOServices
{
	void DigitalService::InitPin(digitalpin_t pin, PinDirection direction)
	{
		
	}
	bool DigitalService::Read(digitalpin_t pin)
	{
		
	}
	void DigitalService::Write(digitalpin_t pin, bool value)
	{
		
	}
	void DigitalService::AttachInterrupt(digitalpin_t pin, ITimerService &timerService,
		digital_interrupt_callback_t callBack)
	{
		
	}
	void DigitalService::DetachInterrupt(digitalpin_t pin)
	{
		
	}
}
#endif
