#include "MPC56xSPIService.h"
#include <utility>

namespace MPC56x
{
    MPC56xSPIService::MPC56xSPIService(const MPC56xSPIServiceConfiguration& config,
        volatile QSMCMRegisters& registers) : _qspi(registers), _configuration(config)
    {
        if (config.ChipSelect > 3U || config.ChipSelectMask > 0xFU ||
            config.FrameCommandCount > 32U ||
            ((config.FrameCommands == nullptr) != (config.FrameCommandCount == 0U)) ||
            (config.BitsPerWord != 8U && config.BitsPerWord != 16U) ||
            config.ClockSpeedHz == 0U || config.SystemClockHz == 0U) return;
        const std::uint64_t denominator = 2ULL * config.ClockSpeedHz;
        const auto baud = (config.SystemClockHz + denominator - 1U) / denominator;
        const auto before = (std::uint64_t(config.SystemClockHz) * config.ChipSelectToClockNanoseconds +
            999999999ULL) / 1000000000ULL;
        const auto after = (std::uint64_t(config.SystemClockHz) * config.AfterTransferNanoseconds +
            31999999999ULL) / 32000000000ULL;
        if (baud > 255U || before > 127U || after > 255U) return;
        _qspi.MCR &= 0x7FFFU; // Leave SCI settings alone; exit STOP.
        // Interrupts may have been disabled halfway through a loader transfer.
        // Let that hardware queue finish before replacing its configuration.
        std::uint32_t remaining = 100000U;
        while ((_qspi.Control1 & 0x8000U) != 0U && remaining != 0U) --remaining;
        if ((_qspi.Control1 & 0x8000U) != 0U) return;
        _qspi.Control1 = 0U;
        _qspi.Control2 = 0U;
        _qspi.Control3 = 0U;
        _chipSelectMask = config.ChipSelectMask != 0U ? config.ChipSelectMask :
            static_cast<std::uint8_t>(1U << config.ChipSelect);
        const auto pin = static_cast<std::uint8_t>(_chipSelectMask << 3U);
        // PCS inactive high; MOSI/SCK outputs, MISO input. PCS0 is also SS.
        _qspi.Port = static_cast<std::uint16_t>((_qspi.Port & 0xFF80U) | 0x78U |
            (config.IdleHigh ? 4U : 0U));
        _qspi.PinAssignment |= static_cast<std::uint8_t>(pin | 0x0BU);
        _qspi.DataDirection = static_cast<std::uint8_t>((_qspi.DataDirection | pin | 0x0EU) & ~1U);
        _qspi.Control0 = static_cast<std::uint16_t>(0x8000U |
            ((config.BitsPerWord & 0xFU) << 10U) | (config.IdleHigh ? 0x0200U : 0U) |
            (config.CaptureOnTrailingEdge ? 0x0100U : 0U) | (baud < 2U ? 2U : baud));
        _delays = static_cast<std::uint16_t>(((before == 0U ? 1U : before) << 8U) |
            (after == 0U ? 1U : after));
        _valid = true;
    }
    bool MPC56xSPIService::Ready() { return _valid && !_pending; }
    bool MPC56xSPIService::Transfer(const std::uint8_t* tx, std::uint8_t* rx,
        std::size_t length, EmbeddedIOServices::spi_transfer_callback_t completion)
    {
        const std::size_t bytes = _configuration.BitsPerWord / 8U;
        if (!Ready() || tx == nullptr || length == 0U || length % bytes != 0U || length / bytes > 32U)
            return false;
        _frames = length / bytes;
        _receive = rx;
        _completion = std::move(completion);
        for (std::size_t i = 0U; i < _frames; ++i)
        {
            _qspi.Transmit[i] = bytes == 2U
                ? static_cast<std::uint16_t>((std::uint16_t(tx[i * 2U]) << 8U) | tx[i * 2U + 1U]) : tx[i];
            if (_configuration.FrameCommands != nullptr &&
                _configuration.FrameCommandCount == _frames)
                _qspi.Command[i] = _configuration.FrameCommands[i];
            else
            {
                // Keep CS asserted between frames; release it after the last one.
                _qspi.Command[i] = static_cast<std::uint8_t>(0x70U |
                    (i + 1U < _frames ? 0x80U : 0U) | (0xFU & ~_chipSelectMask));
            }
        }
        (void)_qspi.Status;
        _qspi.Status = 0U; // Read-one/write-zero flags.
        _qspi.Control2 = static_cast<std::uint16_t>((_frames - 1U) << 8U);
        _pending = true;
        #if defined(__powerpc__) || defined(__PPC__)
        asm volatile("eieio" ::: "memory");
        #endif
        _qspi.Control1 = static_cast<std::uint16_t>(0x8000U | _delays);
        return true;
    }
    void MPC56xSPIService::Service()
    {
        if (!_pending || (_qspi.Status & 0x80U) == 0U) return;
        _qspi.Control1 &= 0x7FFFU;
        const std::size_t bytes = _configuration.BitsPerWord / 8U;
        for (std::size_t i = 0U; i < _frames; ++i)
        {
            const auto word = _qspi.Receive[i];
            if (_receive == nullptr) continue;
            if (bytes == 2U) _receive[i * 2U] = static_cast<std::uint8_t>(word >> 8U);
            _receive[i * bytes + bytes - 1U] = static_cast<std::uint8_t>(word);
        }
        _qspi.Status = 0U;
        auto callback = std::move(_completion);
        _completion = nullptr;
        _pending = false;
        if (callback) callback();
    }
}
