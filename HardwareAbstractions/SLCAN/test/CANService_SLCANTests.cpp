#include "CANService_SLCAN.h"
#include "gtest/gtest.h"
#include <functional>
#include <string>
#include <vector>

using namespace EmbeddedIOServices;

namespace
{
    class Clock : public ITimerService
    {
        void ScheduleCallBack(tick_t) override {}
    public:
        tick_t Tick = 0;
        tick_t GetTick() override { return Tick; }
        tick_t GetTicksPerSecond() override { return 1000000; }
    };

    class Transport : public ICommunicationService
    {
    public:
        bool Writable = true;
        bool Acknowledge = true;
        bool HoldWrites = false;
        std::vector<std::string> Writes;
        std::string Pending;
        bool Receiving = false;
        std::function<void(const std::string&)> OnWrite;
        bool Ready() override { return Writable; }
        size_t CallbackCount() const { return _receiveCallBackMap.size(); }
        void Feed(const std::string& text)
        {
            Pending += text;
            if (Receiving) return;
            Receiving = true;
            while (!Pending.empty())
            {
                // Keep borrowed input stable when a receive callback sends a
                // reply and synchronously receives more bytes in this model.
                const std::string bytes = Pending;
                const size_t consumed = Receive(bytes.data(), bytes.size());
                ASSERT_LE(consumed, bytes.size());
                if (consumed == 0) break;
                Pending.erase(0, consumed);
            }
            Receiving = false;
        }
        void Send(const void *data, size_t length) override
        {
            const std::string text(static_cast<const char*>(data), length);
            Writes.push_back(text);
            if (HoldWrites) Writable = false;
            if (Acknowledge) Feed("\r"); // Can arrive before Send returns / Ready becomes true.
            if (OnWrite) OnWrite(text);
            EXPECT_EQ(std::string(static_cast<const char*>(data), length), text);
        }
    };

    class SLCANTest : public ::testing::Test
    {
    protected:
        Clock Timer;
        Transport Bytes;
        CANService_SLCAN Service{&Bytes};
        void Initialize(uint32_t bitRate = 500000)
        {
            ASSERT_TRUE(Service.Initialize(bitRate));
            ASSERT_TRUE(Service.Ready());
            Bytes.Writes.clear();
        }
        void Advance(tick_t ticks = 1000) { Timer.Tick += ticks; Service.Ready(); }
    };

    TEST_F(SLCANTest, InitializationResetsTheChannelEveryTime)
    {
        Bytes.Acknowledge = false;
        ASSERT_TRUE(Service.Initialize());
        EXPECT_EQ(Bytes.Writes, (std::vector<std::string>{"C\rS6\rO\r"}));
        ASSERT_TRUE(Service.Initialize(1000000));
        EXPECT_EQ(Bytes.Writes.back(), "C\rS8\rO\r");
        EXPECT_TRUE(Service.Ready());
    }

    TEST_F(SLCANTest, ReadyDirectlyReflectsTheTransportEvenBeforeInitialization)
    {
        EXPECT_TRUE(Service.Ready());
        Bytes.Writable = false;
        EXPECT_FALSE(Service.Ready());
        Bytes.Writable = true;
        EXPECT_TRUE(Service.Ready());
        EXPECT_TRUE(Bytes.Writes.empty());
    }

    TEST_F(SLCANTest, SupportsAllBitratesAndRejectsUnsupportedBitrates)
    {
        EXPECT_FALSE(Service.Initialize(333333));
        EXPECT_TRUE(Bytes.Writes.empty());
        const uint32_t bitRates[] = {10000, 20000, 50000, 100000, 125000, 250000, 500000, 800000, 1000000};
        for (size_t i = 0; i < 9; ++i)
        {
            ASSERT_TRUE(Service.Initialize(bitRates[i]));
            EXPECT_EQ(Bytes.Writes.back(), std::string("C\rS") + char('0' + i) + "\rO\r");
        }
    }

    TEST_F(SLCANTest, InitializationWaitsOnlyForByteTransportReadiness)
    {
        Bytes.HoldWrites = true;
        ASSERT_TRUE(Service.Initialize());
        EXPECT_FALSE(Service.Ready());
        Bytes.Writable = true;
        EXPECT_TRUE(Service.Ready());
        EXPECT_EQ(Bytes.Writes, (std::vector<std::string>{"C\rS6\rO\r"}));
    }

