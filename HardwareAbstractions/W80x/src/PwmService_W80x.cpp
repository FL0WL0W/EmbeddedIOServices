#include "PwmService_W80x.h"
#include "DigitalService_W80x.h"
#include "wm_regs.h"
#include <cmath>

#define RCC 	((RCC_TypeDef *)RCC_BASE)
#define PWM 	((PWM_TypeDef *)PWM_BASE)
#define GPIOA   ((GPIO_TypeDef *)GPIOA_BASE)
#define GPIOB   ((GPIO_TypeDef *)GPIOB_BASE)

#ifdef PWMSERVICE_W80X_H
namespace EmbeddedIOServices
{
    void PwmService_W80x::InitInput(pwmpin_t pin, float minFrequency)
    {
        if (!std::isfinite(minFrequency) || minFrequency <= 0.0f) return;
        // Input capture is not implemented by this backend.
        (void)pin;
    }

    void PwmService_W80x::InitOutput(pwmpin_t pin, float frequency, float pulseWidth)
    {
        if (!IsValidOutput(frequency, pulseWidth)) return;

        //Enable GPIO Clock
        RCC->CLK_EN |= RCC_CLK_EN_GPIO;
        //Enable PWM Clock
        RCC->CLK_EN |= RCC_CLK_EN_PWM;

        GPIO_TypeDef *GPIOx = pin > 31? GPIOB : GPIOA;
        const uint32_t GPIOPin = DigitalService_W80x::PinToGPIOPin(pin);
        const uint8_t channel = PinToChannel(pin);
        if (channel > 4) return;

        WriteFrequencyAndPulseWidth(pin, frequency, pulseWidth);

        //alternate function
        GPIOx->AF_SEL |= GPIOPin;
        switch(pin)
        {
            case 7:
            case 32:
            case 33:
            case 34:
            case 35:
                GPIOx->AF_S0 &= ~GPIOPin;
                GPIOx->AF_S1 &= ~GPIOPin;
                break;
            case 44:
            case 45:
            case 46:
            case 47:
            case 48:
            case 54:
            case 55:
            case 56:
            case 57:
            case 58:
                GPIOx->AF_S0 |= GPIOPin;
                GPIOx->AF_S1 &= ~GPIOPin;
                break;
            case 0:
            case 1:
            case 2:
            case 3:
            case 4:
            case 10:
            case 11:
            case 12:
            case 13:
            case 14:
                GPIOx->AF_S0 &= ~GPIOPin;
                GPIOx->AF_S1 |= GPIOPin;
                break;
        }

        //output independent
        PWM->BKCR &= ~(0x1F << PWM_BKCR_EN_Pos);
        PWM->CR &= ~PWM_CR_ALLSYNCEN;
        if (channel != 4)
        {
            PWM->CR&= ~(1 << (PWM_CR_TWOSYNCEN_Pos + channel / 2)) & ~(1 << (PWM_CR_2COMPLEMENTARY_Pos + channel / 2));
        }

        //count type
        if(channel == 4)
            PWM->CH4CR2 = (PWM->CH4CR2 & ~PWM_CH4CR2_CNTTYPE)  | (1 << PWM_CH4CR2_CNTTYPE_Pos);
        else
            PWM->CR = (PWM->CR & ~(0x3 << (PWM_CR_CNTTYPE0_Pos + channel * 2))) | (1 << (PWM_CR_CNTTYPE0_Pos + channel * 2));

        //count mode
        if(channel == 4)
            PWM->CH4CR2 |= 1 << PWM_CH4CR2_CNTMODE_Pos;
        else
            PWM->CR |= 1 << (PWM_CR_CNTMODE_Pos + channel);

        //output inverse
        if (channel == 4)
            PWM->CH4CR2 |= PWM_CH4CR2_PINV;
        else
            PWM->CR |= (0x01 << (PWM_CR_PINV_Pos + channel));

        //output enable
        if (channel == 0)
            PWM->CR &= ~PWM_CR_POEN;
        if (channel == 4)
            PWM->CH4CR3 &= ~PWM_CH4CR3_POEN;
    }

