#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "MockTimerService.h"
#include <vector>

using namespace testing;
using namespace EmbeddedIOServices;

namespace UnitTests
{
    class TimerServiceTest : public ::testing::Test
    {
    protected:
        NiceMock<MockTimerService> Timer;
        std::vector<int> Calls;

        TimerServiceTest()
        {
            ON_CALL(Timer, GetTick()).WillByDefault([this] { return Timer.Tick; });
            ON_CALL(Timer, GetTicksPerSecond()).WillByDefault(Return(1000000));
        }

        void InterruptAt(tick_t tick)
        {
            Timer.Tick = tick;
            Timer.ReturnCallBackPrivateFunction();
        }
    };

    TEST_F(TimerServiceTest, ExecutesTasksInDeadlineOrder)
    {
        Task first([&] { Calls.push_back(1); });
        Task second([&] { Calls.push_back(2); });
        Timer.ScheduleTask(&first, 100);
        Timer.ScheduleTask(&second, 150);
        // Scheduling updates are applied by the timer interrupt.
        InterruptAt(0);
        EXPECT_TRUE(static_cast<bool>(first.Scheduled));
        EXPECT_TRUE(static_cast<bool>(second.Scheduled));
        EXPECT_TRUE(Calls.empty());
        InterruptAt(100);
        EXPECT_EQ(Calls, (std::vector<int>{1}));
        EXPECT_FALSE(static_cast<bool>(first.Scheduled));
        EXPECT_TRUE(static_cast<bool>(second.Scheduled));
        InterruptAt(150);
        EXPECT_EQ(Calls, (std::vector<int>{1, 2}));
        EXPECT_FALSE(static_cast<bool>(second.Scheduled));
        InterruptAt(200);
        EXPECT_EQ(Calls.size(), 2U);
    }

    TEST_F(TimerServiceTest, PreservesDeadlineOrderAcrossTickWrap)
    {
        Timer.Tick = 0xFFFFFF00U;
        Task first([&] { Calls.push_back(1); });
        Task second([&] { Calls.push_back(2); });
        Timer.ScheduleTask(&first, 0xFFFFFF80U);
        Timer.ScheduleTask(&second, 0x20U);
        InterruptAt(0xFFFFFF00U);
        EXPECT_TRUE(Calls.empty());
        InterruptAt(0xFFFFFF80U);
        EXPECT_EQ(Calls, (std::vector<int>{1}));
        EXPECT_TRUE(static_cast<bool>(second.Scheduled));
        InterruptAt(0x20U);
        EXPECT_EQ(Calls, (std::vector<int>{1, 2}));
        EXPECT_FALSE(static_cast<bool>(second.Scheduled));
    }

    TEST_F(TimerServiceTest, ReschedulingReplacesTheOldDeadline)
    {
        Task task([&] { Calls.push_back(1); });
        Timer.ScheduleTask(&task, 100);
        InterruptAt(0);
        Timer.ScheduleTask(&task, 200);
        InterruptAt(0);
        InterruptAt(100);
        EXPECT_TRUE(Calls.empty());
        EXPECT_TRUE(static_cast<bool>(task.Scheduled));
        InterruptAt(200);
        EXPECT_EQ(Calls, (std::vector<int>{1}));
        EXPECT_FALSE(static_cast<bool>(task.Scheduled));
    }

    TEST_F(TimerServiceTest, CancellationPreventsExecution)
    {
        Task task([&] { Calls.push_back(1); });
        Timer.ScheduleTask(&task, 100);
        InterruptAt(0);
        EXPECT_TRUE(static_cast<bool>(task.Scheduled));
        Timer.UnScheduleTask(&task);
        InterruptAt(0);
        EXPECT_FALSE(static_cast<bool>(task.Scheduled));
        InterruptAt(100);
        EXPECT_TRUE(Calls.empty());
    }
}
