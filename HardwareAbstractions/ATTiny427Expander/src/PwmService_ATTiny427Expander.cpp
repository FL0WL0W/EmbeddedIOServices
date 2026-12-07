#include <cmath>
#include "PwmService_ATTiny427Expander.h"
#include "DigitalService_ATTiny427Expander.h"

namespace EmbeddedIOServices
{
	PwmService_ATTiny427Expander::PwmService_ATTiny427Expander(ATTiny427_ExpanderService *aTTiny427ExpanderService) : 
		_comm(aTTiny427ExpanderService->Comm),
		_TCA_CTRLA(aTTiny427ExpanderService->GetRegister(ADDRESS_TCA_CTRLA)),
		_TCA_CTRLB(aTTiny427ExpanderService->GetRegister(ADDRESS_TCA_CTRLB)),
		_TCA_CTRLD(aTTiny427ExpanderService->GetRegister(ADDRESS_TCA_CTRLD)),
		_TCA_PERBUFL(aTTiny427ExpanderService->GetRegister(ADDRESS_TCA_PERBUFL)),
		_TCA_PERBUFH(aTTiny427ExpanderService->GetRegister(ADDRESS_TCA_PERBUFH)),
		_TCA_CMP0BUFL(aTTiny427ExpanderService->GetRegister(ADDRESS_TCA_CMP0BUFL)),
		_TCA_CMP0BUFH(aTTiny427ExpanderService->GetRegister(ADDRESS_TCA_CMP0BUFH)),
		_TCA_CMP1BUFL(aTTiny427ExpanderService->GetRegister(ADDRESS_TCA_CMP1BUFL)),
		_TCA_CMP1BUFH(aTTiny427ExpanderService->GetRegister(ADDRESS_TCA_CMP1BUFH)),
		_TCA_CMP2BUFL(aTTiny427ExpanderService->GetRegister(ADDRESS_TCA_CMP2BUFL)),
		_TCA_CMP2BUFH(aTTiny427ExpanderService->GetRegister(ADDRESS_TCA_CMP2BUFH)),
		_PORTMUX_TCAROUTEA(aTTiny427ExpanderService->GetRegister(ADDRESS_PORTMUX_TCAROUTEA)),
		_VPORTA_DIR(aTTiny427ExpanderService->GetRegister(ADDRESS_VPORTA_DIR)),
		_VPORTB_DIR(aTTiny427ExpanderService->GetRegister(ADDRESS_VPORTB_DIR)),
		_VPORTC_DIR(aTTiny427ExpanderService->GetRegister(ADDRESS_VPORTC_DIR))
    {
    }

