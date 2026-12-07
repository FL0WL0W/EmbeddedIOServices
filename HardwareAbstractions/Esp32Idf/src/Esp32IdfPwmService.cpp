#include "Esp32IdfPwmService.h"
#include <algorithm>
#include <cmath>
#include "driver/ledc.h"

using namespace EmbeddedIOServices;

namespace Esp32
{
    void Esp32IdfPwmService::InitInput(pwmpin_t pin, float minFrequency)
    {
        // LEDC is output-only. Input capture is not implemented by this backend.
        (void)pin;
        (void)minFrequency;
    }

    void Esp32IdfPwmService::InitOutput(pwmpin_t pin, float periodSeconds, float pulseWidth)
    {
        if (pin == 0xFFFF || !IsValidOutput(periodSeconds, pulseWidth))
            return;
        const float frequency = 1.0f / periodSeconds;
        if (!std::isfinite(frequency) || frequency < 1.0f || frequency >= 4294967296.0f) return;
        if (_pinHandleMap.find(pin) != _pinHandleMap.end())
        {
            WritePeriodAndPulseWidth(pin, periodSeconds, pulseWidth);
            return;
        }
        if (_ledcTimerIdx >= LEDC_TIMER_MAX) return;
        const uint32_t hz = static_cast<uint32_t>(frequency);
        const uint8_t resolution = ledc_find_suitable_duty_resolution(80000000, hz);
        if (resolution == 0) return;
        const uint8_t timer = _ledcTimerIdx++;
        ledc_timer_config_t timerConfig = {};
        timerConfig.speed_mode = LEDC_LOW_SPEED_MODE;
        timerConfig.duty_resolution = static_cast<ledc_timer_bit_t>(resolution);
        timerConfig.timer_num = static_cast<ledc_timer_t>(timer);
        timerConfig.freq_hz = hz;
        timerConfig.clk_cfg = LEDC_USE_PLL_DIV_CLK;
        ESP_ERROR_CHECK(ledc_timer_config(&timerConfig));
        const float actualFrequency = ledc_get_freq(LEDC_LOW_SPEED_MODE, static_cast<ledc_timer_t>(timer));
        const uint32_t precision = 1U << resolution;
        const uint32_t dutyTicks = std::min(precision - 1U,
            static_cast<uint32_t>(std::round(pulseWidth * actualFrequency * precision)));
        ledc_channel_config_t channelConfig = {};
        channelConfig.gpio_num = pin;
        channelConfig.speed_mode = LEDC_LOW_SPEED_MODE;
        channelConfig.channel = static_cast<ledc_channel_t>(timer);
        channelConfig.intr_type = LEDC_INTR_DISABLE;
        channelConfig.timer_sel = static_cast<ledc_timer_t>(timer);
        channelConfig.duty = dutyTicks;
        channelConfig.hpoint = 0;
        ESP_ERROR_CHECK(ledc_channel_config(&channelConfig));
        _pinHandleMap.insert({pin, {timer, timer, resolution, static_cast<float>(dutyTicks) / precision}});
        if (pulseWidth == 0.0f || pulseWidth == periodSeconds)
            WriteDuty(pin, pulseWidth == 0.0f ? 0.0f : 1.0f);
    }

    void Esp32IdfPwmService::ReadPeriodAndPulseWidth(pwmpin_t pin, float& periodSeconds, float& pulseWidth)
    {
        periodSeconds = 0.0f;
        pulseWidth = 0.0f;
        const auto it = _pinHandleMap.find(pin);
        if (it == _pinHandleMap.end()) return;
        const float frequency = ledc_get_freq(LEDC_LOW_SPEED_MODE, static_cast<ledc_timer_t>(it->second.Timer));
        if (frequency > 0.0f)
        {
            periodSeconds = 1.0f / frequency;
            pulseWidth = it->second.Duty * periodSeconds;
        }
    }

    void Esp32IdfPwmService::WritePeriodAndPulseWidth(pwmpin_t pin, float periodSeconds, float pulseWidth)
    {
        if (!IsValidOutput(periodSeconds, pulseWidth)) return;
        const float frequency = 1.0f / periodSeconds;
        if (!std::isfinite(frequency) || frequency < 1.0f || frequency >= 4294967296.0f) return;
        auto it = _pinHandleMap.find(pin);
        if (it == _pinHandleMap.end()) return;
        const uint32_t hz = static_cast<uint32_t>(frequency);
        const uint8_t resolution = ledc_find_suitable_duty_resolution(80000000, hz);
        if (resolution == 0) return;
        ledc_timer_config_t config = {};
        config.speed_mode = LEDC_LOW_SPEED_MODE;
        config.duty_resolution = static_cast<ledc_timer_bit_t>(resolution);
        config.timer_num = static_cast<ledc_timer_t>(it->second.Timer);
        config.freq_hz = hz;
        config.clk_cfg = LEDC_USE_PLL_DIV_CLK;
        ESP_ERROR_CHECK(ledc_timer_config(&config));
        it->second.Resolution = resolution;
        const float actualFrequency = ledc_get_freq(LEDC_LOW_SPEED_MODE, config.timer_num);
        WriteDuty(pin, std::min(1.0f, pulseWidth * actualFrequency));
    }

    void Esp32IdfPwmService::WriteDuty(pwmpin_t pin, float duty)
    {
        if (!std::isfinite(duty) || duty < 0.0f || duty > 1.0f) return;
        auto it = _pinHandleMap.find(pin);
        if (it == _pinHandleMap.end()) return;
        const auto channel = static_cast<ledc_channel_t>(it->second.Channel);
        if (duty == 0.0f || duty == 1.0f)
        {
            ESP_ERROR_CHECK(ledc_stop(LEDC_LOW_SPEED_MODE, channel, duty == 1.0f ? 1 : 0));
            it->second.Duty = duty;
            return;
        }
        const uint32_t precision = 1U << it->second.Resolution;
        const uint32_t ticks = std::min(precision - 1U, static_cast<uint32_t>(std::round(duty * precision)));
        ESP_ERROR_CHECK(ledc_set_duty(LEDC_LOW_SPEED_MODE, channel, ticks));
        ESP_ERROR_CHECK(ledc_update_duty(LEDC_LOW_SPEED_MODE, channel));
        it->second.Duty = static_cast<float>(ticks) / precision;
    }

    void Esp32IdfPwmService::WritePulseWidth(pwmpin_t pin, float pulseWidth)
    {
        const float period = ReadPeriod(pin);
        if (IsValidOutput(period, pulseWidth)) WriteDuty(pin, pulseWidth / period);
    }
}
