#include "IDigitalService.h"
#include "wm_regs.h"
#include <forward_list>

#ifndef DIGITALSERVICE_W80X_H
#define DIGITALSERVICE_W80X_H
namespace EmbeddedIOServices
{
	typedef uint32_t GPIOPin_W80x;
	
	struct DigitalInterrupt_W80x
	{
		GPIOPin_W80x GPIOPin;
		DigitalInterrupt CallBack;

		DigitalInterrupt_W80x(GPIOPin_W80x gpioPin, DigitalInterrupt callBack) : GPIOPin(gpioPin), CallBack(std::move(callBack)) { }
	};

	typedef std::forward_list<DigitalInterrupt_W80x> DigitalInterruptList_W80x;

	class DigitalService_W80x : public IDigitalService
	{
	public:
		void InitPin(digitalpin_t pin, PinDirection direction);
		bool Read(digitalpin_t pin);
		void Write(digitalpin_t pin, bool value);
		void AttachInterrupt(digitalpin_t pin, ITimerService &timerService,
			digital_interrupt_callback_t callBack) override;
		void DetachInterrupt(digitalpin_t pin);

		static DigitalInterruptList_W80x GPIOAInterruptList;
		static DigitalInterruptList_W80x GPIOBInterruptList;
		static inline GPIOPin_W80x PinToGPIOPin(digitalpin_t pin)
		{
			return 1 << (pin % 32);
		}
	};
}
#endif
