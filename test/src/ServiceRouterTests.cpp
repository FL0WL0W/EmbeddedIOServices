#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "MockAnalogService.h"
#include "MockDigitalService.h"
#include "MockTimerService.h"
#include "MockPwmService.h"
#include "AnalogServiceRouter.h"
#include "DigitalServiceRouter.h"
#include "PwmServiceRouter.h"

using namespace EmbeddedIOServices;
using namespace testing;

namespace
{
    TEST(ServiceRouterTests, DigitalRoutesInputOutputReadAndInterruptsIndependently)
    {
        StrictMock<MockDigitalService> feedback, control;
        StrictMock<MockTimerService> timer;
        unsigned translations = 0;
        DigitalServiceRouter digital([&](uint16_t pin, PinAccess access) -> PinRoute<IDigitalService> {
            ++translations;
            if (pin != 147) return {};
            if (access == PinAccess::Output) return {&control, 196};
            return {&feedback, 190};
        });
        IDigitalService& service = digital;
        EXPECT_CALL(feedback, InitPin(190, In));
        service.InitPin(147, In);
        EXPECT_CALL(control, InitPin(196, Out));
        service.InitPin(147, Out);
        EXPECT_CALL(feedback, Read(190)).WillOnce(Return(true));
        EXPECT_TRUE(service.Read(147));
        EXPECT_CALL(control, Write(196, false));
        service.Write(147, false);
        tick_t received = 0;
        EXPECT_CALL(feedback, AttachInterrupt(190, Ref(timer), _))
            .WillOnce(Invoke([](uint16_t, ITimerService &, digital_interrupt_callback_t callback) {
                callback(1234);
            }));
        service.AttachInterrupt(147, timer, [&](tick_t tick) { received = tick; });
        EXPECT_EQ(received, 1234u);
        EXPECT_CALL(feedback, DetachInterrupt(190));
        service.DetachInterrupt(147);
        EXPECT_EQ(translations, 6U);
    }

    TEST(ServiceRouterTests, AnalogSupportsSingleArgumentMappersAndMultipleServices)
    {
        StrictMock<MockAnalogService> mcu, expander;
        AnalogServiceRouter analog([&](uint16_t pin) -> PinRoute<IAnalogService> {
            if (pin == 263) return {&mcu, 0};
            if (pin == 264) return {&expander, 5};
            return {};
        });
        IAnalogService& service = analog;
        EXPECT_CALL(mcu, InitPin(0));
        service.InitPin(263);
        EXPECT_CALL(expander, InitPin(5));
        service.InitPin(264);
        EXPECT_CALL(mcu, Read(0)).WillOnce(Return(1.25f));
        EXPECT_FLOAT_EQ(service.Read(263), 1.25f);
        EXPECT_CALL(expander, Read(5)).WillOnce(Return(2.5f));
        EXPECT_FLOAT_EQ(service.Read(264), 2.5f);
    }

    class OptimizedPwm : public MockPwmService
    {
    public:
        MOCK_METHOD1(ReadPeriod, float(pwmpin_t));
        MOCK_METHOD1(ReadFrequency, float(pwmpin_t));
        MOCK_METHOD1(ReadPulseWidth, float(pwmpin_t));
        MOCK_METHOD1(ReadDuty, float(pwmpin_t));
        MOCK_METHOD3(ReadPeriodAndDutyCycle, void(pwmpin_t, float&, float&));
        MOCK_METHOD3(ReadFrequencyAndPulseWidth, void(pwmpin_t, float&, float&));
        MOCK_METHOD3(ReadFrequencyAndDuty, void(pwmpin_t, float&, float&));
        MOCK_METHOD2(WritePeriod, void(pwmpin_t, float));
        MOCK_METHOD2(WriteFrequency, void(pwmpin_t, float));
        MOCK_METHOD2(WritePulseWidth, void(pwmpin_t, float));
        MOCK_METHOD2(WriteDuty, void(pwmpin_t, float));
        MOCK_METHOD3(WritePeriodAndDutyCycle, void(pwmpin_t, float, float));
        MOCK_METHOD3(WriteFrequencyAndPulseWidth, void(pwmpin_t, float, float));
        MOCK_METHOD3(WriteFrequencyAndDuty, void(pwmpin_t, float, float));
    };