	void PwmService_ATTiny427Expander::SetupTCADiv16Bit(float periodSeconds)
	{
		const uint16_t divExact = (20000000 * periodSeconds / ((1 << 16) - 1));
		uint8_t clksel = 0;
		uint16_t div = 1;
		if(divExact > 255)
		{
			clksel = 0x7;
			div = 1024;
		}
		else if(divExact > 63)
		{
			clksel = 0x6;
			div = 256;
		}
		else if(divExact > 15)
		{
			clksel = 0x5;
			div = 64;
		}
		else if(divExact > 7)
		{
			clksel = 0x4;
			div = 16;
		}
		else if(divExact > 3)
		{
			clksel = 0x3;
			div = 8;
		}
		else if(divExact > 1)
		{
			clksel = 0x2;
			div = 4;
		}
		else if(divExact > 0)
		{
			clksel = 0x1;
			div = 2;
		}
		uint16_t divCurrent = 1;
		switch(_TCA_CTRLA & 0xE)
		{
			case (1 << 1):
				divCurrent = 2;
				break;
			case (2 << 1):
				divCurrent = 4;
				break;
			case (3 << 1):
				divCurrent = 8;
				break;
			case (4 << 1):
				divCurrent = 16;
				break;
			case (5 << 1):
				divCurrent = 64;
				break;
			case (6 << 1):
				divCurrent = 256;
				break;
			case (7 << 1):
				divCurrent = 1024;
				break;
		}
		const uint16_t per = (static_cast<uint16_t>(_TCA_PERBUFL) | (static_cast<uint16_t>(_TCA_PERBUFH) << 8)) * divCurrent / div;
		const uint16_t cmp0 = (static_cast<uint16_t>(_TCA_CMP0BUFL) | (static_cast<uint16_t>(_TCA_CMP0BUFH) << 8)) * divCurrent / div;
		const uint16_t cmp1 = (static_cast<uint16_t>(_TCA_CMP1BUFL) | (static_cast<uint16_t>(_TCA_CMP1BUFH) << 8)) * divCurrent / div;
		const uint16_t cmp2 = (static_cast<uint16_t>(_TCA_CMP2BUFL) | (static_cast<uint16_t>(_TCA_CMP2BUFH) << 8)) * divCurrent / div;
		_TCA_CTRLA = (_TCA_CTRLA & 0xF0) | (clksel << 1);
		if(_TCA_CTRLD == 0x1)
		{
			_TCA_CTRLD = 0x0;
			_TCA_CTRLB = ((_TCA_CTRLB & 0x0F) << 4) | 0x3;
		}
		_TCA_PERBUFH = (per >> 8) & 0xFF;
		_TCA_PERBUFL = per & 0xFF;
		_TCA_CMP0BUFH = (cmp0 >> 8) & 0xFF;
		_TCA_CMP0BUFL = cmp0 & 0xFF;
		_TCA_CMP1BUFH = (cmp1 >> 8) & 0xFF;
		_TCA_CMP1BUFL = cmp1 & 0xFF;
		_TCA_CMP2BUFH = (cmp2 >> 8) & 0xFF;
		_TCA_CMP2BUFL = cmp2 & 0xFF;
		_TCA_CTRLA |= 0x1;
	}

	void PwmService_ATTiny427Expander::SetupTCADiv8Bit(float periodSeconds)
	{
		const uint16_t divExact = (20000000 * periodSeconds / ((1 << 8) - 1));
		uint8_t clksel = 0;
		uint16_t div = 1;
		if(divExact > 255)
		{
			clksel = 0x7;
			div = 1024;
		}
		else if(divExact > 63)
		{
			clksel = 0x6;
			div = 256;
		}
		else if(divExact > 15)
		{
			clksel = 0x5;
			div = 64;
		}
		else if(divExact > 7)
		{
			clksel = 0x4;
			div = 16;
		}
		else if(divExact > 3)
		{
			clksel = 0x3;
			div = 8;
		}
		else if(divExact > 1)
		{
			clksel = 0x2;
			div = 4;
		}
		else if(divExact > 0)
		{
			clksel = 0x1;
			div = 2;
		}
		uint16_t divCurrent = 1;
		switch(_TCA_CTRLA & 0xE)
		{
			case (1 << 1):
				divCurrent = 2;
				break;
			case (2 << 1):
				divCurrent = 4;
				break;
			case (3 << 1):
				divCurrent = 8;
				break;
			case (4 << 1):
				divCurrent = 16;
				break;
			case (5 << 1):
				divCurrent = 64;
				break;
			case (6 << 1):
				divCurrent = 256;
				break;
			case (7 << 1):
				divCurrent = 1024;
				break;
		}
		_TCA_CTRLA = (_TCA_CTRLA & 0xF0) | (clksel << 1);
		if(_TCA_CTRLD == 0x1)
		{
			_TCA_PERBUFH = (static_cast<uint8_t>(_TCA_PERBUFH) * divCurrent / div);
			_TCA_PERBUFL = (static_cast<uint8_t>(_TCA_PERBUFL) * divCurrent / div);
			_TCA_CMP0BUFH = (static_cast<uint8_t>(_TCA_CMP0BUFH) * divCurrent / div);
			_TCA_CMP0BUFL = (static_cast<uint8_t>(_TCA_CMP0BUFL) * divCurrent / div);
			_TCA_CMP1BUFH = (static_cast<uint8_t>(_TCA_CMP1BUFH) * divCurrent / div);
			_TCA_CMP1BUFL = (static_cast<uint8_t>(_TCA_CMP1BUFL) * divCurrent / div);
			_TCA_CMP2BUFH = (static_cast<uint8_t>(_TCA_CMP2BUFH) * divCurrent / div);
			_TCA_CMP2BUFL = (static_cast<uint8_t>(_TCA_CMP2BUFL) * divCurrent / div);
		}
		else
		{
			const uint16_t per = (static_cast<uint16_t>(_TCA_PERBUFL) | (static_cast<uint16_t>(_TCA_PERBUFH) << 8)) * divCurrent / div;
			const uint16_t cmp0 = (static_cast<uint16_t>(_TCA_CMP0BUFL) | (static_cast<uint16_t>(_TCA_CMP0BUFH) << 8)) * divCurrent / div;
			const uint16_t cmp1 = (static_cast<uint16_t>(_TCA_CMP1BUFL) | (static_cast<uint16_t>(_TCA_CMP1BUFH) << 8)) * divCurrent / div;
			const uint16_t cmp2 = (static_cast<uint16_t>(_TCA_CMP2BUFL) | (static_cast<uint16_t>(_TCA_CMP2BUFH) << 8)) * divCurrent / div;
			_TCA_CTRLB = (_TCA_CTRLB & 0xF0) >> 4;
			_TCA_CTRLD = 0x1;
			_TCA_PERBUFH = 0xFF;
			_TCA_PERBUFL = per;
			_TCA_CMP0BUFH = 0xFF;
			_TCA_CMP0BUFL = cmp0 & 0xFF;
			_TCA_CMP1BUFH = 0xFF;
			_TCA_CMP1BUFL = cmp1 & 0xFF;
			_TCA_CMP2BUFH = 0xFF;
			_TCA_CMP2BUFL = cmp2 & 0xFF;
		}
		_TCA_CTRLA |= 0x1;
	}

