#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "MockTimerService.h"
#include <memory>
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

    TEST_F(TimerServiceTest, MovesTasksInBothDirectionsAcrossTickWrap)
    {
        Timer.Tick = 0xFFFFFF00U;
        Task first([&] { Calls.push_back(1); });
        Task second([&] { Calls.push_back(2); });
        Task third([&] { Calls.push_back(3); });
        Task fourth([&] { Calls.push_back(4); });
        Timer.ScheduleTask(&third, 0x20U);
        Timer.ScheduleTask(&first, 0xFFFFFF80U);
        Timer.ScheduleTask(&fourth, 0x30U);
        Timer.ScheduleTask(&second, 0x10U);
        InterruptAt(Timer.Tick);

        Timer.ScheduleTask(&first, 0x40U);
        Timer.ScheduleTask(&fourth, 0xFFFFFF90U);
        Timer.ScheduleTask(&third, 0x08U);
        Timer.ScheduleTask(&second, 0x18U);
        InterruptAt(Timer.Tick);
        InterruptAt(0xFFFFFF80U);
        EXPECT_TRUE(Calls.empty());
        InterruptAt(0xFFFFFF90U);
        EXPECT_THAT(Calls, ElementsAre(4));
        InterruptAt(0x10U);
        EXPECT_THAT(Calls, ElementsAre(4, 3));
        InterruptAt(0x40U);
        EXPECT_THAT(Calls, ElementsAre(4, 3, 2, 1));
    }

    TEST_F(TimerServiceTest, ReschedulingAtAnEqualDeadlineGoesLast)
    {
        Task first([&] { Calls.push_back(1); });
        Task second([&] { Calls.push_back(2); });
        Task third([&] { Calls.push_back(3); });
        Timer.ScheduleTask(&first, 100);
        Timer.ScheduleTask(&second, 100);
        Timer.ScheduleTask(&third, 50);
        Timer.ScheduleTask(&third, 100);
        Timer.ScheduleTask(&first, 100);
        InterruptAt(0);
        InterruptAt(100);
        EXPECT_THAT(Calls, ElementsAre(2, 3, 1));
    }

    TEST_F(TimerServiceTest, CancelledTasksCanBeReinsertedAfterDrainingTheQueue)
    {
        Task first([&] { Calls.push_back(1); });
        Task second([&] { Calls.push_back(2); });
        Task third([&] { Calls.push_back(3); });
        Timer.ScheduleTask(&first, 100);
        Timer.ScheduleTask(&second, 200);
        Timer.ScheduleTask(&third, 300);
        InterruptAt(0);
        Timer.UnScheduleTask(&second);
        Timer.UnScheduleTask(&second);
        Timer.UnScheduleTask(&third);
        Timer.UnScheduleTask(&first);
        InterruptAt(0);
        InterruptAt(300);
        EXPECT_TRUE(Calls.empty());
        Timer.ScheduleTask(&second, 400);
        Timer.ScheduleTask(&third, 500);
        Timer.ScheduleTask(&first, 600);
        InterruptAt(300);
        InterruptAt(600);
        EXPECT_THAT(Calls, ElementsAre(2, 3, 1));
    }

    TEST_F(TimerServiceTest, CallbackCanRescheduleItselfAlongsideOneShot)
    {
        Task recurring([&] {
            EXPECT_FALSE(static_cast<bool>(recurring.Scheduled));
            Calls.push_back(1);
            if (Calls.size() == 1)
                Timer.ScheduleTask(&recurring, 200);
        });
        Timer.ScheduleTask(&recurring, 100);
        auto value = std::make_shared<int>(2);
        std::weak_ptr<int> lifetime = value;
        static_cast<ITimerService &>(Timer).ScheduleCallBack([&, value] { Calls.push_back(*value); }, 150);
        value.reset();
        InterruptAt(0);
        InterruptAt(100);
        EXPECT_TRUE(static_cast<bool>(recurring.Scheduled));
        EXPECT_FALSE(lifetime.expired());
        InterruptAt(150);
        EXPECT_TRUE(lifetime.expired());
        InterruptAt(200);
        EXPECT_THAT(Calls, ElementsAre(1, 2, 1));
        EXPECT_FALSE(static_cast<bool>(recurring.Scheduled));
    }
}
