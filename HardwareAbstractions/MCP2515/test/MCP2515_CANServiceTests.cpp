#include "MCP2515_CANService.h"
#include "gtest/gtest.h"
#include <array>
#include <vector>
#include <algorithm>

using namespace EmbeddedIOServices;

namespace
{
    class TestClock : public ITimerService
    {
        void ScheduleCallBack(tick_t) override {}
    public:
        tick_t Tick = 0;
        tick_t GetTick() override { return Tick; }
        tick_t GetTicksPerSecond() override { return 1000000; }
    };

    class MCP2515Test : public ::testing::Test
    {
    protected:
        TestClock Clock;
        MCP2515_CANService Service{&Clock, 2};
        std::array<uint8_t, 128> Registers = {};
        std::vector<std::vector<uint8_t>> Commands;
        bool ChangeModes = true;

        // The model executes complete CS-delimited transactions and returns
        // dummy MISO bytes during command/address, just like the real SPI bus.
        void Exchange(const std::vector<uint8_t>& command)
        {
            Commands.push_back(command);
            std::vector<uint8_t> response(command.size());
            switch (command[0])
            {
            case 0xC0:
                Registers.fill(0);
                Registers[0x0E] = 0x80;
                Registers[0x0F] = 0x87;
                break;
            case 0x03:
                for (size_t i = 2; i < command.size(); ++i)
                    response[i] = Registers[command[1] + i - 2];
                break;
            case 0x02:
                for (size_t i = 2; i < command.size(); ++i)
                    Registers[command[1] + i - 2] = command[i];
                if (command[1] == 0x0F && ChangeModes)
                    Registers[0x0E] = command[2] & 0xE0;
                break;
            case 0x05:
                Registers[command[1]] = (Registers[command[1]] & ~command[2]) | (command[3] & command[2]);
                break;
            case 0x40:
                for (size_t i = 1; i < command.size(); ++i)
                    Registers[0x30 + i] = command[i];
                break;
            case 0x81: Registers[0x30] |= 0x08; break;
            default: FAIL() << "Unexpected SPI opcode " << unsigned(command[0]);
            }
            EXPECT_TRUE(Service.Receive(response.data(), response.size()));
        }

        std::vector<uint8_t> Step()
        {
            uint8_t buffer[MCP2515_CANService::TransactionBufferSize];
            const size_t size = Service.Transmit(buffer, sizeof(buffer));
            if (size == 0) return {};
            std::vector<uint8_t> command(buffer, buffer + size);
            Exchange(command);
            return command;
        }

        void Initialize(uint32_t oscillator = 16000000, uint32_t bitRate = 500000,
                        MCP2515_CANService::Mode mode = MCP2515_CANService::Mode::Normal)
        {
            ASSERT_TRUE(Service.Initialize(oscillator, bitRate, mode));
            ASSERT_EQ(Step(), std::vector<uint8_t>({0xC0}));
            Clock.Tick += 100;
            for (unsigned i = 0; i < 20 && !Service.IsReady(); ++i) Step();
            ASSERT_TRUE(Service.IsReady());
        }

        void StartTransmit()
        {
            EXPECT_EQ(Step()[0], 0x03); // Poll, select queued frame.
            EXPECT_EQ(Step()[0], 0x40); // Load TX0.
            EXPECT_EQ(Step()[0], 0x81); // Request actual CAN transmission.
        }

        void CompleteTransmit()
        {
            Registers[0x30] &= ~0x08;
            Registers[0x2C] |= 0x04;
            Step(); // Read completion flag.
            EXPECT_EQ(Step(), std::vector<uint8_t>({0x05, 0x2C, 0x04, 0x00}));
        }