    void PwmService_ATTiny427Expander::InitInput(pwmpin_t pin, float minFrequency)
    {
        // Input capture is not implemented by this backend.
        (void)pin;
        (void)minFrequency;
    }

    void PwmService_ATTiny427Expander::InitOutput(pwmpin_t pin, float periodSeconds, float pulseWidth)
    {
        if (!IsValidOutput(periodSeconds, pulseWidth)) return;

        if (pin == 0xFFFF)
            return;

        switch(_comm)
        {
            case ATTiny427_ExpanderComm_SPI:
                if(pin < 5 && pin > 0)
                    return;
                break;
            case ATTiny427_ExpanderComm_SPIAlternate:
                if(pin > 15 && pin < 20)
                    return;
                break;
            case ATTiny427_ExpanderComm_UART0:
                if(pin > 16 && pin < 19)
                    return;
                break;
            default:
                break;
        }

        switch(pin)
        {
            case 3: //TCAWO3 or TODO TCB1WO
                SetupTCADiv8Bit(periodSeconds);
                WritePeriodAndPulseWidth(pin, periodSeconds, pulseWidth);
                _TCA_CTRLB = _TCA_CTRLB | 0x10;
                _PORTMUX_TCAROUTEA &= ~0x8; //set TCA WO4 to PC3
                _VPORTC_DIR |= 0x08;
                break;
            case 4: //TCAWO4
                SetupTCADiv8Bit(periodSeconds);
                WritePeriodAndPulseWidth(pin, periodSeconds, pulseWidth);
                _TCA_CTRLB = _TCA_CTRLB | 0x20;
                _PORTMUX_TCAROUTEA &= ~0x10; //set TCA WO4 to PA4
                _VPORTA_DIR |= 0x10;
                break;
            case 5: //TCAWO5 or TODO TCB0WO
                SetupTCADiv8Bit(periodSeconds);
                WritePeriodAndPulseWidth(pin, periodSeconds, pulseWidth);
                _TCA_CTRLB = _TCA_CTRLB | 0x40;
                _PORTMUX_TCAROUTEA &= ~0x20; //set TCA WO5 to PC5
                _VPORTC_DIR |= 0x20;
                break;
            case 8: //TCAWO0
                if(_TCA_CTRLD == 0x1 && (_TCA_CTRLB & 0x7) != 0)
                    SetupTCADiv8Bit(periodSeconds);
                else
                    SetupTCADiv16Bit(periodSeconds);
                WritePeriodAndPulseWidth(pin, periodSeconds, pulseWidth);
                _TCA_CTRLB = _TCA_CTRLB | (_TCA_CTRLD == 0x1? 0x01 : 0x10);
                _PORTMUX_TCAROUTEA &= ~0x1; //set TCA WO0 to PB0
                _VPORTB_DIR |= 0x01;
                break;
            case 9: //TCAWO1
                if(_TCA_CTRLD == 0x1 && (_TCA_CTRLB & 0x7) != 0)
                    SetupTCADiv8Bit(periodSeconds);
                else
                    SetupTCADiv16Bit(periodSeconds);
                WritePeriodAndPulseWidth(pin, periodSeconds, pulseWidth);
                _TCA_CTRLB = _TCA_CTRLB | (_TCA_CTRLD == 0x1? 0x02 : 0x20);
                _PORTMUX_TCAROUTEA &= ~0x2; //set TCA WO1 to PB1
                _VPORTB_DIR |= 0x02;
                break;
            case 10: //TCAWO2
                if(_TCA_CTRLD == 0x1 && (_TCA_CTRLB & 0x7) != 0)
                    SetupTCADiv8Bit(periodSeconds);
                else
                    SetupTCADiv16Bit(periodSeconds);
                WritePeriodAndPulseWidth(pin, periodSeconds, pulseWidth);
                _TCA_CTRLB = _TCA_CTRLB | (_TCA_CTRLD == 0x1? 0x04 : 0x40);
                _PORTMUX_TCAROUTEA &= ~0x4; //set TCA WO2 to PB2
                _VPORTB_DIR |= 0x04;
                break;
            case 11: //TCAWO0'
                if(_TCA_CTRLD == 0x1 && (_TCA_CTRLB & 0x7) != 0)
                    SetupTCADiv8Bit(periodSeconds);
                else
                    SetupTCADiv16Bit(periodSeconds);
                WritePeriodAndPulseWidth(pin, periodSeconds, pulseWidth);
                _TCA_CTRLB = _TCA_CTRLB | (_TCA_CTRLD == 0x1? 0x01 : 0x10);;
                _PORTMUX_TCAROUTEA |= 0x1; //set TCA WO0 to PB3
                _VPORTB_DIR |= 0x08;
                break;
            case 12: //TCAWO1'
                if(_TCA_CTRLD == 0x1 && (_TCA_CTRLB & 0x7) != 0)
                    SetupTCADiv8Bit(periodSeconds);
                else
                    SetupTCADiv16Bit(periodSeconds);
                WritePeriodAndPulseWidth(pin, periodSeconds, pulseWidth);
                _TCA_CTRLB = _TCA_CTRLB | (_TCA_CTRLD == 0x1? 0x02 : 0x20);
                _PORTMUX_TCAROUTEA |= 0x2; //set TCA WO1 to PB4
                _VPORTB_DIR |= 0x10;
                break;
            case 13: //TCAWO2'
                if(_TCA_CTRLD == 0x1 && (_TCA_CTRLB & 0x7) != 0)
                    SetupTCADiv8Bit(periodSeconds);
                else
                    SetupTCADiv16Bit(periodSeconds);
                WritePeriodAndPulseWidth(pin, periodSeconds, pulseWidth);
                _TCA_CTRLB = _TCA_CTRLB | (_TCA_CTRLD == 0x1? 0x04 : 0x40);
                _PORTMUX_TCAROUTEA |= 0x4; //set TCA WO2 to PB5
                _VPORTB_DIR |= 0x20;
                break;
            // case 16: //TCB0WO'
            //  break;
            case 19: //TCAWO3`
                SetupTCADiv8Bit(periodSeconds);
                WritePeriodAndPulseWidth(pin, periodSeconds, pulseWidth);
                _TCA_CTRLB = _TCA_CTRLB | 0x10;
                _PORTMUX_TCAROUTEA |= 0x8; //set TCA WO4 to PC3
                _VPORTC_DIR |= 0x08;
                break;
            case 20: //TCAWO4' or TODO TCB1WO'
                SetupTCADiv8Bit(periodSeconds);
                WritePeriodAndPulseWidth(pin, periodSeconds, pulseWidth);
                _TCA_CTRLB = _TCA_CTRLB | 0x20;
                _PORTMUX_TCAROUTEA |= 0x10; //set TCA WO4 to PC4
                _VPORTC_DIR |= 0x10;
                break;
            case 21: //TCAWO5'
                SetupTCADiv8Bit(periodSeconds);
                WritePeriodAndPulseWidth(pin, periodSeconds, pulseWidth);
                _TCA_CTRLB = _TCA_CTRLB | 0x40;
                _PORTMUX_TCAROUTEA |= 0x20; //set TCA WO5 to PC5
                _VPORTC_DIR |= 0x20;
                break;
        }
    }