    TEST(ServiceRouterTests, PwmPreservesEveryBackendOverrideAndTranslatesOnlyOncePerCall)
    {
        StrictMock<OptimizedPwm> mcu, expander;
        unsigned translations = 0;
        PinAccess lastAccess = PinAccess::Read;
        PwmServiceRouter pwm([&](uint16_t pin, PinAccess access) -> PinRoute<IPwmService> {
            ++translations;
            lastAccess = access;
            if (pin == 106) return {&mcu, 6};
            if (pin == 206) return {&expander, 16};
            return {};
        });
        IPwmService& service = pwm;
        EXPECT_CALL(mcu, InitInput(6, 2.0f));
        service.InitInput(106, 2.0f);
        EXPECT_EQ(lastAccess, PinAccess::Input);
        EXPECT_CALL(expander, InitOutput(16, 0.001f, 0.00025f));
        service.InitOutput(206, 0.001f, 0.00025f);
        EXPECT_EQ(lastAccess, PinAccess::Output);

        EXPECT_CALL(mcu, ReadPeriod(6)).WillOnce(Return(0.001f));
        EXPECT_FLOAT_EQ(service.ReadPeriod(106), 0.001f);
        EXPECT_CALL(expander, ReadFrequency(16)).WillOnce(Return(1000.0f));
        EXPECT_FLOAT_EQ(service.ReadFrequency(206), 1000.0f);
        EXPECT_CALL(mcu, ReadPulseWidth(6)).WillOnce(Return(0.00025f));
        EXPECT_FLOAT_EQ(service.ReadPulseWidth(106), 0.00025f);
        EXPECT_CALL(expander, ReadDuty(16)).WillOnce(Return(0.25f));
        EXPECT_FLOAT_EQ(service.ReadDuty(206), 0.25f);
        EXPECT_EQ(lastAccess, PinAccess::Read);
        float first, second;
        EXPECT_CALL(mcu, ReadPeriodAndPulseWidth(6, _, _))
            .WillOnce(DoAll(SetArgReferee<1>(0.001f), SetArgReferee<2>(0.00025f)));
        service.ReadPeriodAndPulseWidth(106, first, second);
        EXPECT_FLOAT_EQ(first, 0.001f);
        EXPECT_FLOAT_EQ(second, 0.00025f);
        EXPECT_CALL(expander, ReadPeriodAndDutyCycle(16, _, _))
            .WillOnce(DoAll(SetArgReferee<1>(0.002f), SetArgReferee<2>(0.5f)));
        service.ReadPeriodAndDutyCycle(206, first, second);
        EXPECT_FLOAT_EQ(first, 0.002f);
        EXPECT_FLOAT_EQ(second, 0.5f);
        EXPECT_CALL(mcu, ReadFrequencyAndPulseWidth(6, _, _))
            .WillOnce(DoAll(SetArgReferee<1>(2000.0f), SetArgReferee<2>(0.000125f)));
        service.ReadFrequencyAndPulseWidth(106, first, second);
        EXPECT_FLOAT_EQ(first, 2000.0f);
        EXPECT_FLOAT_EQ(second, 0.000125f);
        EXPECT_CALL(expander, ReadFrequencyAndDuty(16, _, _))
            .WillOnce(DoAll(SetArgReferee<1>(500.0f), SetArgReferee<2>(0.75f)));
        service.ReadFrequencyAndDuty(206, first, second);
        EXPECT_FLOAT_EQ(first, 500.0f);
        EXPECT_FLOAT_EQ(second, 0.75f);

        EXPECT_CALL(mcu, WritePeriodAndPulseWidth(6, 0.001f, 0.00025f));
        service.WritePeriodAndPulseWidth(106, 0.001f, 0.00025f);
        EXPECT_CALL(expander, WritePeriod(16, 0.002f));
        service.WritePeriod(206, 0.002f);
        EXPECT_CALL(mcu, WriteFrequency(6, 2000.0f));
        service.WriteFrequency(106, 2000.0f);
        EXPECT_CALL(expander, WritePulseWidth(16, 0.0005f));
        service.WritePulseWidth(206, 0.0005f);
        EXPECT_CALL(mcu, WriteDuty(6, 0.5f));
        service.WriteDuty(106, 0.5f);
        EXPECT_CALL(expander, WritePeriodAndDutyCycle(16, 0.003f, 0.75f));
        service.WritePeriodAndDutyCycle(206, 0.003f, 0.75f);
        EXPECT_CALL(mcu, WriteFrequencyAndPulseWidth(6, 2500.0f, 0.0001f));
        service.WriteFrequencyAndPulseWidth(106, 2500.0f, 0.0001f);
        EXPECT_CALL(expander, WriteFrequencyAndDuty(16, 750.0f, 0.25f));
        service.WriteFrequencyAndDuty(206, 750.0f, 0.25f);
        EXPECT_EQ(lastAccess, PinAccess::Output);
        EXPECT_EQ(translations, 18U);
    }

    TEST(ServiceRouterTests, PwmDefaultsExecuteOnBackendWithoutTranslatingAgain)
    {
        StrictMock<MockPwmService> backend;
        unsigned translations = 0;
        PwmServiceRouter pwm([&](uint16_t pin, PinAccess access) -> PinRoute<IPwmService> {
            ++translations;
            EXPECT_EQ(access, PinAccess::Output);
            return {&backend, static_cast<uint16_t>(pin - 100)};
        });
        EXPECT_CALL(backend, ReadPeriodAndPulseWidth(6, _, _))
            .WillOnce(DoAll(SetArgReferee<1>(0.001f), SetArgReferee<2>(0.00025f)));
        EXPECT_CALL(backend, WritePeriodAndPulseWidth(6, 0.001f, 0.0005f));
        pwm.WriteDuty(106, 0.5f);
        EXPECT_EQ(translations, 1U);
    }

