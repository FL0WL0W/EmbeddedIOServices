#pragma once

namespace EmbeddedIOServices {
// Register the gs_usb byte transport after ICommunicationService and
// IUSBHostService have been registered in the WASM module.
void BindGSUSBServices();
}