    void PwmService_ATTiny427Expander::ReadPeriodAndPulseWidth(pwmpin_t pin, float& periodSeconds, float& pulseWidth)
    {
        periodSeconds = 0.0f;
        pulseWidth = 0.0f;
        if (pin == 0xFFFF) return;
        bool high = false;
        unsigned channel;
        switch (pin)
        {
            case 3: case 19: high = true; channel = 0; break;
            case 4: case 20: high = true; channel = 1; break;
            case 5: case 21: high = true; channel = 2; break;
            case 8: case 11: channel = 0; break;
            case 9: case 12: channel = 1; break;
            case 10: case 13: channel = 2; break;
            default: return;
        }
        if (_TCA_CTRLD != 1 && high) return;
        const unsigned enableBit = _TCA_CTRLD == 1 ? channel + (high ? 4 : 0) : channel + 4;
        if ((_TCA_CTRLB & (1U << enableBit)) == 0) return;
        const uint16_t divisors[] = {1, 2, 4, 8, 16, 64, 256, 1024};
        const float tick = divisors[(_TCA_CTRLA >> 1) & 7] / 20000000.0f;
        const uint16_t low = channel == 0 ? static_cast<uint8_t>(_TCA_CMP0BUFL)
            : channel == 1 ? static_cast<uint8_t>(_TCA_CMP1BUFL) : static_cast<uint8_t>(_TCA_CMP2BUFL);
        const uint16_t upper = channel == 0 ? static_cast<uint8_t>(_TCA_CMP0BUFH)
            : channel == 1 ? static_cast<uint8_t>(_TCA_CMP1BUFH) : static_cast<uint8_t>(_TCA_CMP2BUFH);
        const uint16_t period = _TCA_CTRLD == 1
            ? static_cast<uint8_t>(high ? _TCA_PERBUFH : _TCA_PERBUFL)
            : static_cast<uint16_t>(_TCA_PERBUFL) | (static_cast<uint16_t>(_TCA_PERBUFH) << 8);
        const uint16_t pulse = _TCA_CTRLD == 1 ? (high ? upper : low) : low | (upper << 8);
        if (period == 0) return;
        periodSeconds = period * tick;
        pulseWidth = pulse * tick;
    }
	
