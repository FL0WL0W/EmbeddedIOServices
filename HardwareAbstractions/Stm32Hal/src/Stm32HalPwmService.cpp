#include <cmath>
#include "Stm32HalConf.h"
#include "Stm32HalPwmService.h"
#include <algorithm>
#include <math.h>
#include "Stm32HalTimer.h"

using namespace EmbeddedIOServices;

namespace Stm32
{
    struct TimAndChannel
    {
        TimerIndex Index;
        TIM_TypeDef *TIM;
        uint16_t TIM_Channel;
    };

	TimAndChannel Stm32HalPwmPinToTimAndChannel(uint16_t pin)
	{
		switch (pin)
		{
#ifdef PWM_TIM1_CC1
		case PWM_TIM1_CC1 : 
            return {TimerIndex::Index1, TIM1, TIM_CHANNEL_1};
#endif
#ifdef PWM_TIM1_CC2
		case PWM_TIM1_CC2 : 
            return {TimerIndex::Index1, TIM1, TIM_CHANNEL_2};
#endif
#ifdef PWM_TIM1_CC3
		case PWM_TIM1_CC3 : 
            return {TimerIndex::Index1, TIM1, TIM_CHANNEL_3};
#endif
#ifdef PWM_TIM1_CC4
		case PWM_TIM1_CC4 : 
            return {TimerIndex::Index1, TIM1, TIM_CHANNEL_4};
#endif
#ifdef PWM_TIM2_CC1
		case PWM_TIM2_CC1 : 
            return {TimerIndex::Index2, TIM2, TIM_CHANNEL_1};
#endif
#ifdef PWM_TIM2_CC2
		case PWM_TIM2_CC2 : 
            return {TimerIndex::Index2, TIM2, TIM_CHANNEL_2};
#endif
#ifdef PWM_TIM2_CC3
		case PWM_TIM2_CC3 : 
            return {TimerIndex::Index2, TIM2, TIM_CHANNEL_3};
#endif
#ifdef PWM_TIM2_CC4
		case PWM_TIM2_CC4 : 
            return {TimerIndex::Index2, TIM2, TIM_CHANNEL_4};
#endif
#ifdef PWM_TIM3_CC1
		case PWM_TIM3_CC1 : 
            return {TimerIndex::Index3, TIM3, TIM_CHANNEL_1};
#endif
#ifdef PWM_TIM3_CC2
		case PWM_TIM3_CC2 : 
            return {TimerIndex::Index3, TIM3, TIM_CHANNEL_2};
#endif
#ifdef PWM_TIM3_CC3
		case PWM_TIM3_CC3 : 
            return {TimerIndex::Index3, TIM3, TIM_CHANNEL_3};
#endif
#ifdef PWM_TIM3_CC4
		case PWM_TIM3_CC4 : 
            return {TimerIndex::Index3, TIM3, TIM_CHANNEL_4};
#endif
#ifdef PWM_TIM4_CC1
		case PWM_TIM4_CC1 : 
            return {TimerIndex::Index4, TIM4, TIM_CHANNEL_1};
#endif
#ifdef PWM_TIM4_CC2
		case PWM_TIM4_CC2 : 
            return {TimerIndex::Index4, TIM4, TIM_CHANNEL_2};
#endif
#ifdef PWM_TIM4_CC3
		case PWM_TIM4_CC3 : 
            return {TimerIndex::Index4, TIM4, TIM_CHANNEL_3};
#endif
#ifdef PWM_TIM4_CC4
		case PWM_TIM4_CC4 : 
            return {TimerIndex::Index4, TIM4, TIM_CHANNEL_4};
#endif
#ifdef PWM_TIM5_CC1
		case PWM_TIM5_CC1 : 
            return {TimerIndex::Index5, TIM5, TIM_CHANNEL_1};
#endif
#ifdef PWM_TIM5_CC2
		case PWM_TIM5_CC2 : 
            return {TimerIndex::Index5, TIM5, TIM_CHANNEL_2};
#endif
#ifdef PWM_TIM5_CC3
		case PWM_TIM5_CC3 : 
            return {TimerIndex::Index5, TIM5, TIM_CHANNEL_3};
#endif
#ifdef PWM_TIM5_CC4
		case PWM_TIM5_CC4 : 
            return {TimerIndex::Index5, TIM5, TIM_CHANNEL_4};
#endif
#ifdef PWM_TIM6_CC1
		case PWM_TIM6_CC1 : 
            return {TimerIndex::Index6, TIM6, TIM_CHANNEL_1};
#endif
#ifdef PWM_TIM6_CC2
		case PWM_TIM6_CC2 : 
            return {TimerIndex::Index6, TIM6, TIM_CHANNEL_2};
#endif
#ifdef PWM_TIM6_CC3
		case PWM_TIM6_CC3 : 
            return {TimerIndex::Index6, TIM6, TIM_CHANNEL_3};
#endif
#ifdef PWM_TIM6_CC4
		case PWM_TIM6_CC4 : 
            return {TimerIndex::Index6, TIM6, TIM_CHANNEL_4};
#endif
#ifdef PWM_TIM7_CC1
		case PWM_TIM7_CC1 : 
            return {TimerIndex::Index7, TIM7, TIM_CHANNEL_1};
#endif
#ifdef PWM_TIM7_CC2
		case PWM_TIM7_CC2 : 
            return {TimerIndex::Index7, TIM7, TIM_CHANNEL_2};
#endif
#ifdef PWM_TIM7_CC3
		case PWM_TIM7_CC3 : 
            return {TimerIndex::Index7, TIM7, TIM_CHANNEL_3};
#endif
#ifdef PWM_TIM7_CC4
		case PWM_TIM7_CC4 : 
            return {TimerIndex::Index7, TIM7, TIM_CHANNEL_4};
#endif
#ifdef PWM_TIM8_CC1
		case PWM_TIM8_CC1 : 
            return {TimerIndex::Index8, TIM8, TIM_CHANNEL_1};
#endif
#ifdef PWM_TIM8_CC2
		case PWM_TIM8_CC2 : 
            return {TimerIndex::Index8, TIM8, TIM_CHANNEL_2};
#endif
#ifdef PWM_TIM8_CC3
		case PWM_TIM8_CC3 : 
            return {TimerIndex::Index8, TIM8, TIM_CHANNEL_3};
#endif
#ifdef PWM_TIM8_CC4
		case PWM_TIM8_CC4 : 
            return {TimerIndex::Index8, TIM8, TIM_CHANNEL_4};
#endif
#ifdef PWM_TIM9_CC1
		case PWM_TIM9_CC1 : 
            return {TimerIndex::Index9, TIM9, TIM_CHANNEL_1};
#endif
#ifdef PWM_TIM9_CC2
		case PWM_TIM9_CC2 : 
            return {TimerIndex::Index9, TIM9, TIM_CHANNEL_2};
#endif
#ifdef PWM_TIM9_CC3
		case PWM_TIM9_CC3 : 
            return {TimerIndex::Index9, TIM9, TIM_CHANNEL_3};
#endif
#ifdef PWM_TIM9_CC4
		case PWM_TIM9_CC4 : 
            return {TimerIndex::Index9, TIM9, TIM_CHANNEL_4};
#endif
#ifdef PWM_TIM10_CC1
		case PWM_TIM10_CC1 : 
            return {TimerIndex::Index10, TIM10, TIM_CHANNEL_1};
#endif
#ifdef PWM_TIM10_CC2
		case PWM_TIM10_CC2 : 
            return {TimerIndex::Index10, TIM10, TIM_CHANNEL_2};
#endif
#ifdef PWM_TIM10_CC3
		case PWM_TIM10_CC3 : 
            return {TimerIndex::Index10, TIM10, TIM_CHANNEL_3};
#endif
#ifdef PWM_TIM10_CC4
		case PWM_TIM10_CC4 : 
            return {TimerIndex::Index10, TIM10, TIM_CHANNEL_4};
#endif
#ifdef PWM_TIM11_CC1
		case PWM_TIM11_CC1 : 
            return {TimerIndex::Index11, TIM11, TIM_CHANNEL_1};
#endif
#ifdef PWM_TIM11_CC2
		case PWM_TIM11_CC2 : 
            return {TimerIndex::Index11, TIM11, TIM_CHANNEL_2};
#endif
#ifdef PWM_TIM11_CC3
		case PWM_TIM11_CC3 : 
            return {TimerIndex::Index11, TIM11, TIM_CHANNEL_3};
#endif
#ifdef PWM_TIM11_CC4
		case PWM_TIM11_CC4 : 
            return {TimerIndex::Index11, TIM11, TIM_CHANNEL_4};
#endif
#ifdef PWM_TIM12_CC1
		case PWM_TIM12_CC1 : 
            return {TimerIndex::Index12, TIM12, TIM_CHANNEL_1};
#endif
#ifdef PWM_TIM12_CC2
		case PWM_TIM12_CC2 : 
            return {TimerIndex::Index12, TIM12, TIM_CHANNEL_2};
#endif
#ifdef PWM_TIM12_CC3
		case PWM_TIM12_CC3 : 
            return {TimerIndex::Index12, TIM12, TIM_CHANNEL_3};
#endif
#ifdef PWM_TIM12_CC4
		case PWM_TIM12_CC4 : 
            return {TimerIndex::Index12, TIM12, TIM_CHANNEL_4};
#endif
#ifdef PWM_TIM13_CC1
		case PWM_TIM13_CC1 : 
            return {TimerIndex::Index13, TIM13, TIM_CHANNEL_1};
#endif
#ifdef PWM_TIM13_CC2
		case PWM_TIM13_CC2 : 
            return {TimerIndex::Index13, TIM13, TIM_CHANNEL_2};
#endif
#ifdef PWM_TIM13_CC3
		case PWM_TIM13_CC3 : 
            return {TimerIndex::Index13, TIM13, TIM_CHANNEL_3};
#endif
#ifdef PWM_TIM13_CC4
		case PWM_TIM13_CC4 : 
            return {TimerIndex::Index13, TIM13, TIM_CHANNEL_4};
#endif
#ifdef PWM_TIM14_CC1
		case PWM_TIM14_CC1 : 
            return {TimerIndex::Index14, TIM14, TIM_CHANNEL_1};
#endif
#ifdef PWM_TIM14_CC2
		case PWM_TIM14_CC2 : 
            return {TimerIndex::Index14, TIM14, TIM_CHANNEL_2};
#endif
#ifdef PWM_TIM14_CC3
		case PWM_TIM14_CC3 : 
            return {TimerIndex::Index14, TIM14, TIM_CHANNEL_3};
#endif
#ifdef PWM_TIM14_CC4
		case PWM_TIM14_CC4 : 
            return {TimerIndex::Index14, TIM14, TIM_CHANNEL_4};
#endif
#ifdef PWM_TIM15_CC1
		case PWM_TIM15_CC1 : 
            return {TimerIndex::Index15, TIM15, TIM_CHANNEL_1};
#endif
#ifdef PWM_TIM15_CC2
		case PWM_TIM15_CC2 : 
            return {TimerIndex::Index15, TIM15, TIM_CHANNEL_2};
#endif
#ifdef PWM_TIM15_CC3
		case PWM_TIM15_CC3 : 
            return {TimerIndex::Index15, TIM15, TIM_CHANNEL_3};
#endif
#ifdef PWM_TIM15_CC4
		case PWM_TIM15_CC4 : 
            return {TimerIndex::Index15, TIM15, TIM_CHANNEL_4};
#endif
#ifdef PWM_TIM16_CC1
		case PWM_TIM16_CC1 : 
            return {TimerIndex::Index16, TIM16, TIM_CHANNEL_1};
#endif
#ifdef PWM_TIM16_CC2
		case PWM_TIM16_CC2 : 
            return {TimerIndex::Index16, TIM16, TIM_CHANNEL_2};
#endif
#ifdef PWM_TIM16_CC3
		case PWM_TIM16_CC3 : 
            return {TimerIndex::Index16, TIM16, TIM_CHANNEL_3};
#endif
#ifdef PWM_TIM16_CC4
		case PWM_TIM16_CC4 : 
            return {TimerIndex::Index16, TIM16, TIM_CHANNEL_4};
#endif
#ifdef PWM_TIM17_CC1
		case PWM_TIM17_CC1 : 
            return {TimerIndex::Index17, TIM17, TIM_CHANNEL_1};
#endif
#ifdef PWM_TIM17_CC2
		case PWM_TIM17_CC2 : 
            return {TimerIndex::Index17, TIM17, TIM_CHANNEL_2};
#endif
#ifdef PWM_TIM17_CC3
		case PWM_TIM17_CC3 : 
            return {TimerIndex::Index17, TIM17, TIM_CHANNEL_3};
#endif
#ifdef PWM_TIM17_CC4
		case PWM_TIM17_CC4 : 
            return {TimerIndex::Index17, TIM17, TIM_CHANNEL_4};
#endif
#ifdef PWM_TIM18_CC1
		case PWM_TIM18_CC1 : 
            return {TimerIndex::Index18, TIM18, TIM_CHANNEL_1};
#endif
#ifdef PWM_TIM18_CC2
		case PWM_TIM18_CC2 : 
            return {TimerIndex::Index18, TIM18, TIM_CHANNEL_2};
#endif
#ifdef PWM_TIM18_CC3
		case PWM_TIM18_CC3 : 
            return {TimerIndex::Index18, TIM18, TIM_CHANNEL_3};
#endif
#ifdef PWM_TIM18_CC4
		case PWM_TIM18_CC4 : 
            return {TimerIndex::Index18, TIM18, TIM_CHANNEL_4};
#endif
#ifdef PWM_TIM19_CC1
		case PWM_TIM19_CC1 : 
            return {TimerIndex::Index19, TIM19, TIM_CHANNEL_1};
#endif
#ifdef PWM_TIM19_CC2
		case PWM_TIM19_CC2 : 
            return {TimerIndex::Index19, TIM19, TIM_CHANNEL_2};
#endif
#ifdef PWM_TIM19_CC3
		case PWM_TIM19_CC3 : 
            return {TimerIndex::Index19, TIM19, TIM_CHANNEL_3};
#endif
#ifdef PWM_TIM19_CC4
		case PWM_TIM19_CC4 : 
            return {TimerIndex::Index19, TIM19, TIM_CHANNEL_4};
#endif
#ifdef PWM_TIM20_CC1
		case PWM_TIM20_CC1 : 
            return {TimerIndex::Index20, TIM20, TIM_CHANNEL_1};
#endif
#ifdef PWM_TIM20_CC2
		case PWM_TIM20_CC2 : 
            return {TimerIndex::Index20, TIM20, TIM_CHANNEL_2};
#endif
#ifdef PWM_TIM20_CC3
		case PWM_TIM20_CC3 : 
            return {TimerIndex::Index20, TIM20, TIM_CHANNEL_3};
#endif
#ifdef PWM_TIM20_CC4
		case PWM_TIM20_CC4 : 
            return {TimerIndex::Index20, TIM20, TIM_CHANNEL_4};
#endif
#ifdef PWM_TIM21_CC1
		case PWM_TIM21_CC1 : 
            return {TimerIndex::Index21, TIM21, TIM_CHANNEL_1};
#endif
#ifdef PWM_TIM21_CC2
		case PWM_TIM21_CC2 : 
            return {TimerIndex::Index21, TIM21, TIM_CHANNEL_2};
#endif
#ifdef PWM_TIM21_CC3
		case PWM_TIM21_CC3 : 
            return {TimerIndex::Index21, TIM21, TIM_CHANNEL_3};
#endif
#ifdef PWM_TIM21_CC4
		case PWM_TIM21_CC4 : 
            return {TimerIndex::Index21, TIM21, TIM_CHANNEL_4};
#endif
#ifdef PWM_TIM22_CC1
		case PWM_TIM22_CC1 : 
            return {TimerIndex::Index22, TIM22, TIM_CHANNEL_1};
#endif
#ifdef PWM_TIM22_CC2
		case PWM_TIM22_CC2 : 
            return {TimerIndex::Index22, TIM22, TIM_CHANNEL_2};
#endif
#ifdef PWM_TIM22_CC3
		case PWM_TIM22_CC3 : 
            return {TimerIndex::Index22, TIM22, TIM_CHANNEL_3};
#endif
#ifdef PWM_TIM22_CC4
		case PWM_TIM22_CC4 : 
            return {TimerIndex::Index22, TIM22, TIM_CHANNEL_4};
#endif
		}

        //satisfy the compile warnings. should probably check this after calling the function to make sure we actually returned something
        return TimAndChannel();
	}
		
