#include "gtest/gtest.h"
#include "IPwmService.h"
#include <limits>

using namespace EmbeddedIOServices;

namespace
{
    class Pwm : public IPwmService
    {
    public:
        float frequency = 0.0f;
        float pulseWidth = 0.0f;
        unsigned reads = 0;
        unsigned writes = 0;
        void InitInput(pwmpin_t, float) override { frequency = pulseWidth = 0.0f; }
        void InitOutput(pwmpin_t pin, float hz, float pulse) override
        { WriteFrequencyAndPulseWidth(pin, hz, pulse); }
        void ReadFrequencyAndPulseWidth(pwmpin_t, float& hz, float& pulse) override
        { ++reads; hz = frequency; pulse = pulseWidth; }
        void WriteFrequencyAndPulseWidth(pwmpin_t, float hz, float pulse) override
        {
            if (!IsValidOutput(hz, pulse)) return;
            ++writes;
            frequency = hz;
            pulseWidth = pulse;
        }
    };

    TEST(PwmServiceTests, FrequencyChangesPreserveDutyAcrossRepeatedUpdates)
    {
        Pwm pwm;
        pwm.InitOutput(1, 1000.0f, 0.00025f);
        pwm.WriteFrequency(1, 2000.0f);
        EXPECT_FLOAT_EQ(pwm.frequency, 2000.0f);
        EXPECT_FLOAT_EQ(pwm.pulseWidth, 0.000125f);
        pwm.WriteFrequency(1, 500.0f);
        EXPECT_FLOAT_EQ(pwm.pulseWidth, 0.0005f);
        EXPECT_FLOAT_EQ(pwm.ReadDuty(1), 0.25f);
    }

    TEST(PwmServiceTests, DutyAndPulseWidthChangesPreserveFrequency)
    {
        Pwm pwm;
        pwm.InitOutput(1, 1000.0f, 0.00025f);
        pwm.WriteDuty(1, 0.75f);
        EXPECT_FLOAT_EQ(pwm.frequency, 1000.0f);
        EXPECT_FLOAT_EQ(pwm.pulseWidth, 0.00075f);
        pwm.WritePulseWidth(1, 0.0005f);
        EXPECT_FLOAT_EQ(pwm.frequency, 1000.0f);
        EXPECT_FLOAT_EQ(pwm.ReadDuty(1), 0.5f);
    }

    TEST(PwmServiceTests, CombinedReadsUseOneSnapshot)
    {
        Pwm pwm;
        pwm.InitOutput(1, 1000.0f, 0.00025f);
        float frequency, duty;
        pwm.ReadFrequencyAndDuty(1, frequency, duty);
        EXPECT_EQ(pwm.reads, 1U);
        EXPECT_FLOAT_EQ(frequency, 1000.0f);
        EXPECT_FLOAT_EQ(duty, 0.25f);
        EXPECT_FLOAT_EQ(pwm.ReadFrequency(1), frequency);
        EXPECT_FLOAT_EQ(pwm.ReadPulseWidth(1), 0.00025f);
    }

    TEST(PwmServiceTests, CombinedWriteNeedsNoReadAndSupportsDutyEndpoints)
    {
        Pwm pwm;
        pwm.WriteFrequencyAndDuty(1, 1000.0f, 1.0f);
        EXPECT_EQ(pwm.reads, 0U);
        EXPECT_EQ(pwm.writes, 1U);
        EXPECT_FLOAT_EQ(pwm.pulseWidth, 0.001f);
        pwm.WriteFrequency(1, 2000.0f);
        EXPECT_FLOAT_EQ(pwm.ReadDuty(1), 1.0f);
        pwm.WriteDuty(1, 0.0f);
        EXPECT_FLOAT_EQ(pwm.pulseWidth, 0.0f);
    }

    TEST(PwmServiceTests, InvalidRequestsDoNotChangeOutput)
    {
        Pwm pwm;
        pwm.InitOutput(1, 1000.0f, 0.00025f);
        for (float invalid : {0.0f, -1.0f, std::numeric_limits<float>::infinity(),
                              std::numeric_limits<float>::quiet_NaN()})
            pwm.WriteFrequency(1, invalid);
        for (float invalid : {-0.1f, 1.1f, std::numeric_limits<float>::infinity(),
                              std::numeric_limits<float>::quiet_NaN()})
            pwm.WriteDuty(1, invalid);
        pwm.WritePulseWidth(1, -1.0f);
        pwm.WritePulseWidth(1, 0.002f);
        EXPECT_EQ(pwm.writes, 1U);
        EXPECT_FLOAT_EQ(pwm.frequency, 1000.0f);
        EXPECT_FLOAT_EQ(pwm.pulseWidth, 0.00025f);
    }

    TEST(PwmServiceTests, PartialWritesWithoutAnOutputFrequencyAreIgnored)
    {
        Pwm pwm;
        pwm.InitInput(1, 1.0f);
        pwm.WriteDuty(1, 0.5f);
        pwm.WritePulseWidth(1, 0.0005f);
        pwm.WriteFrequency(1, 1000.0f);
        EXPECT_EQ(pwm.writes, 0U);
        EXPECT_FLOAT_EQ(pwm.ReadDuty(1), 0.0f);
    }

    class DutyOptimizedPwm : public Pwm
    {
    public:
        unsigned dutyWrites = 0;
        void WriteDuty(pwmpin_t, float duty) override
        { ++dutyWrites; pulseWidth = duty / frequency; }
    };

    TEST(PwmServiceTests, IndividualMethodsRemainVirtuallyOverridable)
    {
        DutyOptimizedPwm pwm;
        pwm.InitOutput(1, 1000.0f, 0.0f);
        IPwmService& service = pwm;
        service.WriteDuty(1, 0.5f);
        EXPECT_EQ(pwm.dutyWrites, 1U);
        EXPECT_EQ(pwm.writes, 1U);
        EXPECT_FLOAT_EQ(service.ReadDuty(1), 0.5f);
    }
}
