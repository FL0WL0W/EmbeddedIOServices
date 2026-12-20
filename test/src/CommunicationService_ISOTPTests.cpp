#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "CommunicationService_ISOTP.h"
#include "MockCANService.h"
#include "MockTimerService.h"
#include <vector>
using namespace testing;
using namespace EmbeddedIOServices;

namespace UnitTests
{
    class CommunicationService_ISOTPTests : public ::testing::Test
    {
    protected:
        MockCANService _canService;
        NiceMock<MockTimerService> _timerService;
        CommunicationService_ISOTPTests()
        {
            ON_CALL(_timerService, GetTick()).WillByDefault([this] { return _timerService.Tick; });
            ON_CALL(_timerService, GetTicksPerSecond()).WillByDefault(Return(1000000));
        }
        const CANIdentifier_t _listenId = { 0x700, 0 };
        const CANIdentifier_t _transmitId = { 0x708, 0 };
    };

    TEST_F(CommunicationService_ISOTPTests, SendsSingleFrameForSevenBytesOrLess)
    {
        CommunicationService_ISOTP service(&_canService, &_timerService, _listenId, _transmitId);
        const uint8_t payload[3] = { 0x22, 0xF1, 0x90 };

        EXPECT_CALL(_canService, Send(_transmitId, _, 4, _))
            .WillOnce([](const CANIdentifier_t identifier, const CANData_t data,
                const uint8_t dataLength, can_send_completion_callback_t) {
                EXPECT_EQ(0x03, data.Data[0]);
                EXPECT_EQ(0x22, data.Data[1]);
                EXPECT_EQ(0xF1, data.Data[2]);
                EXPECT_EQ(0x90, data.Data[3]);
            });

        service.Send(payload, sizeof(payload));
    }

    TEST_F(CommunicationService_ISOTPTests, SendsFirstFrameAndConsecutiveFramesForLongPayload)
    {
        CommunicationService_ISOTP service(&_canService, &_timerService, _listenId, _transmitId);
        const uint8_t payload[10] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9 };

        InSequence sequence;
        EXPECT_CALL(_canService, Send(_transmitId, _, 8, _))
            .WillOnce([](const CANIdentifier_t identifier, const CANData_t data,
                const uint8_t dataLength, can_send_completion_callback_t completion) {
                EXPECT_EQ(0x10, data.Data[0]);
                EXPECT_EQ(0x0A, data.Data[1]);
                EXPECT_EQ(0, data.Data[2]);
                EXPECT_EQ(5, data.Data[7]);
				completion();
            });
        EXPECT_CALL(_canService, Send(_transmitId, _, 5, _))
            .WillOnce([](const CANIdentifier_t identifier, const CANData_t data,
                const uint8_t dataLength, can_send_completion_callback_t completion) {
                EXPECT_EQ(0x21, data.Data[0]);
                EXPECT_EQ(6, data.Data[1]);
                EXPECT_EQ(9, data.Data[4]);
				completion();
            });