    void Stm32HalPwmService::InitInput(uint16_t pin, float minFrequency)
    {
        if (!std::isfinite(minFrequency) || minFrequency <= 0.0f) return;

        if (pin == 0 || pin == 0xFFFF)
            return;

        TimAndChannel timAndChannel = Stm32HalPwmPinToTimAndChannel(pin);
        if (!timAndChannel.TIM) return;

        EnableTimerClock(timAndChannel.Index);

        // Select timer resolution.
        uint32_t prescaler = (HAL_RCC_GetSysClockFreq() / minFrequency) / 65535;

        if (_timFrequencyLocked[timAndChannel.Index] && timAndChannel.TIM->PSC != prescaler)
            return;
        _timFrequencyLocked[timAndChannel.Index] = true;
        EnableTimerInterrupts(timAndChannel.Index);

        TIM_HandleTypeDef TIM_Handle = TimInit(timAndChannel.Index, prescaler, 65535U);
        EnableGPIOClock(pin);

        TIM_IC_InitTypeDef TIM_IC_InitStruct = {0};

        TIM_IC_InitStruct.ICPolarity = (timAndChannel.TIM_Channel == TIM_CHANNEL_1 || timAndChannel.TIM_Channel == TIM_CHANNEL_3)? TIM_INPUTCHANNELPOLARITY_RISING : TIM_INPUTCHANNELPOLARITY_FALLING;
        TIM_IC_InitStruct.ICSelection = TIM_ICSELECTION_DIRECTTI;
        TIM_IC_InitStruct.ICPrescaler = TIM_ICPSC_DIV1;
        TIM_IC_InitStruct.ICFilter = 0;

        HAL_TIM_IC_ConfigChannel(&TIM_Handle, &TIM_IC_InitStruct, timAndChannel.TIM_Channel);

        TIM_IC_InitStruct.ICPolarity = (timAndChannel.TIM_Channel == TIM_CHANNEL_1 || timAndChannel.TIM_Channel == TIM_CHANNEL_3)? TIM_INPUTCHANNELPOLARITY_FALLING : TIM_INPUTCHANNELPOLARITY_RISING;
        TIM_IC_InitStruct.ICSelection = TIM_ICSELECTION_INDIRECTTI;

        switch(timAndChannel.TIM_Channel)
        {
            case TIM_CHANNEL_1:
                HAL_TIM_IC_ConfigChannel(&TIM_Handle, &TIM_IC_InitStruct, TIM_CHANNEL_2);
                __HAL_TIM_ENABLE_IT(&TIM_Handle, TIM_IT_CC1);
                __HAL_TIM_ENABLE_IT(&TIM_Handle, TIM_IT_CC2);
                HAL_TIM_IC_Start_IT(&TIM_Handle, TIM_CHANNEL_2);
                break;
            case TIM_CHANNEL_2:
                HAL_TIM_IC_ConfigChannel(&TIM_Handle, &TIM_IC_InitStruct, TIM_CHANNEL_1);
                __HAL_TIM_ENABLE_IT(&TIM_Handle, TIM_IT_CC1);
                __HAL_TIM_ENABLE_IT(&TIM_Handle, TIM_IT_CC2);
                HAL_TIM_IC_Start_IT(&TIM_Handle, TIM_CHANNEL_1);
                break;
            case TIM_CHANNEL_3:
                HAL_TIM_IC_ConfigChannel(&TIM_Handle, &TIM_IC_InitStruct, TIM_CHANNEL_4);
                __HAL_TIM_ENABLE_IT(&TIM_Handle, TIM_IT_CC3);
                __HAL_TIM_ENABLE_IT(&TIM_Handle, TIM_IT_CC4);
                HAL_TIM_IC_Start_IT(&TIM_Handle, TIM_CHANNEL_4);
                break;
            case TIM_CHANNEL_4:
                HAL_TIM_IC_ConfigChannel(&TIM_Handle, &TIM_IC_InitStruct, TIM_CHANNEL_3);
                __HAL_TIM_ENABLE_IT(&TIM_Handle, TIM_IT_CC3);
                __HAL_TIM_ENABLE_IT(&TIM_Handle, TIM_IT_CC4);
                HAL_TIM_IC_Start_IT(&TIM_Handle, TIM_CHANNEL_3);
                break;
        }
        HAL_TIM_IC_Start_IT(&TIM_Handle, timAndChannel.TIM_Channel);

        GPIO_InitTypeDef GPIO_InitStruct = {0};
        GPIO_InitStruct.Pin = PinToGPIO_Pin(pin);
        GPIO_InitStruct.Mode = GPIO_MODE_AF_INPUT;
        GPIO_InitStruct.Pull = GPIO_NOPULL;
        GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
        HAL_GPIO_Init(PinToGPIO(pin), &GPIO_InitStruct);
    }

