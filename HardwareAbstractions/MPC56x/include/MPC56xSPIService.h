#ifndef MPC56X_SPI_SERVICE_H
#define MPC56X_SPI_SERVICE_H
#include "ISPIService.h"
#include "MPC56x.h"

namespace MPC56x
{
    struct MPC56xSPIServiceConfiguration
    {
        std::uint32_t SystemClockHz;
        std::uint32_t ClockSpeedHz;
        std::uint8_t ChipSelect = 0U;
        std::uint8_t BitsPerWord = 16U;
        bool IdleHigh = false;
        bool CaptureOnTrailingEdge = false;
        std::uint32_t ChipSelectToClockNanoseconds = 500U;
        std::uint32_t AfterTransferNanoseconds = 3000U;
        // Zero selects ChipSelect; otherwise select this active-low PCS mask.
        std::uint8_t ChipSelectMask = 0U;
        // Optional device framing for transfers with exactly this many words.
        // The command array must outlive the service.
        const std::uint8_t* FrameCommands = nullptr;
        std::size_t FrameCommandCount = 0U;
    };
    // One owner of the QSPI peripheral. At most one 32-frame transfer in flight.
    // Buffers remain owned by the caller until Service invokes completion.
    class MPC56xSPIService final : public EmbeddedIOServices::ISPIService
    {
        volatile QSMCMRegisters& _qspi;
        const MPC56xSPIServiceConfiguration _configuration;
        std::uint8_t* _receive = nullptr;
        std::size_t _frames = 0U;
        EmbeddedIOServices::spi_transfer_callback_t _completion;
        std::uint16_t _delays = 0U;
        std::uint8_t _chipSelectMask = 0U;
        bool _valid = false, _pending = false;
    public:
        explicit MPC56xSPIService(const MPC56xSPIServiceConfiguration& configuration,
            volatile QSMCMRegisters& registers = QSMCM());
        bool Ready() override;
        bool Transfer(const std::uint8_t* tx, std::uint8_t* rx, std::size_t length,
            EmbeddedIOServices::spi_transfer_callback_t completion) override;
        void Service();
    };
}
#endif
