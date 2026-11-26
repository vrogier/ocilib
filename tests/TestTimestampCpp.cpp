#include "ocilib_tests.h"
#include "../include/ocilib.h"

namespace TestCppApi
{
    using namespace ocilib;

    class TestTimestamp : public ::testing::TestWithParam<OCI_UInt32>{};

    static std::vector<OCI_UInt32> TimestampTypes{ OCI_TIMESTAMP, OCI_TIMESTAMP_TZ, OCI_TIMESTAMP_LTZ };

    TEST(TestTimestampCpp, ToStringOnNullTimestamp_ReturnsEmptyString)
    {
        Timestamp tmsp;
        ASSERT_EQ(String(OCI_TEXT("NULL")), tmsp.ToString());
    }

    TEST(TestTimestampCpp, Substract_ReturnsIntervalWithElapsedTime)
    {
        Environment& env = GetEnvironmentCpp();

        auto tmsp1 = Timestamp(env, Timestamp::NoTimeZone);
        auto tmsp2 = Timestamp(env, Timestamp::NoTimeZone);

        tmsp1.FromString(OCI_TEXT("1978-04-13 20:30:15.000000000"), OCI_STRING_FORMAT_TIMESTAMP);
        tmsp2.FromString(OCI_TEXT("1978-04-13 19:30:15.000000000"), OCI_STRING_FORMAT_TIMESTAMP);

        const auto diff = Timestamp::Substract(tmsp1, tmsp2, Interval::DaySecond);

        ASSERT_FALSE(diff.IsNull());
        ASSERT_EQ(Interval::DaySecond, diff.GetType());
        ASSERT_EQ(0, diff.GetDay());
        ASSERT_EQ(1, diff.GetHours());
        ASSERT_EQ(0, diff.GetMinutes());
        ASSERT_EQ(0, diff.GetSeconds());
    }
}