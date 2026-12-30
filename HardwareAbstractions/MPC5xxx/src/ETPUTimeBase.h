#pragma once

#include <cstdint>

namespace MPC5xxx::ETPUTimeBase
{
    constexpr uint32_t Mask = 0xffffff;
    constexpr uint32_t HalfRange = (Mask + 1) / 2;
    constexpr unsigned Divider = 16; // TCR1 = system clock / 2 / 8

    // Read 'now' after the capture. Only its epoch matters, provided the
    // edge is less than one 24-bit TCR1 period old, even across timer wrap.
    constexpr uint32_t Expand(uint32_t capture, uint32_t offset, uint32_t now)
    {
        const uint32_t value = (capture - offset) * Divider;
        return now - ((now - value) & (Divider * (Mask + 1) - 1));
    }
}
