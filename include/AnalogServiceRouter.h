#ifndef ANALOGSERVICEROUTER_H
#define ANALOGSERVICEROUTER_H

#include "IAnalogService.h"
#include "PinRouter.h"

namespace EmbeddedIOServices
{
    template<typename Mapper>
    class AnalogServiceRouter final : public IAnalogService,
        private Detail::PinRouter<IAnalogService, Mapper>
    {
        using Base = Detail::PinRouter<IAnalogService, Mapper>;
    public:
        explicit AnalogServiceRouter(Mapper mapper) : Base(std::move(mapper)) {}

        void InitPin(analogpin_t pin) override
        {
            this->template Forward<&IAnalogService::InitPin>(pin, PinAccess::Input);
        }

        float Read(analogpin_t pin) override
        {
            return this->template Forward<&IAnalogService::Read>(pin, PinAccess::Read);
        }
    };
}
#endif