    void Stm32HalPwmService::InitOutput(uint16_t pin, float periodSeconds, float pulseWidth)
    {
        if (!IsValidOutput(periodSeconds, pulseWidth)) return;

        if (pin == 0 || pin == 0xFFFF)
            return;

        TimAndChannel timAndChannel = Stm32HalPwmPinToTimAndChannel(pin);
        if (!timAndChannel.TIM) return;

        EnableTimerClock(timAndChannel.Index);

        // Select timer resolution.
        uint32_t prescaler = (HAL_RCC_GetSysClockFreq() * periodSeconds) / 65535;

        const uint16_t period = static_cast<uint16_t>(
            HAL_RCC_GetSysClockFreq() * periodSeconds / (prescaler + 1) - 1);
        TIM_HandleTypeDef TIM_Handle = TimInit(timAndChannel.Index, prescaler, period);
        EnableGPIOClock(pin);

        TIM_OC_InitTypeDef TIM_OC_InitStruct = {0};

        TIM_OC_InitStruct.OCMode = TIM_OCMODE_PWM1;
        TIM_OC_InitStruct.Pulse = (TIM_Handle.Init.Period + 1.0f) * pulseWidth / periodSeconds;
        TIM_OC_InitStruct.OCPolarity = TIM_OCPOLARITY_HIGH;
        TIM_OC_InitStruct.OCFastMode = TIM_OCFAST_ENABLE;
        TIM_OC_InitStruct.OCIdleState = TIM_OCIDLESTATE_RESET;
        HAL_TIM_PWM_ConfigChannel(&TIM_Handle, &TIM_OC_InitStruct, timAndChannel.TIM_Channel);

        GPIO_InitTypeDef GPIO_InitStruct = {0};
        GPIO_InitStruct.Pin = PinToGPIO_Pin(pin);
        GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
        GPIO_InitStruct.Pull = GPIO_NOPULL;
        GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
        HAL_GPIO_Init(PinToGPIO(pin), &GPIO_InitStruct);

        HAL_TIM_PWM_Start(&TIM_Handle, timAndChannel.TIM_Channel);
    }

