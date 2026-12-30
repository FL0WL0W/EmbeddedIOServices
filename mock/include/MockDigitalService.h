#include "IDigitalService.h"

#ifndef MOCKDIGITALSERVICE_H
#define MOCKDIGITALSERVICE_H
namespace EmbeddedIOServices
{
	class MockDigitalService : public IDigitalService
	{
	public:
		MOCK_METHOD2(InitPin, void(uint16_t, PinDirection));
		MOCK_METHOD1(Read, bool(uint16_t));
		MOCK_METHOD2(Write, void(uint16_t, bool));
		MOCK_METHOD3(AttachInterrupt, void(uint16_t, ITimerService &, digital_interrupt_callback_t));
		MOCK_METHOD1(DetachInterrupt, void(uint16_t));
	};
}
#endif