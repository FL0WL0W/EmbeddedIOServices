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
