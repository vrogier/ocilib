#include "ocilib_tests.h"

namespace TestCppApi
{
    using namespace ocilib;

    TEST(TestIntervalCpp, ToStringOnNullInterval_ReturnsEmptyString)
    {
        Interval iv;
        ASSERT_EQ(String(OCI_TEXT("NULL")), iv.ToString());
    }
}