#include "ICommunicationService.h"
#include "ITimerService.h"
#include "ICANService.h"
#include <vector>

#ifndef COMMUNICATIONSERVICE_ISOTP_H
#define COMMUNICATIONSERVICE_ISOTP_H
namespace EmbeddedIOServices
{
        class ICANService;

	class CommunicationService_ISOTP : public EmbeddedIOServices::ICommunicationService
	{
	protected:
        struct ReceiveState
        {
            std::vector<uint8_t> Buffer;
            size_t ExpectedLength = 0;
            can_receive_callback_id_t CallbackID;
            uint8_t NextSequenceNumber = 1;
            uint8_t FramesRemainingInBlock = 0;
            CANData_t LastConsecutiveFrame{};
            uint8_t LastConsecutiveFrameLength = 0;
            bool Active = false;
        };

        struct SendState
        {
            std::vector<uint8_t> Buffer;
            size_t Offset = 0;
            tick_t LastProgressTick = 0;
            uint8_t NextSequenceNumber = 1;
            uint8_t BlockSize = 0;
            uint8_t FramesRemainingInBlock = 0;
            bool WaitingForFlowControl = false;
            uint8_t FramesPending = 0;
            uint8_t Window = 1;
            uint32_t Generation = 0;
            bool Active = false;
        };

        ICANService * const _canService;
        ITimerService * const _timerService;
        const tick_t _timeoutTicks;
        ReceiveState _receiveState;
        uint8_t _receiveBlockSize = 0;
        uint8_t _receiveSeparationTime = 0;
        bool _receiveDuplicateTolerance = false;
        uint8_t _transmitWindow = 1;
        bool _pumpingTransmit = false;
        SendState _sendState;

        void SendReceiveFlowControl();
        void ReceiveFrame(can_send_callback_t sendCallback, const CANData_t data, uint8_t dataLength);
		void SendNextConsecutiveFrame();
		void HandleTransmitComplete(uint32_t generation);
	public:
        const CANIdentifier_t ListenId;
        const CANIdentifier_t TransmitId;
        CommunicationService_ISOTP(ICANService * const canService, ITimerService * const timerService, const CANIdentifier_t listenId, const CANIdentifier_t transmitId);
        ~CommunicationService_ISOTP() override;
        void Send(const void *data, size_t length);
        bool Ready() override;
        // Limit the peer's consecutive-frame burst; zero retains unlimited flow.
        void SetReceiveFlowControl(uint8_t blockSize, uint8_t separationTime = 0)
        {
            _receiveBlockSize = blockSize;
            _receiveSeparationTime = separationTime;
        }
        // Allow multiple outstanding CAN completions when the peer permits
        // consecutive frames without a separation time.
        void SetTransmitWindow(uint8_t frames) { _transmitWindow = frames ? frames : 1; }
        // Some CAN adapters deliver a physical retransmission more than once.
        // Accept only an exact repeat of the immediately preceding CF.
        void SetReceiveDuplicateTolerance(bool enabled) { _receiveDuplicateTolerance = enabled; }
	};
}
#endif