	void Stm32HalPwmService::ReadPeriodAndPulseWidth(uint16_t pin, float& periodSeconds, float& pulseWidth)
	{
		periodSeconds = 0.0f;
        pulseWidth = 0.0f;
		if (pin == 0 || pin == 0xFFFF)
			return;
		
		TimAndChannel timAndChannel = Stm32HalPwmPinToTimAndChannel(pin);
        if (!timAndChannel.TIM) return;
        const unsigned channel = timAndChannel.TIM_Channel / 4U;
        const uint32_t mode = channel < 2 ? timAndChannel.TIM->CCMR1 : timAndChannel.TIM->CCMR2;
        if (((mode >> ((channel % 2U) * 8U)) & 3U) == 0U)
        {
            const float tickSeconds = static_cast<float>(timAndChannel.TIM->PSC + 1U) / HAL_RCC_GetSysClockFreq();
            periodSeconds = (timAndChannel.TIM->ARR + 1.0f) * tickSeconds;
            uint32_t compare = 0;
            switch (timAndChannel.TIM_Channel)
            {
                case TIM_CHANNEL_1: compare = timAndChannel.TIM->CCR1; break;
                case TIM_CHANNEL_2: compare = timAndChannel.TIM->CCR2; break;
                case TIM_CHANNEL_3: compare = timAndChannel.TIM->CCR3; break;
                case TIM_CHANNEL_4: compare = timAndChannel.TIM->CCR4; break;
            }
            pulseWidth = compare * tickSeconds;
            return;
        }


		uint8_t iCMinus1 = 0;
		uint8_t iCMinus1Neg = 0;
		
		switch(timAndChannel.TIM_Channel)
		{
			case TIM_CHANNEL_1:
				iCMinus1 = 0;
				iCMinus1Neg = 1;
				break;
			case TIM_CHANNEL_2:
				iCMinus1 = 1;
				iCMinus1Neg = 0;
				break;
			case TIM_CHANNEL_3:
				iCMinus1 = 2;
				iCMinus1Neg = 3;
				break;
			case TIM_CHANNEL_4:
				iCMinus1 = 3;
				iCMinus1Neg = 2;
				break;
		}

        // Capture arrays are updated by the timer ISR. Snapshot the related
        // edges together so one read cannot straddle an interrupt update.
        const uint32_t interruptMask = __get_PRIMASK();
        __disable_irq();
		int32_t pulseTick = static_cast<int32_t>(_timCurrentCC[timAndChannel.Index][iCMinus1Neg]) - _timCurrentCC[timAndChannel.Index][iCMinus1];
		if(pulseTick < 0)
			pulseTick = static_cast<int32_t>(_timCurrentCC[timAndChannel.Index][iCMinus1Neg]) - _timPreviousCC[timAndChannel.Index][iCMinus1];
		if (pulseTick < 0)
			pulseTick = (static_cast<int32_t>(_timCurrentCC[timAndChannel.Index][iCMinus1Neg]) - _timCurrentCC[timAndChannel.Index][iCMinus1]) + 65535;
		uint16_t periodTick = _timCurrentCC[timAndChannel.Index][iCMinus1] - _timPreviousCC[timAndChannel.Index][iCMinus1];
        __set_PRIMASK(interruptMask);
				
		float clockFactor = static_cast<float>(timAndChannel.TIM->PSC + 1) / HAL_RCC_GetSysClockFreq();

		pulseWidth = periodTick == 0 ? 0.0f : pulseTick * clockFactor;
		periodSeconds = periodTick * clockFactor;
		
		return;
	}
	
