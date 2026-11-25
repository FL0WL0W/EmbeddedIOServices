# MCP2515 CAN service

`MCP2515_CANService` implements `ICANService` without platform SPI, GPIO,
interrupt, or RTOS dependencies. Like ATTiny427Expander, it exposes `Transmit()`
and `Receive()` for a caller-owned transport. It is not connected to the flasher.

Construct it with a running `ITimerService` and a CAN bus number, then call
`Initialize(oscillatorHz, bitRateHz, mode)`. Initialization is asynchronous:
continue pumping transactions until `IsReady()` or `GetError()` reports failure.
The timer only supplies timestamps for reset delay and mode-change timeout;
this driver never schedules timer callbacks or busy-waits.

For each transaction:

1. Call `Transmit(tx, capacity)` with at least `TransactionBufferSize` bytes.
2. If nonzero, assert CS and exchange exactly the returned byte count over SPI.
3. Release CS, then call `Receive(rx, count)` with the entire full-duplex MISO
   response, including dummy bytes corresponding to the command/address.
4. Continue pumping. There can be only one outstanding transaction.

A zero length during reset means to try again after time has advanced. While
initialized, pumping polls receive and transmit status; INT may be used by the
caller to request additional polling, but initialization and outgoing sends
must also drive the transport. Only the platform chooses the polling cadence.
Do not join successive commands under one CS assertion. SPI mode, frequency,
chip-select timing, and physical CAN transceiver configuration belong to the
platform; follow the MCP2515 electrical specifications.

The service accepts standard and extended data frames on both receive buffers,
with RXB0 rollover enabled. It uses software callbacks for filtering. As with
the other `ICANService` implementations, IDs above `0x7FF` transmit as extended
IDs; that interface cannot distinguish an extended ID below that value or
represent remote frames. Remote frames are drained without data callbacks.

Transmits use TXB0 and a fixed 16-entry FIFO to preserve submission order.
The FIFO uses `CircularBuffer`; its state byte stores DLC + 1 (1..9), allowing
zero-length frames while reserving state zero for an empty queue. The 16-frame
limit includes the active frame, which is held separately after it is popped.
`TrySend()` reports backpressure; `Send()` follows the existing void interface
and drops rejected frames. Completion callbacks run only after CAN success and
flag acknowledgement. Hardware automatically retries CAN transmission errors;
bus-off and overflow status remain inspectable through `GetErrorFlags()`.
No software retry, SPI-error recovery, or CAN transmit timeout is implicit.

All access must be serialized by the caller. CAN receive/completion callbacks
can enqueue sends but must not recursively pump SPI or reinitialize the service.
Stop the platform transport before destroying the object. A malformed SPI reply
is rejected without advancing state; the platform must supply the correct reply
or discard/recreate the service after a failed transaction.

Bit timing is calculated for an exact requested rate, with SJW=1 and single
sampling, preferring a sample point near 80%. For example, 8 MHz supports
500 kbit/s but cannot provide valid 1 Mbit/s timing. Normal, loopback, and
listen-only modes are available.

Protocol/register reference: [Microchip MCP2515 datasheet, DS20001801K](https://ww1.microchip.com/downloads/en/DeviceDoc/MCP2515-Family-Data-Sheet-DS20001801K.pdf).