        void InjectReceive(unsigned buffer, uint32_t id, uint8_t length = 3, bool remote = false)
        {
            const unsigned address = buffer == 0 ? 0x60 : 0x70;
            Registers[address] = remote ? 0x08 : 0x00;
            if (id > 0x7FF)
            {
                Registers[address + 1] = id >> 21;
                Registers[address + 2] = ((id >> 13) & 0xE0) | 0x08 | ((id >> 16) & 3);
                Registers[address + 3] = id >> 8;
                Registers[address + 4] = id;
            }
            else
            {
                Registers[address + 1] = id >> 3;
                Registers[address + 2] = id << 5;
                Registers[address + 3] = Registers[address + 4] = 0;
            }
            Registers[address + 5] = length;
            for (unsigned i = 0; i < 8; ++i) Registers[address + 6 + i] = 0xA0 + i;
            Registers[0x2C] |= 1U << buffer;
        }
    };

    TEST_F(MCP2515Test, InitializationUsesSeparateTransactionsAndExactBitTiming)
    {
        Initialize();
        EXPECT_EQ(Registers[0x0E], 0);
        EXPECT_EQ(Registers[0x2B], 0x07);
        EXPECT_EQ(Registers[0x60], 0x04);
        EXPECT_EQ(Registers[0x70], 0x00);
        for (unsigned i = 0x20; i <= 0x27; ++i) EXPECT_EQ(Registers[i], 0);
        const unsigned prescaler = (Registers[0x2A] & 0x3F) + 1;
        const unsigned quanta = 1 + (Registers[0x29] & 7) + 1 + ((Registers[0x29] >> 3) & 7) + 1 + (Registers[0x28] & 7) + 1;
        EXPECT_EQ(16000000U / (2 * prescaler * quanta), 500000U);
        EXPECT_TRUE(Registers[0x29] & 0x80);
    }

    TEST_F(MCP2515Test, CommonOscillatorsAndRatesHaveValidSegments)
    {
        for (uint32_t oscillator : {8000000U, 16000000U, 20000000U})
        for (uint32_t rate : {125000U, 250000U, 500000U, 1000000U})
        {
            if (oscillator == 8000000 && rate == 1000000)
            { EXPECT_FALSE(Service.Initialize(oscillator, rate)); continue; }
            Initialize(oscillator, rate);
            const unsigned propagation = (Registers[0x29] & 7) + 1;
            const unsigned phase1 = ((Registers[0x29] >> 3) & 7) + 1;
            const unsigned phase2 = (Registers[0x28] & 7) + 1;
            const unsigned quanta = 1 + propagation + phase1 + phase2;
            EXPECT_GE(phase2, 2U);
            EXPECT_GE(propagation + phase1, phase2);
            EXPECT_EQ(uint64_t(2) * ((Registers[0x2A] & 0x3F) + 1) * quanta * rate, oscillator);
        }
    }

    TEST_F(MCP2515Test, ResetDelayIsNonblockingAndWrapAware)
    {
        Clock.Tick = 0xFFFFFFF8;
        ASSERT_TRUE(Service.Initialize(16000000, 500000));
        Step();
        EXPECT_TRUE(Step().empty());
        Clock.Tick += 7;
        EXPECT_TRUE(Step().empty());
        ++Clock.Tick;
        EXPECT_EQ(Step(), std::vector<uint8_t>({0x03, 0x0E, 0x00}));
    }

    TEST_F(MCP2515Test, RejectsInvalidConfigurationAndTimesOutAnUnresponsiveModeChange)
    {
        EXPECT_FALSE(Service.Initialize(0, 500000));
        EXPECT_FALSE(Service.Initialize(16000000, 0));
        EXPECT_FALSE(Service.Initialize(16000000, 333333));
        ChangeModes = false;
        ASSERT_TRUE(Service.Initialize(16000000, 500000));
        Step(); Clock.Tick += 100;
        for (unsigned i = 0; i < 8; ++i) Step();
        Clock.Tick += 10000;
        EXPECT_TRUE(Step().empty());
        EXPECT_FALSE(Service.IsReady());
        EXPECT_EQ(Service.GetError(), MCP2515_CANService::Error::ConfigurationTimeout);
    }