    TEST_F(SLCANTest, EncodesStandardExtendedAndZeroLengthFrames)
    {
        Initialize();
        CANData_t frame{{0x00, 0x12, 0xAB, 0xCD, 0xEF, 0x34, 0x56, 0x78}};
        Service.Send({0x123, 0}, frame, 0);
        Service.Send({0x1FFFFFFF, 0}, frame, 8);
        EXPECT_EQ(Bytes.Writes, (std::vector<std::string>{"t1230\r", "T1FFFFFFF80012ABCDEF345678\r"}));
        int completed = 0;
        Service.Send({0x123, 1}, frame, 8, [&] { ++completed; });
        Service.Send({0x123, 0}, frame, 9, [&] { ++completed; });
        EXPECT_EQ(Bytes.Writes.size(), 2U);
        EXPECT_EQ(completed, 0);
    }

    TEST_F(SLCANTest, CompletionRunsImmediatelyAfterTransportSendReturns)
    {
        Initialize();
        Bytes.Acknowledge = false;
        Bytes.HoldWrites = true;
        std::vector<std::string> order;
        Bytes.OnWrite = [&](const std::string&) { order.push_back("write"); };
        int completed = 0;
        Service.Send({0x123, 0}, {}, 0, [&] {
            EXPECT_FALSE(Bytes.Ready()); // The async byte write is still pending.
            order.push_back("completion");
            ++completed;
        });
        EXPECT_EQ(order, (std::vector<std::string>{"write", "completion"}));
        EXPECT_EQ(completed, 1);
        EXPECT_FALSE(Service.Ready());
        Bytes.Writable = true;
        EXPECT_TRUE(Service.Ready());
        EXPECT_EQ(completed, 1);
    }

    TEST_F(SLCANTest, ForwardsFramesWithoutWaitingForTransportReadiness)
    {
        Initialize();
        Bytes.HoldWrites = true;
        int completed = 0;
        Service.Send({0x123, 0}, {}, 0, [&] { ++completed; });
        EXPECT_FALSE(Service.Ready());
        Service.Send({0x456, 0}, {}, 0, [&] { ++completed; });
        EXPECT_EQ(Bytes.Writes, (std::vector<std::string>{"t1230\r", "t4560\r"}));
        EXPECT_EQ(completed, 2);
    }

    TEST_F(SLCANTest, AdapterDropsAreNotRetriedOrReportedAsHostTransportFailures)
    {
        Initialize();
        size_t accepted = 0, dropped = 0, completed = 0;
        Bytes.OnWrite = [&](const std::string&) {
            if (accepted < 63) ++accepted;
            else ++dropped;
        };
        for (size_t i = 0; i < 100; ++i)
            Service.Send({0x123, 0}, {}, 0, [&] { ++completed; });
        EXPECT_TRUE(Service.Ready());
        EXPECT_EQ(accepted, 63U);
        EXPECT_EQ(dropped, 37U);
        EXPECT_EQ(completed, 100U);
        EXPECT_EQ(Bytes.Writes.size(), 100U); // No retries, E queries, or pacing commands.
        EXPECT_EQ(Timer.Tick, 0U);
    }

    TEST_F(SLCANTest, IgnoresAdapterAcksAndRejections)
    {
        Initialize();
        int received = 0;
        Service.RegisterReceiveCallBack({0x123, 0}, [&](can_send_callback_t, CANData_t, uint8_t) { ++received; });
        Bytes.Feed("\az\rZ\r\rt1230\r");
        EXPECT_TRUE(Service.Ready());
        EXPECT_EQ(received, 1);
        EXPECT_TRUE(Bytes.Writes.empty());
    }

    TEST_F(SLCANTest, DestructorDetachesFromTheExternallyOwnedTransport)
    {
        const size_t before = Bytes.CallbackCount();
        {
            CANService_SLCAN temporary(&Bytes);
            EXPECT_EQ(Bytes.CallbackCount(), before + 1);
        }
        EXPECT_EQ(Bytes.CallbackCount(), before);
    }

    TEST_F(SLCANTest, ParsesFragmentedCoalescedAndTimestampedFrames)
    {
        Initialize();
        std::vector<std::vector<uint8_t>> received;
        Service.RegisterReceiveCallBack({0, 0}, {0, 7},
            [&](can_send_callback_t, CANIdentifier_t id, CANData_t data, uint8_t length) {
                EXPECT_EQ(id.CANBusNumber, 0U);
                received.emplace_back(data.Data, data.Data + length);
            });
        Bytes.Feed("t1233a");
        EXPECT_TRUE(received.empty());
        Bytes.Feed("BcD01\r\nT1234567820102A12F\rt1230\r");
        ASSERT_EQ(received.size(), 3U);
        EXPECT_EQ(received[0], (std::vector<uint8_t>{0xAB, 0xCD, 1}));
        EXPECT_EQ(received[1], (std::vector<uint8_t>{1, 2}));
        EXPECT_TRUE(received[2].empty());
    }