    void PwmService_W80x::ReadFrequencyAndPulseWidth(pwmpin_t pin, float& frequency, float& pulseWidth)
    {
        frequency = 0.0f;
        pulseWidth = 0.0f;
        if (pin == 0xFFFF) return;
        const uint8_t channel = PinToChannel(pin);
        if (channel > 4 || (_outputChannels & (1U << channel)) == 0) return;
        const uint32_t divider = channel == 4 ? (PWM->CH4CR1 & PWM_CH4CR1_DIV_Msk) >> PWM_CH4CR1_DIV_Pos
            : ((channel < 2 ? PWM->CLKDIV01 : PWM->CLKDIV23) >> ((channel % 2) * 16)) & 0xFFFFU;
        const uint32_t period = channel == 4 ? (PWM->CH4CR1 >> PWM_CH4CR1_PRD_Pos) & 0xFFU
            : (PWM->PERIOD >> (channel * 8)) & 0xFFU;
        const uint32_t pulse = channel == 4 ? (PWM->CH4CR2 >> PWM_CH4CR2_CMP_Pos) & 0xFFU
            : (PWM->CMPDAT >> (channel * 8)) & 0xFFU;
        const float clock = (480.0f / (RCC->CLK_DIV & 0xFFU) / ((RCC->CLK_DIV >> 16) & 0xFFU)) * 1000000.0f;
        if (period == 0) return;
        frequency = clock / ((divider + 1.0f) * period);
        pulseWidth = pulse * (divider + 1.0f) / clock;
    }
	void PwmService_W80x::WriteFrequencyAndPulseWidth(pwmpin_t pin, float frequency, float pulseWidth)
	{
        if (!IsValidOutput(frequency, pulseWidth)) return;
        const float periodSeconds = 1.0f / frequency;
		const uint8_t apbclk = (480 / (0xFF & RCC->CLK_DIV)) / (0xFF & (RCC->CLK_DIV >> 16));
		const uint8_t channel = PinToChannel(pin);
        if (channel > 4) return;
		uint16_t prescaler = std::ceil(periodSeconds * apbclk * (1000000.0f / 255));
		if(prescaler == 0)
			return;// frequency too high
		const uint8_t period = std::ceil(periodSeconds * apbclk * (1000000.0f / prescaler));
		const uint8_t pulse = std::ceil(pulseWidth * apbclk * (1000000.0f / prescaler));
		prescaler -= 1;
		
		switch(channel)
		{
			case 0:
				PWM->CLKDIV01 = (PWM->CLKDIV01 & ~PWM_CLKDIV01_CH0_Msk) | (prescaler << PWM_CLKDIV01_CH0_Pos);
				PWM->PERIOD = (PWM->PERIOD & ~PWM_PERIOD_CH0_Msk) | (period << PWM_PERIOD_CH0_Pos);
				PWM->CMPDAT = (PWM->CMPDAT & ~PWM_CMPDAT_CH0_Msk) | (pulse << PWM_CMPDAT_CH0_Pos);
				break;
			case 1:
				PWM->CLKDIV01 = (PWM->CLKDIV01 & ~PWM_CLKDIV01_CH1_Msk) | (prescaler << PWM_CLKDIV01_CH1_Pos);
				PWM->PERIOD = (PWM->PERIOD & ~PWM_PERIOD_CH1_Msk) | (period << PWM_PERIOD_CH1_Pos);
				PWM->CMPDAT = (PWM->CMPDAT & ~PWM_CMPDAT_CH1_Msk) | (pulse << PWM_CMPDAT_CH1_Pos);
				break;
			case 2:
				PWM->CLKDIV23 = (PWM->CLKDIV23 & ~PWM_CLKDIV23_CH2_Msk) | (prescaler << PWM_CLKDIV23_CH2_Pos);
				PWM->PERIOD = (PWM->PERIOD & ~PWM_PERIOD_CH2_Msk) | (period << PWM_PERIOD_CH2_Pos);
				PWM->CMPDAT = (PWM->CMPDAT & ~PWM_CMPDAT_CH2_Msk) | (pulse << PWM_CMPDAT_CH2_Pos);
				break;
			case 3:
				PWM->CLKDIV23 = (PWM->CLKDIV23 & ~PWM_CLKDIV23_CH3_Msk) | (prescaler << PWM_CLKDIV23_CH3_Pos);
				PWM->PERIOD = (PWM->PERIOD & ~PWM_PERIOD_CH3_Msk) | (period << PWM_PERIOD_CH3_Pos);
				PWM->CMPDAT = (PWM->CMPDAT & ~PWM_CMPDAT_CH3_Msk) | (pulse << PWM_CMPDAT_CH3_Pos);
				break;
			case 4:
				PWM->CH4CR1 = (PWM->CH4CR1 & ~(PWM_CH4CR1_DIV_Msk | PWM_CH4CR1_PRD_Msk)) | (prescaler << PWM_CH4CR1_DIV_Pos) | (period << PWM_CH4CR1_PRD_Pos);
        		PWM->CH4CR2 = (PWM->CH4CR2 & ~PWM_CH4CR2_CMP_Msk) | (pulse << PWM_CH4CR2_CMP_Pos);
				break;
		}

		//enable
        _outputChannels |= 1U << channel;
    	PWM->CR |= (0x01 << (PWM_CR_CNTEN_Pos + channel));
	}
	uint8_t PwmService_W80x::PinToChannel(pwmpin_t pin)
	{
		switch(pin)
		{
			case 2:
			case 10:
			case 32:
			case 44:
			case 51:
				return 0;
			case 3:
			case 11:
			case 33:
			case 45:
			case 52:
				return 1;
			case 0:
			case 12:
			case 34:
			case 46:
			case 56:
				return 2;
			case 1:
			case 13:
			case 35:
			case 47:
			case 57:
				return 3;
			case 4:
			case 7:
			case 14:
			case 48:
			case 58:
				return 4;
		}
        return 0xFF;
	}
}
#endif