    TEST_F(MCP2515Test, OneExchangeInFlightAndMalformedResponsesDoNotAdvanceState)
    {
        ASSERT_TRUE(Service.Initialize(16000000, 500000));
        uint8_t bytes[16] = {};
        EXPECT_EQ(Service.Transmit(bytes, 0), 0U);
        EXPECT_EQ(Service.Transmit(bytes), 1U);
        EXPECT_TRUE(Service.WaitingForResponse());
        EXPECT_EQ(Service.Transmit(bytes), 0U);
        EXPECT_FALSE(Service.Receive(nullptr, 1));
        EXPECT_FALSE(Service.Receive(bytes, 2));
        EXPECT_TRUE(Service.WaitingForResponse());
        EXPECT_TRUE(Service.Receive(bytes, 1));
        EXPECT_FALSE(Service.WaitingForResponse());
        EXPECT_FALSE(Service.Receive(bytes, 1));
    }

    TEST_F(MCP2515Test, StandardTransmitWaitsForCANSuccessAndAcknowledgesBeforeCallback)
    {
        Initialize();
        unsigned completed = 0;
        CANData_t data = {{1,2,3,4,5,6,7,8}};
        ASSERT_TRUE(Service.TrySend({0x7E0,2}, data, 8, [&] {
            EXPECT_EQ(Registers[0x2C] & 4, 0);
            ++completed;
        }));
        StartTransmit();
        EXPECT_EQ(Registers[0x31], 0xFC);
        EXPECT_EQ(Registers[0x32], 0x00);
        EXPECT_EQ(Registers[0x35], 8);
        for (unsigned i=0;i<8;++i) EXPECT_EQ(Registers[0x36+i], i+1);
        for (unsigned i=0;i<4;++i) Step();
        EXPECT_EQ(completed,0U);
        CompleteTransmit();
        EXPECT_EQ(completed,1U);
    }

    TEST_F(MCP2515Test, ExtendedTransmitAndQueuedFramesPreserveSubmissionOrder)
    {
        Initialize();
        const uint32_t id = 0x18DAF110;
        std::vector<unsigned> completed;
        ASSERT_TRUE(Service.TrySend({id,2}, {}, 0, [&] { completed.push_back(1); }));
        ASSERT_TRUE(Service.TrySend({0x100,2}, {}, 0, [&] { completed.push_back(2); }));
        StartTransmit();
        EXPECT_EQ(Registers[0x31], id >> 21);
        EXPECT_EQ(Registers[0x32], ((id >> 13) & 0xE0) | 8 | ((id >> 16) & 3));
        EXPECT_EQ(Registers[0x33], (id >> 8) & 0xFF);
        EXPECT_EQ(Registers[0x34], id & 0xFF);
        CompleteTransmit();
        EXPECT_EQ(Step()[0],0x40);
        EXPECT_EQ(Registers[0x31],0x20);
        Step();
        CompleteTransmit();
        EXPECT_EQ(completed,std::vector<unsigned>({1,2}));
    }

    TEST_F(MCP2515Test, BothReceiveBuffersDeliverAfterIndividualAcknowledgement)
    {
        Initialize();
        std::vector<uint32_t> received;
        for (uint32_t id : {0x601U,0x18DAF110U})
            Service.RegisterReceiveCallBack({id,2}, [&,id](can_send_callback_t, CANData_t data, uint8_t length) {
                EXPECT_EQ(Registers[0x2C] & (id == 0x601 ? 1 : 2),0);
                EXPECT_EQ(length,3);
                EXPECT_EQ(data.Data[0],0xA0);
                EXPECT_EQ(data.Data[3],0);
                received.push_back(id);
            });
        InjectReceive(0,0x601); InjectReceive(1,0x18DAF110);
        Step(); Step();
        EXPECT_TRUE(received.empty());
        EXPECT_EQ(Step(),std::vector<uint8_t>({0x05,0x2C,1,0}));
        EXPECT_EQ(Registers[0x2C],2);
        Step(); Step();
        EXPECT_EQ(received,std::vector<uint32_t>({0x601,0x18DAF110}));
    }

    TEST_F(MCP2515Test, NewReceiveFlagSurvivesAcknowledgingTheOtherBuffer)
    {
        Initialize();
        unsigned received = 0;
        Service.RegisterReceiveCallBack({0x601,2}, [&](can_send_callback_t, CANData_t, uint8_t) { ++received; });
        InjectReceive(0,0x601);
        Step(); Step();
        InjectReceive(1,0x601);
        Step();
        EXPECT_EQ(Registers[0x2C],2);
        Step(); Step(); Step();
        EXPECT_EQ(received,2U);
    }

