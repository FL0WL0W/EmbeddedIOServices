#pragma once

#include <cstdint>

namespace EmbeddedIOServices
{
    // SAE J2716 fast channel. Data nibbles are packed in wire order, first
    // nibble most significant. Status is separate from the data CRC.
    class ISENTService
    {
    public:
        struct Frame
        {
            uint32_t Data;
            uint8_t Status;
            bool Valid;
        };
        virtual ~ISENTService() = default;
        virtual bool InitSENT(uint16_t pin, uint16_t tickNanoseconds, uint8_t nibbles, bool legacyCRC) = 0;
        virtual Frame ReadSENT(uint16_t pin) const = 0;
    };
}
