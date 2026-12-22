# GSUSB CAN service

Build with the core EmbeddedIOServices target and link
`EmbeddedIOServicesGSUSB` from this directory.

`CommunicationService_GSUSB` implements the Candlelight/gs_usb host protocol,
including bitrate configuration, 16 outstanding receive requests, ordered
receive dispatch and 10 outstanding writes. It exposes the classic gs_usb
frame format through `ICommunicationService`. `CANService_GSUSB` converts those
frames to CAN frames and matches transmit echoes. The CAN service also
configures the ISO-TP receive burst and transmit window.

For a native platform, construct the protocol driver with an implementation
of `IUSBHostService`, then pass it to the CAN service:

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

For the browser, add the `Web` subdirectory of this driver and link
`EmbeddedIOServicesGSUSBWeb` alongside the generic Web hardware abstraction.
Call `BindGSUSBServices()` after registering the base communication and USB
host interfaces. `Web/WebGSUSBService.js` adapts the native service to the
JavaScript communication interface and starts the browser's permission prompt
during user activation. The CAN service can use the native USB transport
directly in the same WASM module.
