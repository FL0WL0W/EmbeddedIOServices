# MPC56x (MPC561/562/563/564 RCPU)

Polling CAN and QSPI services for the MPC56x generation. These peripherals use
TouCAN and QSMCM registers, with different layouts from MPC55xx FlexCAN2/DSPI.
Register definitions follow [MPC561RM Rev. 1.2](https://www.nxp.com/docs/en/data-sheet/MPC561RM.pdf),
chapters 15 and 16. Compile the two `src/*.cpp` files and add `include/` alongside
the normal EmbeddedIOServices includes.

`MPC56xCANService::Instance()` implements `ICANService`. Initialize each desired
`CANModule::A`, `B`, or `C` with its actual inherited IMB3 clock and baud rate,
then call `Poll(module)` repeatedly. Bus numbers 0/1/2 correspond to A/B/C.
CAN C requires board-specific pin multiplexing before use. Initialization returns
false for unsupported bit timings, invalid modules, repeated initialization, or
a freeze acknowledgement timeout.

Each module has four standard RX buffers, four extended RX buffers, and eight
TX buffers. TX buffers form an ordered queue, activating one frame at a time.
Completion callbacks run after transmission; callbacks can submit more frames.
The `ICANService` interface has no failure return; queue overflow drops the new
frame without a completion callback. Callback-paced ISO-TP avoids that overflow.
Flags use TouCAN's read-one/write-zero semantics. This service is single-threaded;
call it only from the polling loop. Bootloader interrupts can remain enabled
provided their handlers do not use this service or its selected CAN peripheral.

`MPC56xSPIService` implements the shared `ISPIService` contract. One instance owns
the QSPI module. Supply IMB3 and desired SPI clock frequencies, active-low chip
select 0..3, 8- or 16-bit frames, polarity, phase, and transfer delays. `Transfer`
accepts one transaction of up to 32 frames; call `Service()` until the completion
callback fires. Byte buffers use wire order (high byte first for 16-bit frames).
Buffers stay valid until completion. `Ready()` returns false for an invalid
configuration or a pending transaction. Peripheral faults/timeouts do not produce
a successful completion; fault recovery is deferred.

The loader must finish any SPI transaction before handing over the peripheral.
Clock/PLL, memory controller, external transceiver enable, and board pin selection
remain the board/loader's responsibility. No timer, digital, analog, or flash
abstractions are included here.
