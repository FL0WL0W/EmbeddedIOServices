#include "IDigitalService.h"

#ifndef DIGITALSERVICE_H
#define DIGITALSERVICE_H
namespace EmbeddedIOServices
{
	class DigitalService : public IDigitalService
	{
	public:
		void InitPin(digitalpin_t pin, PinDirection direction);
		bool Read(digitalpin_t pin);
		void Write(digitalpin_t pin, bool value);
		void AttachInterrupt(digitalpin_t pin, ITimerService &timerService,
			digital_interrupt_callback_t callBack) override;
		void DetachInterrupt(digitalpin_t pin);
	};
}
#endif
