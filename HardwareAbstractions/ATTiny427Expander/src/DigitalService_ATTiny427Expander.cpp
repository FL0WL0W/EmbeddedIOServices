#include "DigitalService_ATTiny427Expander.h"

#ifdef DIGITALSERVICE_ATTINY427EXPANDER_H
namespace EmbeddedIOServices
{
    DigitalService_ATTiny427Expander::DigitalService_ATTiny427Expander(ATTiny427_ExpanderService *aTTiny427ExpanderService) : 
		_comm(aTTiny427ExpanderService->Comm),
		_VPORTA_DIR(aTTiny427ExpanderService->GetRegister(ADDRESS_VPORTA_DIR)),
		_VPORTB_DIR(aTTiny427ExpanderService->GetRegister(ADDRESS_VPORTB_DIR)),
		_VPORTC_DIR(aTTiny427ExpanderService->GetRegister(ADDRESS_VPORTC_DIR)),
		_VPORTA_OUT(aTTiny427ExpanderService->GetRegister(ADDRESS_VPORTA_OUT)),
		_VPORTB_OUT(aTTiny427ExpanderService->GetRegister(ADDRESS_VPORTB_OUT)),
		_VPORTC_OUT(aTTiny427ExpanderService->GetRegister(ADDRESS_VPORTC_OUT)),
		_PORTA_Poller(new ATTiny427_ExpanderService::ATTiny427_ExpanderPoller(aTTiny427ExpanderService, ADDRESS_VPORTA_IN, 1, [this](uint8_t *data)
		{
			const uint8_t pORTA_IN_Toggle = _PORTA_IN ^ data[0];
			_PORTA_IN = data[0];
			if(pORTA_IN_Toggle == 0)
				return;

			for (DigitalInterruptList_ATTiny427Expander::iterator interrupt = _PORTAInterruptList.begin(); interrupt != _PORTAInterruptList.end(); ++interrupt)
			{
				const uint8_t DigitalPin = interrupt->DigitalPin;
				if(pORTA_IN_Toggle & DigitalPin)
					interrupt->CallBack();
			}
		})),
		_PORTB_Poller(new ATTiny427_ExpanderService::ATTiny427_ExpanderPoller(aTTiny427ExpanderService, ADDRESS_VPORTB_IN, 1, [this](uint8_t *data)
		{
			const uint8_t pORTB_IN_Toggle = _PORTB_IN ^ data[0];
			_PORTB_IN = data[0];
			if(pORTB_IN_Toggle == 0)
				return;

			for (DigitalInterruptList_ATTiny427Expander::iterator interrupt = _PORTBInterruptList.begin(); interrupt != _PORTBInterruptList.end(); ++interrupt)
			{
				const uint8_t DigitalPin = interrupt->DigitalPin;
				if(pORTB_IN_Toggle & DigitalPin)
					interrupt->CallBack();
			}
		})),
		_PORTC_Poller(new ATTiny427_ExpanderService::ATTiny427_ExpanderPoller(aTTiny427ExpanderService, ADDRESS_VPORTC_IN, 1, [this](uint8_t *data)
		{
			const uint8_t pORTC_IN_Toggle = _PORTC_IN ^ data[0];
			_PORTC_IN = data[0];
			if(pORTC_IN_Toggle == 0)
				return;

			for (DigitalInterruptList_ATTiny427Expander::iterator interrupt = _PORTCInterruptList.begin(); interrupt != _PORTCInterruptList.end(); ++interrupt)
			{
				const uint8_t DigitalPin = interrupt->DigitalPin;
				if(pORTC_IN_Toggle & DigitalPin)
					interrupt->CallBack();
			}
		}))
    {
		switch(_comm)
		{
			case ATTiny427_ExpanderComm_SPI:
				_VPORTA_DIR = (_VPORTA_DIR & ~0b00011010) | 0b00000100;
				break;
			case ATTiny427_ExpanderComm_SPIAlternate:
				_VPORTC_DIR = (_VPORTC_DIR & ~0b00001101) | 0b00000010;
				break;
			case ATTiny427_ExpanderComm_UART0:
				_VPORTB_DIR = (_VPORTB_DIR & ~0b00001000) | 0b00000100;
				break;
			case ATTiny427_ExpanderComm_UART0Alternate:
			case ATTiny427_ExpanderComm_UART1:
				_VPORTA_DIR = (_VPORTA_DIR & ~0b00000100) | 0b00000010;
				break;
			case ATTiny427_ExpanderComm_UART1Alternate:
				_VPORTC_DIR = (_VPORTC_DIR & ~0b00000010) | 0b00000100;
				break;
		}
		_PORTA_Poller->SetLength(1);
		_PORTB_Poller->SetLength(1);
		_PORTC_Poller->SetLength(1);
		_PORTA_Poller->SetEnabled(true);
		_PORTB_Poller->SetEnabled(true);
		_PORTC_Poller->SetEnabled(true);
    }
	DigitalService_ATTiny427Expander::~DigitalService_ATTiny427Expander()
	{
		delete _PORTA_Poller;
		delete _PORTB_Poller;
		delete _PORTC_Poller;
	}

