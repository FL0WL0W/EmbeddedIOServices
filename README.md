# EmbeddedIOServices
This is a unit tested hardware abstraction for embedded systems. The timer service has a built in scheduling system that can be used to trigger callbacks at precise times. Testing with 32 callbacks being scheduled on a STM32F103, sub microsecond accuracy was observed.

# Interfaces that need to be implemented when adding new hardware abstraction
<ul>
  <li>IAnalogService</li>
  <ul>
    <li>InitPin(uint16 pin)</li>
    <li>Read(uint16 pin)</li>
  </ul>
  <li>IDigitalService</li>
  <ul>
    <li>InitPin(uint16 pin, PinDirection direction)</li>
    <li>Read(uint16 pin)</li>
    <li>Write(uint16 pin, bool value)</li>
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
  <li>ISPIService (full-duplex SPI connection to one device)</li>
  <ul>
    <li>Ready()</li>
    <li>Transfer(const uint8_t* txData, uint8_t* rxData, size_t length, spi_transfer_callback_t completionCallback)</li>
  </ul>
  <li>IUSBHostService (asynchronous USB host)</li>
  <ul>
    <li>Ready()</li>
    <li>Open(USBDeviceFilter filter, Completion completion)</li>
    <li>ControlIn(USBControlRequest request, size_t length, Completion completion)</li>
    <li>ControlOut(USBControlRequest request, std::vector&lt;uint8_t&gt; data, Completion completion)</li>
    <li>BulkIn(uint8_t endpoint, size_t length, Completion completion)</li>
    <li>BulkOut(uint8_t endpoint, std::vector&lt;uint8_t&gt; data, Completion completion)</li>
    <li>Close(Completion completion)</li>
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
  <li>MPX5xxx</li>
  <li>MPC5xx</li>
</ul>
  

## Service routers

`DigitalServiceRouter<Mapper>`, `AnalogServiceRouter<Mapper>`, and
`PwmServiceRouter<Mapper>` implement the corresponding service interfaces.
They accept a mapping callable by value. A mapper returns `PinRoute<Service>`
containing a non-owning service pointer and that service's pin number:

```cpp
#include "PwmServiceRouter.h"
using namespace EmbeddedIOServices;

// mcuPwm and expanderPwm are existing IPwmService implementations.
PwmServiceRouter pwm([&](pwmpin_t pin) -> PinRoute<IPwmService> {
    switch (pin) {
        case 215: return {&mcuPwm, 202};
        case 310: return {&expanderPwm, 4};
        default: return {};
    }
});
pwm.InitOutput(215, 0.001f, 0.00025f);
pwm.WriteDuty(215, 0.5f); // Calls mcuPwm.WriteDuty(202, 0.5f).
```

A mapper may instead accept `(uint16_t pin, PinAccess access)`. Access is `Input`
for input initialization and digital interrupts, `Output` for output
initialization/writes, and `Read` for all reads (including output readback). This
allows separate feedback and control routing:

```cpp
DigitalServiceRouter digital(
    [&](digitalpin_t pin, PinAccess access) -> PinRoute<IDigitalService> {
        if (pin == 147) {
            if (access == PinAccess::Output) return {&mcuDigital, 196};
            return {&mcuDigital, 190};
        }
        return {};
    });
```

The router keeps no per-pin direction state. If initialization and read routing
are different, the mapper must select the intended readback/feedback service.
The router owns its mapper by value. Target services and any state referenced by
the mapper must outlive the router. A null service or translated pin
`0xFFFF` means unmapped. Reads then return false/zero and combined PWM reads clear
both outputs; writes, initialization, and interrupts do nothing. Public pin
`0xFFFF` bypasses the mapper entirely.

These C++17 templates allocate no memory or lookup tables. A switch, arithmetic
mapping, or constant table can be supplied by the caller. Empty mappers use
empty-base storage; stateful mappers store only their own state. Each call maps
once and forwards the same virtual method to the target service. In particular,
PWM helpers are all overridden by the router so optimized hardware methods are
preserved, and fallback calculations execute on the target service.
