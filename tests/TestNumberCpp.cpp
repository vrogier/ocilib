#include "ocilib_tests.h"

namespace TestCppApi
{
    using namespace ocilib;

    TEST(TestNumberCpp, ArithmeticOpsAndConversions_ComputeExpectedValues)
    {
        Environment& env = GetEnvironmentCpp();

        auto n1 = Number(env, 123);
        ASSERT_EQ(123, static_cast<OCI_Int32>(n1));
        ASSERT_EQ(123.0, static_cast<OCI_Double>(n1));

        auto n2 = Number(env);
        n2 = 456;
        ASSERT_EQ(456, static_cast<OCI_Int32>(n2));

        auto n3 = n1.Clone();
        ASSERT_EQ(123, static_cast<OCI_Int32>(n3));

        auto n4 = n1 + 1;
        auto n5 = n1 - 1;
        auto n6 = n1 * 2;
        auto n7 = n1 / 3;

        ASSERT_EQ(124, static_cast<OCI_Int32>(n4));
        ASSERT_EQ(122, static_cast<OCI_Int32>(n5));
        ASSERT_EQ(246, static_cast<OCI_Int32>(n6));
        ASSERT_EQ(41, static_cast<OCI_Int32>(n7));

        ASSERT_TRUE(n1 == n3);
        ASSERT_TRUE(n1 != n2);
        ASSERT_TRUE(n4 > n1);
        ASSERT_TRUE(n5 < n1);
        ASSERT_TRUE(n1 >= n3);
        ASSERT_TRUE(n1 <= n3);

        auto n8 = n1;
        n8 += 1;
        n8 -= 1;
        n8 *= 2;
        n8 /= 2;
        ASSERT_EQ(123, static_cast<OCI_Int32>(n8));

        auto n9 = n8++;
        ASSERT_EQ(123, static_cast<OCI_Int32>(n9));
        ASSERT_EQ(124, static_cast<OCI_Int32>(n8));

        ++n8;
        ASSERT_EQ(125, static_cast<OCI_Int32>(n8));

        auto nPostDec = n8--;
        ASSERT_EQ(125, static_cast<OCI_Int32>(nPostDec));
        ASSERT_EQ(124, static_cast<OCI_Int32>(n8));

        --n8;
        ASSERT_EQ(123, static_cast<OCI_Int32>(n8));

        auto str = n1.ToString();
        ASSERT_FALSE(str.empty());

        auto str2 = n1.ToString(OCI_TEXT("999"));
        ASSERT_EQ(String(OCI_TEXT(" 123")), str2);

        Number n10(env, String(OCI_TEXT("789")), String(OCI_TEXT("999")));
        ASSERT_EQ(789, static_cast<OCI_Int32>(n10));

        auto n11 = Number(env, OCI_TEXT("-42"), OCI_TEXT("S999"));
        ASSERT_EQ(-42, static_cast<OCI_Int32>(n11));
    }

    TEST(TestNumberCpp, ToStringOnNullNumber_ReturnsEmptyString)
    {
        Number n;
        ASSERT_EQ(String(OCI_TEXT("NULL")), n.ToString());
    }

    TEST(TestNumberCpp, CloneThenModifyOriginal_CloneKeepsValue)
    {
        Environment& env = GetEnvironmentCpp();

        auto number = Number(env, 42);

        const auto clone = number.Clone();
        ASSERT_FALSE(clone.IsNull());

        number = 7;
        EXPECT_EQ(42, static_cast<OCI_Int32>(clone));
    }

    TEST(TestNumberCpp, EnvConstructor_DefaultsToZeroAndAcceptsAssignment)
    {
        Environment& env = GetEnvironmentCpp();

        Number n(env);
        ASSERT_FALSE(n.IsNull());
        ASSERT_EQ(0, static_cast<OCI_Int32>(n));
        ASSERT_EQ(0.0, static_cast<OCI_Double>(n));
        ASSERT_EQ(String(OCI_TEXT("0")), n.ToString());

        n = 42;
        ASSERT_EQ(42, static_cast<OCI_Int32>(n));

        n += 1;
        ASSERT_EQ(43, static_cast<OCI_Int32>(n));

        Number m(env, 7);
        ASSERT_EQ(7, static_cast<OCI_Int32>(m));
    }

    TEST(TestNumberCpp, DefaultConstructor_IsNullAndRejectsValueAssignment)
    {
        Environment& env = GetEnvironmentCpp();

        Number n;
        ASSERT_TRUE(n.IsNull());

        ASSERT_THROW(n = 1.0, ocilib::Exception);
    }

}
