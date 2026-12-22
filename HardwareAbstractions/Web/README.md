# Web hardware abstraction

Build with Emscripten. Add the core EmbeddedIOServices directory first, then
this directory, and link `EmbeddedIOServicesWeb`.

`WebCommunicationService` wraps a JavaScript object exposing `Send(Uint8Array)`
and `Ready()`. The object can delegate to WebSerial, WebSocket, or a test
transport; C++ does not know which one it uses. Send's typed memory view is
borrowed and must be copied synchronously before JavaScript retains it.
Connection opening, closing, asynchronous write tracking, and errors belong
to the JavaScript host.

Deliver incoming bytes through the inherited `ICommunicationService::Receive()`
and retain its unconsumed suffix in the host transport. The C++ service has no
receive buffer. Applications can bind this interface directly or use the
editor's Embind/JavaScript bridge.

`WebTimerService` provides a wrapping microsecond clock using the browser's
monotonic clock. Its normal timer scheduling implementation uses Emscripten
one-shot timers and cancels an outstanding timer on destruction. SLCAN does
not schedule timers; ISO-TP only reads the clock for its existing timeouts.

The JavaScript object must outlive its C++ communication service, and the timer
must outlive consumers such as ISO-TP endpoints. Destroy CAN services before
their byte transport and timer services.

## USB host and gs_usb CAN adapters

`IUSBService` is the asynchronous platform-independent USB host interface.
A hardware implementation selects and claims a matching bulk interface,
performs control and bulk transfers, and serializes completion callbacks.
The host must complete or cancel all outstanding operations before finishing
`Close`.

`CommunicationService_GSUSB` implements the Candlelight/gs_usb host protocol,
including bitrate configuration, 16 outstanding receive requests, ordered
receive dispatch and 10 outstanding writes. It exposes the classic gs_usb
frame format through `ICommunicationService`. `CANService_GSUSB` converts those
frames to CAN frames and matches transmit echoes. The CAN service also
configures the ISO-TP receive burst and transmit window.

For a native platform, construct the protocol driver with an implementation
of `IUSBService`, then pass it to the CAN service:

```cpp
CommunicationService_GSUSB gsusb(&usbHost);
CANService_GSUSB can(&gsusb);
gsusb.Connect([&](std::string error) {
    if (!error.empty()) return;
    gsusb.Configure(500000, false, false, [&](std::string error) {
        // Use can.GetISOTPService(...) once configuration succeeds.
    });
});
```

The platform implementation, gs_usb byte transport, and CAN service must
outlive pending operations. Stop CAN consumers, close the USB transport and
wait for its completion before destroying it.

For the browser, `WebUSBService` (C++) bridges to the generic WebUSB host in
`src/WebUSBService.js`. Call `BindUSBServices()` after registering the base
`ICommunicationService` binding. `src/WebGSUSBService.js` adapts the native
service to the editor's JavaScript communication interface and starts the
browser permission prompt during user activation. In the same WASM module,
the CAN service can directly use the native gs_usb transport, avoiding a
JavaScript round trip for each CAN frame. The JavaScript USB host contains
only browser device selection, interface claiming and USB transfer calls.
