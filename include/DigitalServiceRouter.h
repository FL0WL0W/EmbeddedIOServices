#ifndef DIGITALSERVICEROUTER_H
#define DIGITALSERVICEROUTER_H

#include "IDigitalService.h"
#include "PinRouter.h"

namespace EmbeddedIOServices
{
    template<typename Mapper>
    class DigitalServiceRouter final : public IDigitalService,
        private Detail::PinRouter<IDigitalService, Mapper>
    {
        using Base = Detail::PinRouter<IDigitalService, Mapper>;
    public:
        explicit DigitalServiceRouter(Mapper mapper) : Base(std::move(mapper)) {}

        void InitPin(digitalpin_t pin, PinDirection direction) override
        {
            this->template Forward<&IDigitalService::InitPin>(pin,
                direction == Out ? PinAccess::Output : PinAccess::Input, direction);
        }

        bool Read(digitalpin_t pin) override
        {
            return this->template Forward<&IDigitalService::Read>(pin, PinAccess::Read);
        }

        void Write(digitalpin_t pin, bool value) override
        {
            this->template Forward<&IDigitalService::Write>(pin, PinAccess::Output, value);
        }

        void AttachInterrupt(digitalpin_t pin, ITimerService &timerService,
            digital_interrupt_callback_t callBack) override
        {
            this->template Forward<&IDigitalService::AttachInterrupt>(
                pin, PinAccess::Input, timerService, std::move(callBack));
        }

        void DetachInterrupt(digitalpin_t pin) override
        {
            this->template Forward<&IDigitalService::DetachInterrupt>(pin, PinAccess::Input);
        }
    };
}
#endif
