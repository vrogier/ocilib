#include "ocilib_tests.h"

namespace TestCppApi
{
    using namespace ocilib;

    TEST(TestIntervalCpp, ToStringOnNullInterval_ReturnsEmptyString)
    {
        Interval iv;
        ASSERT_EQ(String(OCI_TEXT("NULL")), iv.ToString());
    }

    TEST(TestIntervalCpp, CloneOnPopulatedInterval_CopiesValueAndType)
    {
        Environment& env = GetEnvironmentCpp();

        auto itv = Interval(env, Interval::DaySecond);
        itv.SetDaySecond(2, 3, 4, 5, 0);

        const auto clone = itv.Clone();
        ASSERT_FALSE(clone.IsNull());
        EXPECT_EQ(Interval::DaySecond, clone.GetType());
        EXPECT_TRUE(itv == clone);
    }

    TEST(TestIntervalCpp, CloneThenModifyOriginal_CloneKeepsValue)
    {
        Environment& env = GetEnvironmentCpp();

        auto itv = Interval(env, Interval::YearMonth);
        itv.SetYearMonth(1, 6);

        const auto clone = itv.Clone();
        ASSERT_FALSE(clone.IsNull());

        itv.SetYearMonth(5, 2);
        EXPECT_TRUE(itv != clone);
    }

}