        service.Send(payload, sizeof(payload));
        // Simulate flow control response so consecutive frames are sent
        const CANData_t flowControl = { 0x30, 0x00, 0x00, 0, 0, 0, 0, 0 };
        _canService.Receive(_listenId, flowControl, 3);
    }

    TEST_F(CommunicationService_ISOTPTests, SendsOneConsecutiveFramePerTransmitCompletion)
    {
        CommunicationService_ISOTP service(&_canService, &_timerService, _listenId, _transmitId);
        const uint8_t payload[20] = {
            0, 1, 2, 3, 4, 5, 6, 7, 8, 9,
            10, 11, 12, 13, 14, 15, 16, 17, 18, 19
        };
        can_send_completion_callback_t firstFrameComplete;
        can_send_completion_callback_t firstConsecutiveFrameComplete;
        can_send_completion_callback_t secondConsecutiveFrameComplete;

        InSequence sequence;
        EXPECT_CALL(_canService, Send(_transmitId, _, 8, _))
            .WillOnce([&firstFrameComplete](const CANIdentifier_t,
                const CANData_t data, const uint8_t,
                can_send_completion_callback_t completion) {
                EXPECT_EQ(0x10, data.Data[0]);
                firstFrameComplete = completion;
            });
        EXPECT_CALL(_canService, Send(_transmitId, _, 8, _))
            .WillOnce([&firstConsecutiveFrameComplete](const CANIdentifier_t,
                const CANData_t data, const uint8_t,
                can_send_completion_callback_t completion) {
                EXPECT_EQ(0x21, data.Data[0]);
                firstConsecutiveFrameComplete = completion;
            });
        EXPECT_CALL(_canService, Send(_transmitId, _, 8, _))
            .WillOnce([&secondConsecutiveFrameComplete](const CANIdentifier_t,
                const CANData_t data, const uint8_t,
                can_send_completion_callback_t completion) {
                EXPECT_EQ(0x22, data.Data[0]);
                secondConsecutiveFrameComplete = completion;
            });

        service.Send(payload, sizeof(payload));
        EXPECT_FALSE(service.Ready());
        ASSERT_TRUE(firstFrameComplete);
        firstFrameComplete();

        const CANData_t flowControl = { 0x30, 0x00, 0x00, 0, 0, 0, 0, 0 };
        _canService.Receive(_listenId, flowControl, 3);
        ASSERT_TRUE(firstConsecutiveFrameComplete);
        EXPECT_FALSE(secondConsecutiveFrameComplete);

        firstConsecutiveFrameComplete();
        ASSERT_TRUE(secondConsecutiveFrameComplete);
        EXPECT_FALSE(service.Ready());

        secondConsecutiveFrameComplete();
        EXPECT_TRUE(service.Ready());
    }

    TEST_F(CommunicationService_ISOTPTests, ReadyPreservesMultiFrameSendWithoutTimer)
    {
        CommunicationService_ISOTP service(&_canService, nullptr, _listenId, _transmitId);
        const uint8_t payload[20] = {};
        std::vector<can_send_completion_callback_t> completions;
        completions.reserve(3);
        EXPECT_CALL(_canService, Send(_transmitId, _, 8, _))
            .Times(3)
            .WillRepeatedly([&](const CANIdentifier_t, const CANData_t,
                const uint8_t, can_send_completion_callback_t completion) {
                completions.push_back(completion);
            });

        service.Send(payload, sizeof(payload));
        ASSERT_EQ(1U, completions.size());
        EXPECT_FALSE(service.Ready());
        completions[0]();
        EXPECT_FALSE(service.Ready());

        const CANData_t flowControl = { 0x30, 0, 0, 0, 0, 0, 0, 0 };
        _canService.Receive(_listenId, flowControl, 3);
        ASSERT_EQ(2U, completions.size());
        EXPECT_FALSE(service.Ready());
        completions[1]();
        ASSERT_EQ(3U, completions.size());
        EXPECT_FALSE(service.Ready());
        completions[2]();
        EXPECT_TRUE(service.Ready());
    }

    TEST_F(CommunicationService_ISOTPTests, ReceivesSingleFramePayload)
    {
        CommunicationService_ISOTP service(&_canService, &_timerService, _listenId, _transmitId);
        std::vector<uint8_t> received;
        service.RegisterReceiveCallBack([&received](ICommunicationService *sendService, const void *data, size_t length) {
            const uint8_t * const bytes = reinterpret_cast<const uint8_t *>(data);
            received.assign(bytes, bytes + length);
            return length;
        });

        const CANData_t frame = { 0x03, 0x22, 0xF1, 0x90, 0, 0, 0, 0 };
        _canService.Receive(_listenId, frame, 4);

        ASSERT_EQ(3u, received.size());
        EXPECT_EQ(0x22, received[0]);
        EXPECT_EQ(0xF1, received[1]);
        EXPECT_EQ(0x90, received[2]);
    }

    TEST_F(CommunicationService_ISOTPTests, ReassemblesMultiFramePayloadAndSendsFlowControl)
    {
        CommunicationService_ISOTP service(&_canService, &_timerService, _listenId, _transmitId);
        std::vector<uint8_t> received;
        service.RegisterReceiveCallBack([&received](ICommunicationService *sendService, const void *data, size_t length) {
            const uint8_t * const bytes = reinterpret_cast<const uint8_t *>(data);
            received.assign(bytes, bytes + length);
            return length;
        });

        EXPECT_CALL(_canService, Send(_transmitId, _, 3, _))
            .WillOnce([](const CANIdentifier_t identifier, const CANData_t data,
                const uint8_t dataLength, can_send_completion_callback_t) {
                EXPECT_EQ(0x30, data.Data[0]);
                EXPECT_EQ(0x00, data.Data[1]);
                EXPECT_EQ(0x00, data.Data[2]);
            });

        const CANData_t firstFrame = { 0x10, 0x0A, 0, 1, 2, 3, 4, 5 };
        const CANData_t consecutiveFrame = { 0x21, 6, 7, 8, 9, 0, 0, 0 };
        _canService.Receive(_listenId, firstFrame, 8);
        _canService.Receive(_listenId, consecutiveFrame, 5);

        ASSERT_EQ(10u, received.size());
        for(size_t i = 0; i < received.size(); ++i)
        {
            EXPECT_EQ(i, received[i]);
        }
    }

    TEST_F(CommunicationService_ISOTPTests, ReceiveFlowControlLimitsConsecutiveFrameBursts)
    {
        CommunicationService_ISOTP service(&_canService, &_timerService, _listenId, _transmitId);
        service.SetReceiveFlowControl(2, 1);
        std::vector<uint8_t> received;
        service.RegisterReceiveCallBack([&received](ICommunicationService *, const void *data, size_t length) {
            const auto bytes = static_cast<const uint8_t *>(data);
            received.assign(bytes, bytes + length);
            return length;
        });
        unsigned flowControls = 0;
        EXPECT_CALL(_canService, Send(_transmitId, _, 3, _))
            .Times(2)
            .WillRepeatedly([&](CANIdentifier_t, CANData_t data, uint8_t, can_send_completion_callback_t) {
                EXPECT_EQ(0x30, data.Data[0]);
                EXPECT_EQ(2, data.Data[1]);
                EXPECT_EQ(1, data.Data[2]);
                ++flowControls;
            });
        _canService.Receive(_listenId, {0x10, 0x1B, 0, 1, 2, 3, 4, 5}, 8);
        EXPECT_EQ(1u, flowControls);
        _canService.Receive(_listenId, {0x21, 6, 7, 8, 9, 10, 11, 12}, 8);
        EXPECT_EQ(1u, flowControls);
        _canService.Receive(_listenId, {0x22, 13, 14, 15, 16, 17, 18, 19}, 8);
        EXPECT_EQ(2u, flowControls);
        _canService.Receive(_listenId, {0x23, 20, 21, 22, 23, 24, 25, 26}, 8);
        ASSERT_EQ(27u, received.size());
        for (size_t i = 0; i < received.size(); ++i) EXPECT_EQ(i, received[i]);
    }

    TEST_F(CommunicationService_ISOTPTests, IgnoresExactDuplicateConsecutiveFramesOnlyWhenEnabled)
    {
        CommunicationService_ISOTP service(&_canService, &_timerService, _listenId, _transmitId);
        service.SetReceiveFlowControl(2);
        service.SetReceiveDuplicateTolerance(true);
        std::vector<uint8_t> received;
        service.RegisterReceiveCallBack([&received](ICommunicationService *, const void *data, size_t length) {
            const auto bytes = static_cast<const uint8_t *>(data);
            received.assign(bytes, bytes + length);
            return length;
        });

        EXPECT_CALL(_canService, Send(_transmitId, _, 3, _)).Times(2);
        const CANData_t first{0x10, 0x1B, 0, 1, 2, 3, 4, 5};
        const CANData_t cf1{0x21, 6, 7, 8, 9, 10, 11, 12};
        const CANData_t cf2{0x22, 13, 14, 15, 16, 17, 18, 19};
        const CANData_t cf3{0x23, 20, 21, 22, 23, 24, 25, 26};
        _canService.Receive(_listenId, first, 8);
        _canService.Receive(_listenId, cf1, 8);
        _canService.Receive(_listenId, cf1, 8);
        _canService.Receive(_listenId, cf2, 8);
        for (int i = 0; i < 8; ++i) _canService.Receive(_listenId, cf2, 8);
        _canService.Receive(_listenId, cf3, 8);
        ASSERT_EQ(27u, received.size());
        for (size_t i = 0; i < received.size(); ++i) EXPECT_EQ(i, received[i]);
    }

    TEST_F(CommunicationService_ISOTPTests, RejectsAlteredDuplicateConsecutiveFrame)
    {
        CommunicationService_ISOTP service(&_canService, &_timerService, _listenId, _transmitId);
        service.SetReceiveDuplicateTolerance(true);
        bool received = false;
        service.RegisterReceiveCallBack([&](ICommunicationService *, const void *, size_t length) {
            received = true;
            return length;
        });
        EXPECT_CALL(_canService, Send(_transmitId, _, 3, _)).Times(1);
        _canService.Receive(_listenId, {0x10, 0x14, 0, 1, 2, 3, 4, 5}, 8);
        _canService.Receive(_listenId, {0x21, 6, 7, 8, 9, 10, 11, 12}, 8);
        _canService.Receive(_listenId, {0x21, 6, 7, 8, 9, 10, 11, 99}, 8);
        _canService.Receive(_listenId, {0x22, 13, 14, 15, 16, 17, 18, 19}, 8);
        EXPECT_FALSE(received);
    }

    TEST_F(CommunicationService_ISOTPTests, AbortsMultiFrameSendOnFlowControlOverflow)
    {
        CommunicationService_ISOTP service(&_canService, &_timerService, _listenId, _transmitId);
        const uint8_t payload[10] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9 };

        // Only first frame should be sent; consecutive frames must NOT be sent
        EXPECT_CALL(_canService, Send(_transmitId, _, 8, _)).Times(1);

        service.Send(payload, sizeof(payload));
        // Simulate overflow flow control (FS=2)
        const CANData_t flowControlOverflow = { 0x32, 0x00, 0x00, 0, 0, 0, 0, 0 };
        _canService.Receive(_listenId, flowControlOverflow, 3);
    }
}