    TEST_F(SLCANTest, IncompleteRecordsReturnZeroWithoutKeepingAParserCopy)
    {
        int received = 0;
        Service.RegisterReceiveCallBack({0x123, 0}, [&](can_send_callback_t, CANData_t, uint8_t) { ++received; });
        for (const std::string partial : {"t", "t123", "t1232AB", "t1232ABCD"})
        {
            EXPECT_EQ(Bytes.Receive(partial.data(), partial.size()), 0U);
            EXPECT_EQ(received, 0);
        }
        const std::string complete = "t1232ABCD\r";
        EXPECT_EQ(Bytes.Receive(complete.data(), complete.size()), complete.size());
        EXPECT_EQ(received, 1);
    }

    TEST_F(SLCANTest, ReturnsOnlyTheCompletePrefixWhenTheLastRecordIsPartial)
    {
        const std::string prefix = "t1230\r";
        const std::string partial = "t1232AB";
        const std::string bytes = prefix + partial;
        int received = 0;
        Service.RegisterReceiveCallBack({0x123, 0}, [&](can_send_callback_t, CANData_t, uint8_t) { ++received; });
        EXPECT_EQ(Bytes.Receive(bytes.data(), bytes.size()), prefix.size());
        EXPECT_EQ(received, 1);
        EXPECT_EQ(Bytes.Receive(partial.data(), partial.size()), 0U);
    }

    TEST_F(SLCANTest, TransportRetainsPartialSuffixUntilMoreBytesArrive)
    {
        int received = 0;
        Service.RegisterReceiveCallBack({0x123, 0}, [&](can_send_callback_t, CANData_t, uint8_t) { ++received; });
        Bytes.Feed("t1230\rt1232AB");
        EXPECT_EQ(received, 1);
        EXPECT_EQ(Bytes.Pending, "t1232AB");
        Bytes.Feed("CD\r");
        EXPECT_EQ(received, 2);
        EXPECT_TRUE(Bytes.Pending.empty());
    }

    TEST_F(SLCANTest, RejectsMalformedFramesAndRecoversAtTheNextRecord)
    {
        Initialize();
        int received = 0;
        Service.RegisterReceiveCallBack({0x123, 0}, [&](can_send_callback_t, CANData_t, uint8_t) { ++received; });
        const std::vector<std::string> bad = {
            "t12\r", "t8000\r", "T200000000\r", "t1239\r", "t1231GG\r",
            "t1231AB0\r", "t1231ABZZZZ\r", "t1230EXTRA\r", std::string(100, 'a') + '\r', std::string(1, '\0') + '\r'
        };
        for (const auto& text : bad)
        {
            Bytes.Feed(text);
            Bytes.Feed("t1230\r");
        }
        EXPECT_EQ(received, bad.size());
        Bytes.Feed("r1230\rR000001230\rF00\rV1234\r");
    }

    TEST_F(SLCANTest, CanReplyFromAReceiveCallback)
    {
        Initialize();
        Service.RegisterReceiveCallBack({0x601, 0}, [](can_send_callback_t send, CANData_t data, uint8_t length) {
            send({0x609, 0}, data, length);
        });
        Bytes.Feed("t6013010203\r");
        EXPECT_EQ(Bytes.Writes, (std::vector<std::string>{"t6093010203\r"}));
        Advance();
    }

