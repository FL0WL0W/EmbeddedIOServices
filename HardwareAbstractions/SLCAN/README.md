# SLCAN CAN service

`CANService_SLCAN` implements `ICANService` over a byte-oriented
`ICommunicationService`, such as UART, WebSerial or a socket transport that
supports the SLCAN protocol. Call `Initialize(bitRate)` to configure and open
the CAN channel, then use the standard CAN and ISO-TP service interfaces.

Build with the core EmbeddedIOServices target and link
`EmbeddedIOServicesSLCAN` from this directory.
