#ifndef PINROUTER_H
#define PINROUTER_H

#include <cstdint>
#include <tuple>
#include <type_traits>
#include <utility>

namespace EmbeddedIOServices
{
    enum class PinAccess : uint8_t
    {
        Input,  // Input initialization and digital interrupts.
        Output, // Output initialization and writes.
        Read    // Input measurement or output readback.
    };

    template<typename Service>
    struct PinRoute
    {
        Service* service = nullptr;
        uint16_t pin = 0xFFFFU;
    };

    namespace Detail
    {
        // Tuple storage allows empty mappers to use empty-base optimization,
        // while also accepting final functors, lambdas, and stateful mappers.
        template<typename Service, typename Mapper>
        class PinRouter : private std::tuple<Mapper>
        {
        protected:
            explicit PinRouter(Mapper mapper)
                : std::tuple<Mapper>(std::move(mapper)) {}

            // For void methods, return whether a mapped call was made. Combined
            // reads can then clear outputs only for an unmapped pin.
            template<auto Method, typename... Args>
            auto Forward(uint16_t pin, PinAccess access, Args&&... args)
            {
                using Result = std::invoke_result_t<decltype(Method), Service&, uint16_t, Args...>;
                using ForwardResult = std::conditional_t<std::is_void_v<Result>, bool, Result>;
                // Null public pins never reach the mapper or hardware service.
                if (pin != 0xFFFFU)
                {
                    Mapper& mapper = std::get<0>(static_cast<std::tuple<Mapper>&>(*this));
                    const PinRoute<Service> route = Resolve(mapper, pin, access);
                    if (route.service != nullptr && route.pin != 0xFFFFU)
                    {
                        if constexpr (std::is_void_v<Result>)
                        {
                            (route.service->*Method)(route.pin, std::forward<Args>(args)...);
                            return true;
                        }
                        else
                            return (route.service->*Method)(route.pin, std::forward<Args>(args)...);
                    }
                }
                return ForwardResult{};
            }

        private:
            static PinRoute<Service> Resolve(Mapper& mapper, uint16_t pin, PinAccess access)
            {
                if constexpr (std::is_invocable_r_v<PinRoute<Service>, Mapper&, uint16_t, PinAccess>)
                    return mapper(pin, access);
                else
                {
                    static_assert(std::is_invocable_r_v<PinRoute<Service>, Mapper&, uint16_t>,
                        "Mapper must return PinRoute<Service> from (pin) or (pin, PinAccess)");
                    return mapper(pin);
                }
            }
        };
    }
}
#endif