    TEST_F(MCP2515Test, RemoteFramesAreAcknowledgedWithoutBecomingDataFrames)
    {
        Initialize();
        unsigned received = 0;
        Service.RegisterReceiveCallBack({0x601,2}, [&](can_send_callback_t, CANData_t, uint8_t) { ++received; });
        InjectReceive(0,0x601,8,true);
        Step(); Step(); Step();
        EXPECT_EQ(received,0U);
        EXPECT_EQ(Registers[0x2C] & 1,0);
    }

    TEST_F(MCP2515Test, QueueIsBoundedAndCompletionCanQueueAnotherFrame)
    {
        Initialize();
        EXPECT_FALSE(Service.TrySend({0x100,1},{},0));
        EXPECT_FALSE(Service.TrySend({0x100,2},{},9));
        ASSERT_TRUE(Service.TrySend({0x100,2},{},0,[&] { EXPECT_TRUE(Service.TrySend({0x200,2},{},0)); }));
        for (size_t i=1;i<MCP2515_CANService::TransmitQueueCapacity;++i)
            ASSERT_TRUE(Service.TrySend({0x100,2},{},0));
        EXPECT_FALSE(Service.TrySend({0x100,2},{},0));
        EXPECT_EQ(Service.GetTransmitOverflowCount(),1U);
        StartTransmit();
        EXPECT_FALSE(Service.TrySend({0x100,2},{},0)); // Active frame still counts.
        CompleteTransmit();
        EXPECT_FALSE(Service.TrySend({0x100,2},{},0)); // Callback refilled the free slot.
    }

    TEST_F(MCP2515Test, CircularQueueWrapsWithoutChangingOrderLengthsOrCallbacks)
    {
        Initialize();
        unsigned completed = 0;
        for (unsigned batch = 0; batch < 12; ++batch)
        {
            for (unsigned i = 0; i < MCP2515_CANService::TransmitQueueCapacity; ++i)
            {
                const unsigned sequence = batch * MCP2515_CANService::TransmitQueueCapacity + i;
                CANData_t data = {{static_cast<uint8_t>(sequence)}};
                ASSERT_TRUE(Service.TrySend({0x100 + i,2}, data, i % 9, [&,sequence] {
                    EXPECT_EQ(completed,sequence);
                    ++completed;
                }));
            }
            Step(); // Poll status and pop the first frame.
            for (unsigned i = 0; i < MCP2515_CANService::TransmitQueueCapacity; ++i)
            {
                EXPECT_EQ(Step()[0],0x40);
                EXPECT_EQ(Registers[0x35],i % 9);
                if (i % 9 != 0)
                    EXPECT_EQ(Registers[0x36],batch * MCP2515_CANService::TransmitQueueCapacity + i);
                EXPECT_EQ(Step()[0],0x81);
                CompleteTransmit();
            }
        }
        EXPECT_EQ(completed,192U);
    }

    TEST_F(MCP2515Test, ErrorStatusAndOverflowAcknowledgementPreserveBusOff)
    {
        Initialize();
        Registers[0x2D] = 0xE0;
        Step();
        EXPECT_EQ(Service.GetErrorFlags(),0xE0);
        EXPECT_EQ(Service.GetReceiveOverflowCount(),1U);
        EXPECT_EQ(Step(),std::vector<uint8_t>({0x05,0x2D,0xC0,0}));
        EXPECT_EQ(Registers[0x2D],0x20);
        EXPECT_TRUE(Service.IsReady()); // Transport remains pollable during bus-off.
    }

    TEST_F(MCP2515Test, ListenOnlyModeRejectsTransmission)
    {
        Initialize(16000000,500000,MCP2515_CANService::Mode::ListenOnly);
        EXPECT_EQ(Registers[0x0E],0x60);
        EXPECT_FALSE(Service.TrySend({0x100,2},{},0));
    }
}