	void DigitalService_ATTiny427Expander::InitPin(digitalpin_t pin, PinDirection direction)
	{
		switch(_comm)
		{
			case ATTiny427_ExpanderComm_SPI:
				if(pin < 5)
					return;
				break;
			case ATTiny427_ExpanderComm_SPIAlternate:
				if(pin > 15 && pin < 20)
					return;
				break;
			case ATTiny427_ExpanderComm_UART0:
				if(pin == 10 || pin == 11)
					return;
				break;
			case ATTiny427_ExpanderComm_UART0Alternate:
			case ATTiny427_ExpanderComm_UART1:
				if(pin < 3)
					return;
				break;
			case ATTiny427_ExpanderComm_UART1Alternate:
				if(pin == 17 || pin == 18)
					return;
				break;
		}
		const DigitalPort_ATTiny427Expander DigitalPort = PinToDigitalPort(pin);
		const DigitalPin_ATTiny427Expander DigitalPin = PinToDigitalPin(pin);
		if(direction == In)
		{
			switch(DigitalPort)
			{
				case PORTA:
					_VPORTA_DIR &= ~DigitalPin;
					break;
				case PORTB:
					_VPORTB_DIR &= ~DigitalPin;
					break;
				case PORTC:
					_VPORTC_DIR &= ~DigitalPin;
					break;
			}
		}
		else
		{
			switch(DigitalPort)
			{
				case PORTA:
					_VPORTA_DIR |= DigitalPin;
					break;
				case PORTB:
					_VPORTB_DIR |= DigitalPin;
					break;
				case PORTC:
					_VPORTC_DIR |= DigitalPin;
					break;
			}
		}
	}
	bool DigitalService_ATTiny427Expander::Read(digitalpin_t pin)
	{
		const DigitalPort_ATTiny427Expander DigitalPort = PinToDigitalPort(pin);
		const DigitalPin_ATTiny427Expander DigitalPin = PinToDigitalPin(pin);
		switch(DigitalPort)
		{
			case PORTA:
				return _PORTA_IN & DigitalPin;
			case PORTB:
				return _PORTB_IN & DigitalPin;
			case PORTC:
				return _PORTC_IN & DigitalPin;
			default:
				return false;
		}
	}
	void DigitalService_ATTiny427Expander::Write(digitalpin_t pin, bool value)
	{
		const DigitalPort_ATTiny427Expander DigitalPort = PinToDigitalPort(pin);
		const DigitalPin_ATTiny427Expander DigitalPin = PinToDigitalPin(pin);

		if(value)
		{
			switch(DigitalPort)
			{
				case PORTA:
					_VPORTA_OUT |= DigitalPin;
					break;
				case PORTB:
					_VPORTB_OUT |= DigitalPin;
					break;
				case PORTC:
					_VPORTC_OUT |= DigitalPin;
					break;
			}
		}
		else
		{
			switch(DigitalPort)
			{
				case PORTA:
					_VPORTA_OUT &= ~DigitalPin;
					break;
				case PORTB:
					_VPORTB_OUT &= ~DigitalPin;
					break;
				case PORTC:
					_VPORTC_OUT &= ~DigitalPin;
					break;
			}
		}
	}
	void DigitalService_ATTiny427Expander::AttachInterrupt(digitalpin_t pin, ITimerService &timerService,
		digital_interrupt_callback_t callBack)
	{
		const DigitalPort_ATTiny427Expander DigitalPort = PinToDigitalPort(pin);
		const DigitalPin_ATTiny427Expander DigitalPin = PinToDigitalPin(pin);
		switch(DigitalPort)
		{
			case PORTA:
				_PORTAInterruptList.emplace_front(DigitalPin, DigitalInterrupt{timerService, std::move(callBack)});
				break;
			case PORTB:
				_PORTBInterruptList.emplace_front(DigitalPin, DigitalInterrupt{timerService, std::move(callBack)});
				break;
			case PORTC:
				_PORTCInterruptList.emplace_front(DigitalPin, DigitalInterrupt{timerService, std::move(callBack)});
				break;
		}
	}
	void DigitalService_ATTiny427Expander::DetachInterrupt(digitalpin_t pin)
	{
		const DigitalPort_ATTiny427Expander DigitalPort = PinToDigitalPort(pin);
		const DigitalPin_ATTiny427Expander DigitalPin = PinToDigitalPin(pin);
		switch(DigitalPort)
		{
			case PORTA:
				_PORTAInterruptList.remove_if([DigitalPin](const DigitalInterrupt_ATTiny427Expander& interrupt) { return interrupt.DigitalPin == DigitalPin; });
				break;
			case PORTB:
				_PORTBInterruptList.remove_if([DigitalPin](const DigitalInterrupt_ATTiny427Expander& interrupt) { return interrupt.DigitalPin == DigitalPin; });
				break;
			case PORTC:
				_PORTCInterruptList.remove_if([DigitalPin](const DigitalInterrupt_ATTiny427Expander& interrupt) { return interrupt.DigitalPin == DigitalPin; });
				break;
		}
		
	}
}
#endif