    void Stm32HalPwmService::WriteDuty(uint16_t pin, float duty)
    {
        if (pin == 0 || pin == 0xFFFF || !std::isfinite(duty) || duty < 0.0f || duty > 1.0f) return;
        TimAndChannel timer = Stm32HalPwmPinToTimAndChannel(pin);
        if (!timer.TIM) return;
        const uint32_t compare = (timer.TIM->ARR + 1.0f) * duty;
        switch (timer.TIM_Channel)
        {
            case TIM_CHANNEL_1: timer.TIM->CCR1 = compare; break;
            case TIM_CHANNEL_2: timer.TIM->CCR2 = compare; break;
            case TIM_CHANNEL_3: timer.TIM->CCR3 = compare; break;
            case TIM_CHANNEL_4: timer.TIM->CCR4 = compare; break;
        }
    }

    void Stm32HalPwmService::WritePulseWidth(uint16_t pin, float pulseWidth)
    {
        const float period = ReadPeriod(pin);
        if (IsValidOutput(period, pulseWidth)) WriteDuty(pin, pulseWidth / period);
    }

    void Stm32HalPwmService::WritePeriodAndPulseWidth(uint16_t pin, float periodSeconds, float pulseWidth)
    {
        if (pin == 0 || pin == 0xFFFF || !IsValidOutput(periodSeconds, pulseWidth)) return;
        TimAndChannel timer = Stm32HalPwmPinToTimAndChannel(pin);
        if (!timer.TIM) return;
        const uint32_t clock = HAL_RCC_GetSysClockFreq();
        const uint32_t prescaler = (clock * periodSeconds) / 65535.0f;
        const uint32_t period = clock * periodSeconds / (prescaler + 1.0f);
        if (period == 0U) return;
        // Stage prescaler, period and compare together using timer preload.
        timer.TIM->CR1 |= TIM_CR1_ARPE | TIM_CR1_UDIS;
        if (timer.TIM_Channel < TIM_CHANNEL_3)
            timer.TIM->CCMR1 |= 1U << (3U + (timer.TIM_Channel / 4U) * 8U);
        else
            timer.TIM->CCMR2 |= 1U << (3U + ((timer.TIM_Channel / 4U) - 2U) * 8U);
        timer.TIM->PSC = prescaler;
        timer.TIM->ARR = period - 1U;
        WriteDuty(pin, pulseWidth / periodSeconds);
        timer.TIM->CR1 &= ~TIM_CR1_UDIS;
    }
}
