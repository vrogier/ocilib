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

    TEST(TestTimestampCpp, SubstractResultAndClone_AreEnvironmentParented)
    {
        Environment& env = GetEnvironmentCpp();

        auto tmsp1 = Timestamp(env, Timestamp::NoTimeZone);
        auto tmsp2 = Timestamp(env, Timestamp::NoTimeZone);

        tmsp1.FromString(OCI_TEXT("1978-04-13 20:30:15.000000000"), OCI_STRING_FORMAT_TIMESTAMP);
        tmsp2.FromString(OCI_TEXT("1978-04-13 19:30:15.000000000"), OCI_STRING_FORMAT_TIMESTAMP);

        const auto diff = Timestamp::Substract(tmsp1, tmsp2, Interval::DaySecond);
        ASSERT_NE(nullptr, diff.GetParent());
        EXPECT_EQ(ocilib::core::HandleKind::Environment, diff.GetParent()->GetKind());

        const auto clone = diff.Clone();
        ASSERT_NE(nullptr, clone.GetParent());
        EXPECT_EQ(ocilib::core::HandleKind::Environment, clone.GetParent()->GetKind());
    }

    TEST(TestTimestampCpp, CloneOnPopulatedTimestamp_CopiesValueAndType)
    {
        Environment& env = GetEnvironmentCpp();

        auto tmsp = Timestamp(env, Timestamp::NoTimeZone);
        tmsp.FromString(OCI_TEXT("1978-04-13 20:30:15.000000000"), OCI_STRING_FORMAT_TIMESTAMP);

        const auto clone = tmsp.Clone();
        ASSERT_FALSE(clone.IsNull());
        EXPECT_EQ(Timestamp::NoTimeZone, clone.GetType());
        EXPECT_TRUE(tmsp == clone);
    }

    TEST(TestTimestampCpp, CloneThenModifyOriginal_CloneKeepsValue)
    {
        Environment& env = GetEnvironmentCpp();

        auto tmsp = Timestamp(env, Timestamp::NoTimeZone);
        tmsp.FromString(OCI_TEXT("1978-04-13 20:30:15.000000000"), OCI_STRING_FORMAT_TIMESTAMP);

        const auto clone = tmsp.Clone();
        ASSERT_FALSE(clone.IsNull());

        tmsp.FromString(OCI_TEXT("2000-01-01 00:00:00.000000000"), OCI_STRING_FORMAT_TIMESTAMP);
        EXPECT_TRUE(tmsp != clone);
    }

}