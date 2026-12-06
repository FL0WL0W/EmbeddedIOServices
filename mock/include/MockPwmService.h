#include "IPwmService.h"

#ifndef MOCKPWMSERVICE_H
#define MOCKPWMSERVICE_H
namespace EmbeddedIOServices
{
    class MockPwmService : public IPwmService
    {
    public:
        MOCK_METHOD2(InitInput, void(pwmpin_t, float));
        MOCK_METHOD3(InitOutput, void(pwmpin_t, float, float));
        MOCK_METHOD3(ReadFrequencyAndPulseWidth, void(pwmpin_t, float&, float&));
        MOCK_METHOD3(WriteFrequencyAndPulseWidth, void(pwmpin_t, float, float));
    };
}
#endif
