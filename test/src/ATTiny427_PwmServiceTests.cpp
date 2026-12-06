#include "gtest/gtest.h"
#include "PwmService_ATTiny427Expander.h"

using namespace EmbeddedIOServices;

TEST(ATTiny427_PwmServiceTests, ReadsInitializedAndUpdatedOutputConfiguration)
{
    ATTiny427_ExpanderService expander(ATTiny427_ExpanderComm_UART0);
    PwmService_ATTiny427Expander pwm(&expander);
    pwm.InitOutput(8, 1000.0f, 0.00025f);
    EXPECT_NEAR(pwm.ReadFrequency(8), 1000.0f, 1.0f);
    EXPECT_NEAR(pwm.ReadDuty(8), 0.25f, 0.001f);
    pwm.WriteFrequency(8, 2000.0f);
    EXPECT_NEAR(pwm.ReadFrequency(8), 2000.0f, 1.0f);
    EXPECT_NEAR(pwm.ReadDuty(8), 0.25f, 0.001f);
    pwm.WriteFrequency(8, 100.0f);
    EXPECT_NEAR(pwm.ReadFrequency(8), 100.0f, 0.1f);
    EXPECT_NEAR(pwm.ReadDuty(8), 0.25f, 0.001f);
    pwm.WriteFrequency(8, 2000.0f);
    pwm.WriteDuty(8, 0.75f);
    EXPECT_NEAR(pwm.ReadFrequency(8), 2000.0f, 1.0f);
    EXPECT_NEAR(pwm.ReadDuty(8), 0.75f, 0.001f);
}

TEST(ATTiny427_PwmServiceTests, SplitModeOutputReadbackUsesTheCorrectTimerHalf)
{
    ATTiny427_ExpanderService expander(ATTiny427_ExpanderComm_UART0);
    PwmService_ATTiny427Expander pwm(&expander);
    pwm.InitOutput(3, 1000.0f, 0.00025f);
    EXPECT_NEAR(pwm.ReadFrequency(3), 1000.0f, 5.0f);
    EXPECT_NEAR(pwm.ReadDuty(3), 0.25f, 0.015f);
    pwm.WritePulseWidth(3, 0.0005f);
    EXPECT_NEAR(pwm.ReadPulseWidth(3), 0.0005f, 0.000005f);
    EXPECT_NEAR(pwm.ReadDuty(3), 0.5f, 0.005f);
}

TEST(ATTiny427_PwmServiceTests, UninitializedAndNullPinsHaveNoWaveform)
{
    ATTiny427_ExpanderService expander(ATTiny427_ExpanderComm_UART0);
    PwmService_ATTiny427Expander pwm(&expander);
    EXPECT_FLOAT_EQ(pwm.ReadFrequency(8), 0.0f);
    EXPECT_FLOAT_EQ(pwm.ReadPulseWidth(8), 0.0f);
    EXPECT_FLOAT_EQ(pwm.ReadDuty(0xFFFF), 0.0f);
}