    TEST_F(SLCANTest, RoundTripsEveryDlcAndIdentifierWidthAcrossArbitraryChunkBoundaries)
    {
        Initialize();
        struct Frame { CANIdentifier_t Identifier; CANData_t Data; uint8_t Length; };
        std::vector<Frame> expected, received;
        Service.RegisterReceiveCallBack({0, 0}, {0, 7},
            [&](can_send_callback_t, CANIdentifier_t id, CANData_t data, uint8_t length) {
                received.push_back({id, data, length});
            });
        uint32_t random = 0x12345678;
        for (size_t i = 0; i < 256; ++i)
        {
            random = random * 1664525U + 1013904223U;
            Frame frame{{static_cast<uint32_t>(random & (i % 2 ? 0x1FFFFFFFU : 0x7FFU)), 0}, {}, static_cast<uint8_t>(i % 9)};
            for (size_t n = 0; n < 8; ++n) frame.Data.Data[n] = static_cast<uint8_t>(random >> ((n % 4) * 8));
            expected.push_back(frame);
            Service.Send(frame.Identifier, frame.Data, frame.Length);
            EXPECT_TRUE(Service.Ready());
        }
        std::string stream;
        for (const auto& record : Bytes.Writes) stream += record;
        for (size_t offset = 0; offset < stream.size();)
        {
            const size_t length = 1 + offset % 17;
            Bytes.Feed(stream.substr(offset, length));
            offset += length;
        }
        ASSERT_EQ(received.size(), expected.size());
        for (size_t i = 0; i < received.size(); ++i)
        {
            EXPECT_EQ(received[i].Identifier.CANIdentifier, expected[i].Identifier.CANIdentifier);
            ASSERT_EQ(received[i].Length, expected[i].Length);
            for (size_t n = 0; n < received[i].Length; ++n)
                EXPECT_EQ(received[i].Data.Data[n], expected[i].Data.Data[n]);
        }
    }

    TEST_F(SLCANTest, WorksWithTheExistingCppISOTPServiceInBothDirections)
    {
        Initialize();
        auto endpoint = Service.GetISOTPService({0x7E8, 0}, {0x7E0, 0}, &Timer);
        Bytes.OnWrite = [&](const std::string& text) {
            if (text == "t7E08100A000102030405\r") Bytes.Feed("t7E83300000\r");
        };
        const uint8_t data[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
        Bytes.HoldWrites = true;
        endpoint->Send(data, sizeof(data));
        EXPECT_FALSE(endpoint->Ready());
        Bytes.Writable = true;
        Bytes.HoldWrites = false;
        EXPECT_TRUE(endpoint->Ready());
        EXPECT_EQ(Bytes.Writes, (std::vector<std::string>{"t7E08100A000102030405\r", "t7E052106070809\r"}));
        std::vector<uint8_t> received;
        endpoint->RegisterReceiveCallBack([&](ICommunicationService*, const void *bytes, size_t length) {
            const auto begin = static_cast<const uint8_t*>(bytes);
            received.assign(begin, begin + length);
            return length;
        });
        Bytes.Feed("t7E88100A000102030405\r");
        EXPECT_EQ(Bytes.Writes.back(), "t7E03300000\r");
        Bytes.Feed("t7E852106070809\r");
        EXPECT_EQ(received, (std::vector<uint8_t>{0, 1, 2, 3, 4, 5, 6, 7, 8, 9}));
        Advance();
    }

    TEST_F(SLCANTest, ISOTPFlowControlIsForwardedDirectly)
    {
        Initialize();
        auto endpoint = Service.GetISOTPService({0x7E8, 0}, {0x7E0, 0}, &Timer);
        Bytes.HoldWrites = true;
        const uint8_t request[] = {0x22, 1};
        endpoint->Send(request, sizeof(request));
        Bytes.Feed("t7E88100A000102030405\r");
        ASSERT_EQ(Bytes.Writes.size(), 2U); // No SLCAN deferral or pending-write state.
        EXPECT_EQ(Bytes.Writes.back(), "t7E03300000\r");
        EXPECT_FALSE(endpoint->Ready());
        Bytes.Writable = true;
        Bytes.HoldWrites = false;
        EXPECT_TRUE(endpoint->Ready());
        ASSERT_EQ(Bytes.Writes.size(), 2U);
        EXPECT_EQ(Bytes.Writes.back(), "t7E03300000\r");
    }

    TEST_F(SLCANTest, LongSynchronousISOTPSendsCompleteWithoutPolling)
    {
        Initialize();
        auto endpoint = Service.GetISOTPService({0x7E8, 0}, {0x7E0, 0}, &Timer);
        Bytes.OnWrite = [&](const std::string& text) {
            if (text.substr(0, 6) == "t7E081") Bytes.Feed("t7E83300000\r");
        };
        const std::vector<uint8_t> payload(4095, 0xAB);
        endpoint->Send(payload.data(), payload.size());
        EXPECT_TRUE(endpoint->Ready());
        EXPECT_EQ(Bytes.Writes.size(), 586U);
        EXPECT_EQ(Timer.Tick, 0U);
        EXPECT_TRUE(endpoint->Ready());
    }
}
