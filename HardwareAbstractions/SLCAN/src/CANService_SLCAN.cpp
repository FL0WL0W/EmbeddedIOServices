#include "CANService_SLCAN.h"

namespace EmbeddedIOServices
{
    namespace
    {
        constexpr uint32_t BitRates[] = {10000, 20000, 50000, 100000, 125000, 250000, 500000, 800000, 1000000};
        int HexDigit(char value)
        {
            if (value >= '0' && value <= '9') return value - '0';
            if (value >= 'A' && value <= 'F') return value - 'A' + 10;
            if (value >= 'a' && value <= 'f') return value - 'a' + 10;
            return -1;
        }
    }

    CANService_SLCAN::CANService_SLCAN(ICommunicationService *transport)
        : _communicationService(transport)
    {
        _receiveCallbackID = _communicationService->RegisterReceiveCallBack(
            [this](ICommunicationService*, const void *data, size_t length) -> size_t {
                if (length == 0) return 0;
                const auto line = static_cast<const char*>(data);
                if (line[0] == '\n') return 1;
                size_t recordLength = 0;
                while (recordLength < length && line[recordLength] != '\r')
                {
                    if (line[recordLength] == 7) return recordLength + 1; // Ignore adapter rejections.
                    ++recordLength;
                }
                if (recordLength == length) return 0; // Retain incomplete records in the communication service.
                const size_t consumed = recordLength + 1;
                if (recordLength == 0 || (line[0] != 't' && line[0] != 'T')) return consumed;

                const bool extended = line[0] == 'T';
                const size_t digits = extended ? 8 : 3;
                if (recordLength < digits + 2) return consumed;
                uint32_t identifier = 0;
                for (size_t i = 1; i <= digits; ++i)
                {
                    const int digit = HexDigit(line[i]);
                    if (digit < 0) return consumed;
                    identifier = identifier * 16U + static_cast<uint32_t>(digit);
                }
                const int count = HexDigit(line[digits + 1]);
                if (count < 0 || count > 8) return consumed;
                const size_t byteCount = static_cast<size_t>(count);
                const size_t end = digits + 2 + byteCount * 2;
                if ((recordLength != end && recordLength != end + 4) ||
                    identifier > (extended ? 0x1FFFFFFFU : 0x7FFU)) return consumed;
                // Validate data and the optional four-digit timestamp before dispatch.
                for (size_t i = digits + 2; i < recordLength; ++i)
                    if (HexDigit(line[i]) < 0) return consumed;
                CANData_t frame = {};
                for (size_t i = 0; i < byteCount; ++i)
                    frame.Data[i] = static_cast<uint8_t>(HexDigit(line[digits + 2 + i * 2]) * 16 + HexDigit(line[digits + 3 + i * 2]));
                ICANService::Receive({identifier & 0x1FFFFFFFU, 0}, frame, static_cast<uint8_t>(count));
                return consumed;
            });
    }

    CANService_SLCAN::~CANService_SLCAN()
    {
        _communicationService->UnRegisterReceiveCallBack(_receiveCallbackID);
    }

    bool CANService_SLCAN::Initialize(uint32_t bitRate)
    {
        size_t code = 0;
        while (code < sizeof(BitRates) / sizeof(BitRates[0]) && BitRates[code] != bitRate) ++code;
        if (code == sizeof(BitRates) / sizeof(BitRates[0])) return false;
        const char commands[] = {'C', '\r', 'S', static_cast<char>('0' + code), '\r', 'O', '\r'};
        _communicationService->Send(commands, sizeof(commands));
        return true;
    }

    void CANService_SLCAN::Send(CANIdentifier_t identifier, CANData_t data, uint8_t dataLength,
                               can_send_completion_callback_t completion)
    {
        if (identifier.CANBusNumber != 0 || dataLength > 8) return;
        constexpr char Hex[] = "0123456789ABCDEF";
        char command[27];
        size_t length = 0;
        const bool extended = identifier.CANIdentifier > 0x7FF;
        command[length++] = extended ? 'T' : 't';
        for (uint8_t digit = extended ? 8 : 3; digit != 0; --digit)
            command[length++] = Hex[(identifier.CANIdentifier >> ((digit - 1U) * 4U)) & 15U];
        command[length++] = Hex[dataLength];
        for (uint8_t i = 0; i < dataLength; ++i)
        {
            command[length++] = Hex[data.Data[i] >> 4];
            command[length++] = Hex[data.Data[i] & 15U];
        }
        command[length++] = '\r';
        _communicationService->Send(command, length);
        if (completion) completion();
    }

}
