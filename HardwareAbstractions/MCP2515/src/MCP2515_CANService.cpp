#include "MCP2515_CANService.h"
#include <algorithm>
#include <cstring>
#include <utility>

namespace EmbeddedIOServices
{
    MCP2515_CANService::MCP2515_CANService(ITimerService *timerService, uint8_t busNumber)
        : _timerService(timerService), _busNumber(busNumber) {}

    bool MCP2515_CANService::ConfigureBitTiming(uint32_t oscillatorFrequency, uint32_t bitRate)
    {
        // Exact baud rate, SJW=1, single sampling, closest to 80% sample point.
        // Prefer more time quanta when two choices have the same sample point.
        unsigned bestError = 1000, bestQuanta = 0;
        for (unsigned prescaler = 1; prescaler <= 64; ++prescaler)
        {
            const uint64_t divisor = uint64_t(2) * prescaler * bitRate;
            if (oscillatorFrequency % divisor != 0)
                continue;
            const unsigned quanta = oscillatorFrequency / divisor;
            if (quanta < 5 || quanta > 25)
                continue;
            for (unsigned phase2 = 2; phase2 <= 8; ++phase2)
            {
                if (quanta <= phase2 + 1)
                    continue;
                const unsigned beforeSample = quanta - 1 - phase2;
                if (beforeSample < phase2)
                    continue;
                for (unsigned propagation = 1; propagation <= 8; ++propagation)
                {
                    if (beforeSample <= propagation || beforeSample - propagation > 8)
                        continue;
                    const unsigned phase1 = beforeSample - propagation;
                    const unsigned sample = (quanta - phase2) * 1000 / quanta;
                    const unsigned error = sample > 800 ? sample - 800 : 800 - sample;
                    if (error > bestError || (error == bestError && quanta <= bestQuanta))
                        continue;
                    bestError = error;
                    bestQuanta = quanta;
                    _cnf1 = static_cast<uint8_t>(prescaler - 1);
                    _cnf2 = static_cast<uint8_t>(0x80 | ((phase1 - 1) << 3) | (propagation - 1));
                    _cnf3 = static_cast<uint8_t>(phase2 - 1);
                }
            }
        }
        return bestQuanta != 0;
    }

    bool MCP2515_CANService::Initialize(uint32_t oscillatorFrequency, uint32_t bitRate, Mode mode)
    {
        if (_waiting || _transmitting || _pendingTransmitCount != 0 || _timerService == nullptr ||
            _busNumber > 7 || oscillatorFrequency == 0 || oscillatorFrequency > 25000000 ||
            bitRate == 0 || bitRate > 1000000 ||
            (mode != Mode::Normal && mode != Mode::Loopback && mode != Mode::ListenOnly))
            return false;
        const tick_t frequency = _timerService->GetTicksPerSecond();
        if (frequency == 0 || !ConfigureBitTiming(oscillatorFrequency, bitRate))
            return false;
        _resetDelay = static_cast<tick_t>((uint64_t(frequency) * 128 + oscillatorFrequency - 1) / oscillatorFrequency);
        _modeTimeout = std::max<tick_t>(frequency / 100, 1); // 10 ms, no busy wait.
        _mode = mode;
        _ready = false;
        _error = Error::None;
        _errorFlags = _overflowFlags = _pendingReceive = 0;
        _transmitComplete = false;
        _state = State::Reset;
        return true;
    }

    MCP2515_CANService::State MCP2515_CANService::NextWork()
    {
        if (_transmitComplete) return State::ClearTransmit;
        if (_overflowFlags != 0) return State::ClearOverflow;
        if (_pendingReceive & 1) return State::ReadReceive0;
        if (_pendingReceive & 2) return State::ReadReceive1;
        if (_activeTransmitState == 0 &&
            (_activeTransmitState = _transmitQueue.Pop(_activeTransmit)) != 0)
            return State::LoadTransmit;
        return State::Status;
    }

