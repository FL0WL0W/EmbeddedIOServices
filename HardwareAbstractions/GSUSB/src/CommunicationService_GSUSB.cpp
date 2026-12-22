#include "CommunicationService_GSUSB.h"
#include <algorithm>
#include <cmath>

namespace EmbeddedIOServices {
namespace {
uint32_t ReadWord(const std::vector<uint8_t> &data, size_t offset) {
    return uint32_t(data[offset]) | (uint32_t(data[offset + 1]) << 8) |
        (uint32_t(data[offset + 2]) << 16) | (uint32_t(data[offset + 3]) << 24);
}
std::vector<uint8_t> Words(std::initializer_list<uint32_t> values) {
    std::vector<uint8_t> bytes;
    bytes.reserve(values.size() * 4);
    for (uint32_t value : values)
        for (unsigned shift = 0; shift < 32; shift += 8)
            bytes.push_back(uint8_t(value >> shift));
    return bytes;
}
}

bool CommunicationService_GSUSB::Ready() {
    return _opened && !_closing && _error.empty() && _usb->Ready();
}

void CommunicationService_GSUSB::Fail(std::string error) {
    if (!_error.empty()) return;
    _error = std::move(error);
    if (_errorHandler) _errorHandler(_error);
}

USBControlRequest CommunicationService_GSUSB::Setup(uint8_t request) const {
    return {USBControlRequest::Type::Vendor, USBControlRequest::Recipient::Interface,
            request, 0, _interface.Number};
}

void CommunicationService_GSUSB::ControlOut(uint8_t request, std::vector<uint8_t> data, Completion completion) {
    const size_t length = data.size();
    _usb->ControlOut(Setup(request), std::move(data),
        [request, length, completion = std::move(completion)](USBTransferResult result) {
            if (result.Ok() && result.Transferred != length)
                result.Error = "Incomplete gs_usb control transfer " + std::to_string(request);
            completion(std::move(result.Error));
        });
}

void CommunicationService_GSUSB::Connect(Completion completion) {
    if (Ready()) { completion({}); return; }
    if (_opened || _closing) { completion("Close the gs_usb device before reconnecting."); return; }
    _error.clear();
    _counters = {};
    _usb->Open(Filter, [this, completion = std::move(completion)](USBTransferResult result) {
        if (!result.Ok()) { completion(std::move(result.Error)); return; }
        _interface = result.Interface;
        _opened = true;
        if (!_interface.InputEndpoint || !_interface.OutputEndpoint || _interface.InputPacketSize < FrameSize) {
            Close([completion](std::string) { completion("No compatible gs_usb bulk interface found."); });
            return;
        }
        ControlOut(0, Words({0xBEEF}), [this, completion](std::string error) {
            if (!error.empty()) {
                Close([completion, error](std::string) { completion(error); });
                return;
            }
            for (size_t i = 0; i < ReadsInFlight; ++i) SubmitRead();
            completion({});
        });
    });
}

std::string CommunicationService_GSUSB::BitTiming(const std::vector<uint8_t> &data, uint32_t bitRate,
    bool recovery, std::vector<uint8_t> &timing) {
    if (data.size() != 40) return "Could not read CAN bit timing limits.";
    const auto clock = ReadWord(data, 4), tseg1Min = ReadWord(data, 8), tseg1Max = ReadWord(data, 12),
        tseg2Min = ReadWord(data, 16), tseg2Max = ReadWord(data, 20), sjwMax = ReadWord(data, 24),
        brpMin = ReadWord(data, 28), brpMax = ReadWord(data, 32), brpInc = ReadWord(data, 36);
    if (!bitRate || !clock || !brpInc || !brpMin || brpMax < brpMin || brpMax > 65536 ||
            tseg1Max > 1024 || tseg2Max > 1024 || tseg1Min < 1 || tseg2Min < 1 || !sjwMax)
        return "Invalid gs_usb CAN bit timing or adapter limits.";
    const double target = recovery ? 0.8 : bitRate > 800000 ? 0.75 : bitRate > 500000 ? 0.8 : 0.875;
    uint32_t bestBrp = 0, bestTseg1 = 0, bestTseg2 = 0, bestQuanta = 0;
    double bestError = 2;
    for (uint64_t brp = brpMin; brp <= brpMax; brp += brpInc) {
        const uint64_t divisor = uint64_t(bitRate) * brp;
        if (clock % divisor) continue;
        const uint32_t quanta = clock / divisor;
        for (uint32_t tseg2 = tseg2Min; tseg2 <= tseg2Max; ++tseg2) {
            if (quanta <= tseg2 + 1) continue;
            const uint32_t tseg1 = quanta - 1 - tseg2;
            if (tseg1 < std::max(2u, tseg1Min) || tseg1 > tseg1Max) continue;
            const double error = std::abs(double(1 + tseg1) / quanta - target);
            if (error < bestError || (error == bestError && quanta > bestQuanta)) {
                bestError = error; bestBrp = brp; bestTseg1 = tseg1;
                bestTseg2 = tseg2; bestQuanta = quanta;
            }
        }
    }
    if (!bestBrp) return "Adapter cannot configure " + std::to_string(bitRate) + " bit/s CAN.";
    const uint32_t prop = bestTseg1 / 2, phase1 = bestTseg1 - prop;
    const uint32_t sjw = std::max(1u, std::min({sjwMax, phase1, uint32_t(bestTseg2 * (recovery ? 0.75 : 0.5))}));
    timing = Words({prop, phase1, bestTseg2, sjw, bestBrp});
    return {};
}

void CommunicationService_GSUSB::Configure(uint32_t bitRate, bool oneShot, bool recovery, Completion completion) {
    if (!Ready()) { completion("CANable is disconnected."); return; }
    StopCAN([this, bitRate, oneShot, recovery, completion](std::string error) {
        if (!error.empty()) { completion(std::move(error)); return; }
        _usb->ControlIn(Setup(4), 40, [this, bitRate, oneShot, recovery, completion](USBTransferResult result) {
            if (!result.Ok()) { completion(std::move(result.Error)); return; }
            std::vector<uint8_t> timing;
            auto timingError = BitTiming(result.Data, bitRate, recovery, timing);
            if (!timingError.empty()) { completion(std::move(timingError)); return; }
            const uint32_t flags = oneShot && (ReadWord(result.Data, 0) & 8) ? 8 : 0;
            ControlOut(1, std::move(timing), [this, flags, completion](std::string error) {
                if (!error.empty()) { completion(std::move(error)); return; }
                ControlOut(2, Words({1, flags}), [this, completion](std::string error) {
                    _started = error.empty();
                    completion(std::move(error));
                });
            });
        });
    });
}

void CommunicationService_GSUSB::SubmitRead() {
    if (_closing || !_error.empty()) return;
    const size_t sequence = _nextRead++;
    _usb->BulkIn(_interface.InputEndpoint, _interface.InputPacketSize,
        [this, sequence](USBTransferResult result) {
            if (_closing || !_error.empty()) return;
            _reads.emplace(sequence, std::move(result));
            for (;;) {
                auto it = _reads.find(_expectedRead);
                if (it == _reads.end()) return;
                auto frame = std::move(it->second);
                _reads.erase(it);
                ++_expectedRead;
                if (!frame.Ok()) { Fail(std::move(frame.Error)); return; }
                SubmitRead();
                if (!_started || frame.Data.empty()) continue;
                if (frame.Data.size() < FrameSize) { Fail("Incomplete gs_usb frame."); return; }
                if (frame.Data[10] & 1) { Fail("CANable receive queue overflow."); return; }
                if (ReadWord(frame.Data, 0) == 0xFFFFFFFFU) {
                    ++_counters.Received;
                    if ((frame.Data[12] >> 4) == 3) ++_counters.FlowControls;
                } else ++_counters.Echoes;
                Receive(frame.Data.data(), FrameSize);
                if (_closing || !_error.empty()) return;
            }
        });
}

void CommunicationService_GSUSB::Send(const void *data, size_t length) {
    if (!data || length != FrameSize) { Fail("Invalid gs_usb frame length."); return; }
    const auto *bytes = static_cast<const uint8_t *>(data);
    SendAsync({bytes, bytes + length}, [this](std::string error) {
        if (!error.empty()) Fail(std::move(error));
    });
}

void CommunicationService_GSUSB::SendAsync(std::vector<uint8_t> data, Completion completion) {
    if (!Ready() || !_started) { completion("CANable CAN channel is unavailable."); return; }
    if (data.size() != FrameSize) { completion("Invalid gs_usb frame length."); return; }
    ++_counters.Sent;
    _writes.push_back({std::move(data), std::move(completion)});
    PumpWrites();
}

void CommunicationService_GSUSB::PumpWrites() {
    while (_activeWrites < WritesInFlight && !_writes.empty()) {
        auto write = std::move(_writes.front());
        _writes.pop_front();
        if (!_error.empty()) { write.Done(_error); continue; }
        ++_activeWrites;
        _usb->BulkOut(_interface.OutputEndpoint, std::move(write.Data),
            [this, done = std::move(write.Done)](USBTransferResult result) {
                if (result.Ok() && result.Transferred != FrameSize)
                    result.Error = "Incomplete gs_usb transmit frame.";
                if (!result.Ok()) Fail(result.Error);
                else ++_counters.WritesCompleted;
                --_activeWrites;
                done(std::move(result.Error));
                PumpWrites();
            });
    }
    if (!_activeWrites && _writes.empty() && _drained) {
        auto done = std::move(_drained);
        _drained = {};
        done({});
    }
}

void CommunicationService_GSUSB::DrainWrites(Completion completion) {
    if (_drained) { completion("A gs_usb drain operation is already pending."); return; }
    _drained = std::move(completion);
    PumpWrites();
}

void CommunicationService_GSUSB::Flush(Completion completion) {
    DrainWrites([this, completion](std::string error) {
        completion(error.empty() ? _error : error);
    });
}

void CommunicationService_GSUSB::StopCAN(Completion completion) {
    _started = false;
    DrainWrites([this, completion](std::string error) {
        if (!error.empty()) { completion(std::move(error)); return; }
        if (_opened && _usb->Ready()) ControlOut(2, Words({0, 0}), completion);
        else completion({});
    });
}

void CommunicationService_GSUSB::Close(Completion completion) {
    _closing = true;
    StopCAN([this, completion](std::string error) {
        _usb->Close([this, completion, error](USBTransferResult result) {
            _opened = _closing = _started = false;
            _reads.clear();
            _nextRead = _expectedRead = 0;
            completion(error.empty() ? std::move(result.Error) : error);
        });
    });
}

}
