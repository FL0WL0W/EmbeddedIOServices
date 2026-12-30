#pragma once

#include "IDigitalService.h"
#include "IETPUService.h"

namespace MPC5xxx
{
    // Output routes only. Input/interrupt pins stay on MPC5xxxDigitalService.
    class MPC5xxxETPUDigitalService final : public EmbeddedIOServices::IDigitalService
    {
        IETPUService &_service;
    public:
        explicit MPC5xxxETPUDigitalService(IETPUService &service) : _service(service) {}
        void InitPin(uint16_t, EmbeddedIOServices::PinDirection) override {}
        bool Read(uint16_t channel) override { return _service.Read(channel); }
        void Write(uint16_t channel, bool value) override { _service.Write(channel, value); }
        void AttachInterrupt(uint16_t, EmbeddedIOServices::ITimerService &,
            EmbeddedIOServices::digital_interrupt_callback_t) override {}
        void DetachInterrupt(uint16_t) override {}
    };
}