    size_t MCP2515_CANService::Transmit(uint8_t *data, size_t capacity)
    {
        if (_waiting || data == nullptr || capacity < TransactionBufferSize || _state == State::Stopped)
            return 0;
        if (_state == State::WaitReset)
        {
            if (tick_t(_timerService->GetTick() - _resetStarted) < _resetDelay)
                return 0;
            _modeStarted = _timerService->GetTick();
            _state = State::CheckConfiguration;
        }
        if ((_state == State::CheckConfiguration || _state == State::CheckMode) &&
            tick_t(_timerService->GetTick() - _modeStarted) >= _modeTimeout)
        {
            _error = Error::ConfigurationTimeout;
            _state = State::Stopped;
            return 0;
        }

        std::memset(data, 0, TransactionBufferSize);
        size_t size = 0;
        switch (_state)
        {
        case State::Reset: data[0] = 0xC0; size = 1; break;
        case State::CheckConfiguration:
        case State::CheckMode: data[0] = 0x03; data[1] = 0x0E; size = 3; break; // CANSTAT
        case State::WriteTiming:
            data[0] = 0x02; data[1] = 0x28;
            data[2] = _cnf3; data[3] = _cnf2; data[4] = _cnf1;
            data[5] = 0x07; // CANINTE: RX0, RX1, TX0. CANINTF starts clear.
            size = 6;
            break;
        case State::WriteMasks:
            data[0] = 0x02; data[1] = 0x20; size = 10; break; // RXM0/1: accept all IDs.
        case State::WriteReceive0:
        case State::WriteReceive1:
            data[0] = 0x02;
            data[1] = _state == State::WriteReceive0 ? 0x60 : 0x70;
            data[2] = _state == State::WriteReceive0 ? 0x04 : 0x00; // RXB0 rollover.
            size = 3;
            break;
        case State::SetMode:
            data[0] = 0x02; data[1] = 0x0F; data[2] = static_cast<uint8_t>(_mode);
            size = 3; // CANCTRL: requested mode, automatic retries, CLKOUT off.
            break;
        case State::Status:
            data[0] = 0x03; data[1] = 0x2C; size = 4; break; // CANINTF and EFLG.
        case State::ReadReceive0:
        case State::ReadReceive1:
            data[0] = 0x03;
            data[1] = _state == State::ReadReceive0 ? 0x60 : 0x70;
            size = 16; // CTRL, SIDH, SIDL, EID8, EID0, DLC, D0..D7.
            break;
        case State::ClearReceive0:
        case State::ClearReceive1:
        case State::ClearTransmit:
        case State::ClearOverflow:
            data[0] = 0x05; // BIT MODIFY, only the flags already serviced.
            data[1] = _state == State::ClearOverflow ? 0x2D : 0x2C;
            data[2] = _state == State::ClearReceive0 ? 0x01 :
                      _state == State::ClearReceive1 ? 0x02 :
                      _state == State::ClearTransmit ? 0x04 : _overflowFlags;
            size = 4;
            break;
        case State::LoadTransmit:
        {
            const auto& request = _activeTransmit;
            const uint8_t length = _activeTransmitState - 1;
            const uint32_t id = request.Identifier.CANIdentifier;
            data[0] = 0x40; // LOAD TX BUFFER 0, starting at SIDH.
            if (id > 0x7FF)
            {
                data[1] = static_cast<uint8_t>(id >> 21);
                data[2] = static_cast<uint8_t>(((id >> 13) & 0xE0) | 0x08 | ((id >> 16) & 0x03));
                data[3] = static_cast<uint8_t>(id >> 8);
                data[4] = static_cast<uint8_t>(id);
            }
            else
            {
                data[1] = static_cast<uint8_t>(id >> 3);
                data[2] = static_cast<uint8_t>(id << 5);
            }
            data[5] = length;
            std::memcpy(data + 6, request.Data.Data, length);
            size = 6 + length;
            break;
        }
        case State::RequestTransmit: data[0] = 0x81; size = 1; break; // RTS TX0.
        default: return 0;
        }
        _responseSize = size;
        _waiting = true;
        return size;
    }