    TEST(ServiceRouterTests, NullAndUnmappedDigitalAndAnalogPinsHaveNoSideEffects)
    {
        StrictMock<MockDigitalService> backend;
        StrictMock<MockTimerService> timer;
        unsigned translations = 0;
        DigitalServiceRouter digital([&](uint16_t pin) -> PinRoute<IDigitalService> {
            ++translations;
            if (pin == 42) return {&backend, 0xFFFFU};
            return {};
        });
        digital.InitPin(0xFFFFU, Out);
        EXPECT_FALSE(digital.Read(0xFFFFU));
        digital.Write(0xFFFFU, true);
        digital.AttachInterrupt(0xFFFFU, timer, [](tick_t) {});
        digital.DetachInterrupt(0xFFFFU);
        EXPECT_EQ(translations, 0U);
        for (uint16_t pin : {uint16_t(41), uint16_t(42)})
        {
            digital.InitPin(pin, In);
            EXPECT_FALSE(digital.Read(pin));
            digital.Write(pin, true);
            digital.AttachInterrupt(pin, timer, [](tick_t) {});
            digital.DetachInterrupt(pin);
        }
        EXPECT_EQ(translations, 10U);

        AnalogServiceRouter analog([](uint16_t) -> PinRoute<IAnalogService> { return {}; });
        analog.InitPin(42);
        EXPECT_FLOAT_EQ(analog.Read(42), 0.0f);
        EXPECT_FLOAT_EQ(analog.Read(0xFFFFU), 0.0f);
    }

    TEST(ServiceRouterTests, UnmappedPwmReadsClearOutputsAndWritesHaveNoSideEffects)
    {
        StrictMock<OptimizedPwm> backend;
        unsigned translations = 0;
        PwmServiceRouter pwm([&](uint16_t) -> PinRoute<IPwmService> {
            ++translations;
            return {&backend, 0xFFFFU};
        });
        EXPECT_FLOAT_EQ(pwm.ReadPeriod(41), 0.0f);
        EXPECT_FLOAT_EQ(pwm.ReadFrequency(41), 0.0f);
        EXPECT_FLOAT_EQ(pwm.ReadPulseWidth(41), 0.0f);
        EXPECT_FLOAT_EQ(pwm.ReadDuty(41), 0.0f);
        const auto combinedReads = {&IPwmService::ReadPeriodAndPulseWidth,
            &IPwmService::ReadPeriodAndDutyCycle, &IPwmService::ReadFrequencyAndPulseWidth,
            &IPwmService::ReadFrequencyAndDuty};
        for (const auto read : combinedReads)
        {
            float first = 123.0f, second = 456.0f;
            (pwm.*read)(41, first, second);
            EXPECT_FLOAT_EQ(first, 0.0f);
            EXPECT_FLOAT_EQ(second, 0.0f);
        }
        pwm.InitInput(41, 2.0f);
        pwm.InitOutput(41, 0.001f, 0.00025f);
        pwm.WritePeriodAndPulseWidth(41, 0.001f, 0.00025f);
        pwm.WritePeriod(41, 0.001f);
        pwm.WriteFrequency(41, 1000.0f);
        pwm.WritePulseWidth(41, 0.00025f);
        pwm.WriteDuty(41, 0.25f);
        pwm.WritePeriodAndDutyCycle(41, 0.001f, 0.25f);
        pwm.WriteFrequencyAndPulseWidth(41, 1000.0f, 0.00025f);
        pwm.WriteFrequencyAndDuty(41, 1000.0f, 0.25f);
        EXPECT_EQ(translations, 18U);
        EXPECT_FLOAT_EQ(pwm.ReadDuty(0xFFFFU), 0.0f);
        pwm.WriteDuty(0xFFFFU, 0.25f);
        EXPECT_EQ(translations, 18U);
    }

    struct EmptyAnalogMapper
    {
        PinRoute<IAnalogService> operator()(uint16_t) const { return {}; }
    };

    TEST(ServiceRouterTests, EmptyMapperAddsNoObjectStorageOnThisTarget)
    {
        EXPECT_EQ(sizeof(AnalogServiceRouter<EmptyAnalogMapper>), sizeof(IAnalogService));
    }

    struct MoveOnlyMapper final
    {
        IAnalogService& backend;
        explicit MoveOnlyMapper(IAnalogService& service) : backend(service) {}
        MoveOnlyMapper(const MoveOnlyMapper&) = delete;
        MoveOnlyMapper(MoveOnlyMapper&&) = default;
        PinRoute<IAnalogService> operator()(uint16_t pin) { return {&backend, pin}; }
    };

    TEST(ServiceRouterTests, MapperCanBeFinalAndMoveOnly)
    {
        StrictMock<MockAnalogService> backend;
        AnalogServiceRouter analog{MoveOnlyMapper{backend}};
        EXPECT_CALL(backend, Read(6)).WillOnce(Return(1.5f));
        EXPECT_FLOAT_EQ(analog.Read(6), 1.5f);
    }
}