	void PwmService_ATTiny427Expander::WritePeriodAndPulseWidth(pwmpin_t pin, float periodSeconds, float pulseWidth)
	{
        if (!IsValidOutput(periodSeconds, pulseWidth)) return;
		if (pin == 0xFFFF)
			return;

        // Period can change after initialization. Re-select the prescaler
        // for the current timer mode before converting seconds to counts.
        if (_TCA_CTRLD == 1)
        {
            if (periodSeconds > (1024.0f * 255.0f) / 20000000.0f) return;
            SetupTCADiv8Bit(periodSeconds);
        }
        else
        {
            if (periodSeconds > (1024.0f * 65535.0f) / 20000000.0f) return;
            SetupTCADiv16Bit(periodSeconds);
        }

		uint16_t divCurrent = 1;
		switch(_TCA_CTRLA & 0xE)
		{
			case (1 << 1):
				divCurrent = 2;
				break;
			case (2 << 1):
				divCurrent = 4;
				break;
			case (3 << 1):
				divCurrent = 8;
				break;
			case (4 << 1):
				divCurrent = 16;
				break;
			case (5 << 1):
				divCurrent = 64;
				break;
			case (6 << 1):
				divCurrent = 256;
				break;
			case (7 << 1):
				divCurrent = 1024;
				break;
		}

		switch(pin)
		{
			// TODO: All the ones that are commented out. the below is all i need right now for expander
			case 3: //TCAWO3 or TODO TCB1WO
				_TCA_PERBUFH = periodSeconds * 20000000 / divCurrent + 0.5f;
				_TCA_CMP0BUFH = pulseWidth * 20000000 / divCurrent + 0.5f;
				break;
			case 4: //TCAWO4
				_TCA_PERBUFH = periodSeconds * 20000000 / divCurrent + 0.5f;
				_TCA_CMP1BUFH = pulseWidth * 20000000 / divCurrent + 0.5f;
				break;
			case 5: //TCAWO5 or TODO TCB0WO
				_TCA_PERBUFH = periodSeconds * 20000000 / divCurrent + 0.5f;
				_TCA_CMP2BUFH = pulseWidth * 20000000 / divCurrent + 0.5f;
				break;
			case 8: //TCAWO0
			case 11: //TCAWO0'
			{
				const uint16_t per = periodSeconds * 20000000 / divCurrent + 0.5f;
				const uint16_t cmp0 = pulseWidth * 20000000 / divCurrent + 0.5f;
				if(_TCA_CTRLD != 0x1)
				{
					_TCA_PERBUFH = (per >> 8) & 0xFF;
					_TCA_PERBUFL = per & 0xFF;
					_TCA_CMP0BUFH = (cmp0 >> 8) & 0xFF;
					_TCA_CMP0BUFL = cmp0 & 0xFF;
				}
				else
				{
					_TCA_PERBUFL = per;
					_TCA_CMP0BUFL = cmp0;
				}
				break;
			}
			case 9: //TCAWO1
			case 12: //TCAWO1'
			{
				const uint16_t per = periodSeconds * 20000000 / divCurrent + 0.5f;
				const uint16_t cmp1 = pulseWidth * 20000000 / divCurrent + 0.5f;
				if(_TCA_CTRLD != 0x1)
				{
					_TCA_PERBUFH = (per >> 8) & 0xFF;
					_TCA_PERBUFL = per & 0xFF;
					_TCA_CMP1BUFH = (cmp1 >> 8) & 0xFF;
					_TCA_CMP1BUFL = cmp1 & 0xFF;
				}
				else
				{
					_TCA_PERBUFL = per;
					_TCA_CMP1BUFL = cmp1;
				}
				break;
			}
			case 10: //TCAWO2
			case 13: //TCAWO2'
			{
				const uint16_t per = periodSeconds * 20000000 / divCurrent + 0.5f;
				const uint16_t cmp2 = pulseWidth * 20000000 / divCurrent + 0.5f;
				if(_TCA_CTRLD != 0x1)
				{
					_TCA_PERBUFH = (per >> 8) & 0xFF;
					_TCA_PERBUFL = per & 0xFF;
					_TCA_CMP2BUFH = (cmp2 >> 8) & 0xFF;
					_TCA_CMP2BUFL = cmp2 & 0xFF;
				}
				else
				{
					_TCA_PERBUFL = per;
					_TCA_CMP2BUFL = cmp2;
				}
				break;
			}
			// case 16: //TCB0WO'
			// 	break;
			case 19: //TCAWO3`
				_TCA_PERBUFH = periodSeconds * 20000000 / divCurrent + 0.5f;
				_TCA_CMP0BUFH = pulseWidth * 20000000 / divCurrent + 0.5f;
				break;
			case 20: //TCAWO4' or TODO TCB1WO'
				_TCA_PERBUFH = periodSeconds * 20000000 / divCurrent + 0.5f;
				_TCA_CMP1BUFH = pulseWidth * 20000000 / divCurrent + 0.5f;
				break;
			case 21: //TCAWO5'
				_TCA_PERBUFH = periodSeconds * 20000000 / divCurrent + 0.5f;
				_TCA_CMP2BUFH = pulseWidth * 20000000 / divCurrent + 0.5f;
				break;
		}
	}
}