    void MCP2515_CANService::DecodeReceive(const uint8_t *data)
    {
        // data points at RXBnCTRL (the first byte following the READ address).
        uint32_t id = (uint32_t(data[1]) << 3) | (data[2] >> 5);
        if (data[2] & 0x08)
            id = (id << 18) | (uint32_t(data[2] & 3) << 16) | (uint32_t(data[3]) << 8) | data[4];
        _receivedIdentifier = { id, _busNumber };
        _receivedLength = std::min<uint8_t>(data[5] & 0x0F, 8);
        _receivedRemote = (data[0] & 0x08) != 0;
        _receivedData = {};
        if (!_receivedRemote)
            std::memcpy(_receivedData.Data, data + 6, _receivedLength);
    }

    bool MCP2515_CANService::Receive(const uint8_t *data, size_t size)
    {
        if (!_waiting || data == nullptr || size != _responseSize)
            return false;
        _waiting = false;
        switch (_state)
        {
        case State::Reset:
            _resetStarted = _timerService->GetTick(); _state = State::WaitReset; break;
        case State::CheckConfiguration:
            if ((data[2] & 0xE0) == 0x80) _state = State::WriteTiming;
            break;
        case State::WriteTiming: _state = State::WriteMasks; break;
        case State::WriteMasks: _state = State::WriteReceive0; break;
        case State::WriteReceive0: _state = State::WriteReceive1; break;
        case State::WriteReceive1: _state = State::SetMode; break;
        case State::SetMode:
            _modeStarted = _timerService->GetTick(); _state = State::CheckMode; break;
        case State::CheckMode:
            if ((data[2] & 0xE0) == static_cast<uint8_t>(_mode))
            { _ready = true; _state = State::Status; }
            break;
        case State::Status:
            _pendingReceive = data[2] & 0x03;
            _transmitComplete = _transmitting && (data[2] & 0x04) != 0;
            _errorFlags = data[3];
            _overflowFlags = _errorFlags & 0xC0;
            if (_overflowFlags != 0) ++_receiveOverflowCount;
            _state = NextWork();
            break;
        case State::ClearOverflow:
            _overflowFlags = 0; _state = NextWork(); break;
        case State::ReadReceive0:
        case State::ReadReceive1:
            DecodeReceive(data + 2);
            _state = _state == State::ReadReceive0 ? State::ClearReceive0 : State::ClearReceive1;
            break;
        case State::ClearReceive0:
        case State::ClearReceive1:
        {
            _pendingReceive &= _state == State::ClearReceive0 ? ~1U : ~2U;
            _state = NextWork();
            // ICANService cannot represent RTR frames. Acknowledge but don't
            // expose a remote request as an ordinary data frame.
            if (!_receivedRemote)
                ICANService::Receive(_receivedIdentifier, _receivedData, _receivedLength);
            break;
        }
        case State::LoadTransmit: _state = State::RequestTransmit; break;
        case State::RequestTransmit:
            _transmitting = true; _state = NextWork(); break;
        case State::ClearTransmit:
        {
            auto completion = std::move(_activeTransmit.Completion);
            _activeTransmitState = 0;
            --_pendingTransmitCount;
            _transmitting = _transmitComplete = false;
            _state = NextWork();
            if (completion) completion();
            break;
        }
        default: return false;
        }
        return true;
    }

    bool MCP2515_CANService::TrySend(CANIdentifier_t identifier, CANData_t data, uint8_t dataLength,
                                    can_send_completion_callback_t completion)
    {
        if (!_ready || _mode == Mode::ListenOnly || identifier.CANBusNumber != _busNumber || dataLength > 8)
            return false;
        if (_pendingTransmitCount == TransmitQueueCapacity)
        { ++_transmitOverflowCount; return false; }
        TransmitRequest request;
        request.Identifier = identifier;
        request.Data = data;
        request.Completion = std::move(completion);
        if (!_transmitQueue.Push(request, dataLength + 1))
        { ++_transmitOverflowCount; return false; }
        ++_pendingTransmitCount;
        return true;
    }

    void MCP2515_CANService::Send(CANIdentifier_t identifier, CANData_t data, uint8_t dataLength,
                                 can_send_completion_callback_t completion)
    {
        TrySend(identifier, data, dataLength, std::move(completion));
    }
}
