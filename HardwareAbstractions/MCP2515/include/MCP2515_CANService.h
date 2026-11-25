#ifndef MCP2515_CANSERVICE_H
#define MCP2515_CANSERVICE_H

#include "ICANService.h"
#include "CircularBuffer.h"
#include <cstddef>
#include <cstdint>

namespace EmbeddedIOServices
{
    // Protocol only: the caller owns SPI, CS, INT, and execution-context locking.
    class MCP2515_CANService final : public ICANService
    {
    public:
        enum class Mode : uint8_t { Normal = 0x00, Loopback = 0x40, ListenOnly = 0x60 };
        enum class Error : uint8_t { None, ConfigurationTimeout };
        static constexpr size_t TransactionBufferSize = 16;
        static constexpr size_t TransmitQueueCapacity = 16;

        explicit MCP2515_CANService(ITimerService *timerService, uint8_t busNumber = 0);
        MCP2515_CANService(const MCP2515_CANService&) = delete;
        MCP2515_CANService& operator=(const MCP2515_CANService&) = delete;

        // Frequencies are Hz. Returns false for unsupported exact bit timings,
        // invalid arguments, or a transaction/transmission still in progress.
        bool Initialize(uint32_t oscillatorFrequency, uint32_t bitRate, Mode mode = Mode::Normal);
        bool IsReady() const { return _ready; }
        Error GetError() const { return _error; }
        uint8_t GetErrorFlags() const { return _errorFlags; }
        uint32_t GetReceiveOverflowCount() const { return _receiveOverflowCount; }
        uint32_t GetTransmitOverflowCount() const { return _transmitOverflowCount; }

        // Each nonzero return is ONE full-duplex transaction under one CS pulse.
        // Exchange exactly that many bytes, release CS, then call Receive() with
        // the full MISO buffer, including bytes clocked during opcode/address.
        // Call again to advance initialization or poll RX/TX status, even if INT
        // is not asserted. Zero means waiting for Receive(), reset delay, or idle.
        size_t Transmit(uint8_t *data, size_t capacity = TransactionBufferSize);
        bool Receive(const uint8_t *data, size_t size);
        using ICANService::Receive;
        bool WaitingForResponse() const { return _waiting; }

        // Callback runs only after successful CAN transmission, never merely
        // after the SPI write. TrySend reports queue-full/unavailable failures.
        bool TrySend(CANIdentifier_t identifier, CANData_t data, uint8_t dataLength,
                     can_send_completion_callback_t completion = nullptr);
        void Send(CANIdentifier_t identifier, CANData_t data, uint8_t dataLength,
                  can_send_completion_callback_t completion = nullptr) override;

    private:
        enum class State : uint8_t
        {
            Stopped, Reset, WaitReset, CheckConfiguration, WriteTiming, WriteMasks,
            WriteReceive0, WriteReceive1, SetMode, CheckMode, Status, ClearOverflow,
            ReadReceive0, ReadReceive1, ClearReceive0, ClearReceive1,
            LoadTransmit, RequestTransmit, ClearTransmit
        };
        struct TransmitRequest
        {
            CANIdentifier_t Identifier = {};
            CANData_t Data = {};
            can_send_completion_callback_t Completion;
        };

        ITimerService * const _timerService;
        const uint8_t _busNumber;
        State _state = State::Stopped;
        Mode _mode = Mode::Normal;
        Error _error = Error::None;
        bool _ready = false;
        bool _waiting = false;
        bool _transmitting = false;
        bool _transmitComplete = false;
        size_t _responseSize = 0;
        tick_t _resetStarted = 0;
        tick_t _resetDelay = 0;
        tick_t _modeStarted = 0;
        tick_t _modeTimeout = 0;
        uint8_t _cnf1 = 0, _cnf2 = 0, _cnf3 = 0;
        uint8_t _pendingReceive = 0;
        uint8_t _errorFlags = 0;
        uint8_t _overflowFlags = 0;
        uint32_t _receiveOverflowCount = 0;
        uint32_t _transmitOverflowCount = 0;
        CircularBuffer<TransmitRequest, TransmitQueueCapacity> _transmitQueue;
        TransmitRequest _activeTransmit;
        // Queue state is DLC + 1: zero means empty, including for zero-DLC frames.
        uint8_t _activeTransmitState = 0;
        size_t _pendingTransmitCount = 0; // Queued plus the active CAN transmission.
        CANIdentifier_t _receivedIdentifier = {};
        CANData_t _receivedData = {};
        uint8_t _receivedLength = 0;
        bool _receivedRemote = false;

        bool ConfigureBitTiming(uint32_t oscillatorFrequency, uint32_t bitRate);
        State NextWork();
        void DecodeReceive(const uint8_t *data);
    };
}
#endif
