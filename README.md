# EmbeddedIOServices
This is a unit tested hardware abstraction for embedded systems. The timer service has a built in scheduling system that can be used to trigger callbacks at precise times. Testing with 32 callbacks being scheduled on a STM32F103, sub microsecond accuracy was observed.

# Interfaces that need to be implemented when adding new hardware abstraction
<ul>
  <li>IAnalogService</li>
  <ul>
    <li>InitPin(uint16 pin)</li>
    <li>ReadPin(uint16 pin)</li>
  </ul>
  <li>IDigitalService</li>
  <ul>
    <li>InitPin(uint16 pin, PinDirection direction)</li>
    <li>ReadPin(uint16 pin)</li>
    <li>WritePin(uint16 pin, bool value)</li>
    <li>ScheduleRecurringInterrupt(uint16 pin, CallBack callBack)
    <li>ScheduleNextInterrupt(uint16 pin, CallBack callBack)
  </ul>
  <li>IPwmService (period/pulse width in seconds, frequency in Hz, duty from 0 to 1)</li>
  <ul>
    <li>InitInput(uint16 pin, float minFrequency)</li>
    <li>InitOutput(uint16 pin, float period, float pulseWidth)</li>
    <li>ReadPeriodAndPulseWidth(uint16 pin, float&amp; period, float&amp; pulseWidth)</li>
    <li>ReadPeriod(uint16 pin), ReadPeriodAndDutyCycle(uint16 pin, float&amp; period, float&amp; dutyCycle)</li>
    <li>WritePeriodAndPulseWidth(uint16 pin, float period, float pulseWidth)</li>
    <li>WritePeriodAndDutyCycle(uint16 pin, float period, float dutyCycle)</li>
    <li>WritePeriod(uint16 pin, float period) preserves duty</li>
    <li>ReadFrequencyAndPulseWidth(uint16 pin, float&amp; frequency, float&amp; pulseWidth)</li>
    <li>ReadFrequency(uint16 pin), ReadPulseWidth(uint16 pin), ReadDuty(uint16 pin)</li>
    <li>ReadFrequencyAndDuty(uint16 pin, float&amp; frequency, float&amp; duty)</li>
    <li>WriteFrequencyAndPulseWidth(uint16 pin, float frequency, float pulseWidth)</li>
    <li>WriteFrequencyAndDuty(uint16 pin, float frequency, float duty)</li>
    <li>WriteFrequency(uint16 pin, float frequency) preserves duty</li>
    <li>WritePulseWidth(uint16 pin, float pulseWidth), WriteDuty(uint16 pin, float duty) preserve frequency</li>
  </ul>
  <p>The combined period/pulse-width methods and initialization methods are
  hardware primitives. All other methods have virtual defaults. Output reads
  return configured timing; input reads return captured timing, or zero when
  unavailable. Shared timer compatibility is a configuration responsibility.
  Some backends still have unimplemented input capture; the template backend
  demonstrates cached output readback.</p>
  <li>ITimerService</li>
  <ul>
    <li>GetTick()</li>
    <li>GetTicksPerSecond()</li>
    <li>ScheduleCallBack(tick_t tick) <= this is to call ReturnCallBack() at that tick</li>
  </ul>
  <li>ICommunicationService (UART, TCP Socket, WebSocket, etc.)</li>
  <ul>
    <li>Call Receive(void* data, size_t length) when data received</li>
    <li>Send(void* data, size_t length)</li>
  </ul>
  <li>ICANService (UART, TCP Socket, WebSocket, etc.)</li>
  <ul>
    <li>Receive(CANIdentifier_t identifier, CANData_t data, uint8_t dataLength) when data received</li>
    <li>Send(CANIdentifier_t identifier, CANData_t data, uint8_t dataLength)</li>
  </ul>
</ul>

# Currently Supported Microcontroller
<ul>
  <li>STM32F103Cx</li>
  <li>STM32F401CC</li>
  <li>Full Stm32 Line, just add Stm32HalConf.h</li>
  <li>W806 and W801</li>
  <li>ESP32</li>
</ul>
  
