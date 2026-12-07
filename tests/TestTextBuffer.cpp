#include "ocilib_tests.h"

#include <vector>

using namespace ocilib;

namespace TestCApi
{
    static OCI_Number* CreateNumber(OCI_Environment* env, const OCI_Char* value)
    {
        OCI_Number* number = OCI_NumberCreate(env);
        if (number && !OCI_NumberFromText(number, value, nullptr))
        {
            OCI_NumberFree(number);
            number = nullptr;
        }
        return number;
    }

    TEST(TestTextBuffer, SizeQuery)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto number = CreateNumber(env, OCI_TEXT("12345"));
        ASSERT_NE(nullptr, number);

        OCI_Size length = 0;
        ASSERT_TRUE(OCI_NumberToText(number, nullptr, nullptr, &length));
        ASSERT_EQ(5u, length);

        ASSERT_TRUE(OCI_NumberFree(number));
    }

    TEST(TestTextBuffer, ExactCapacity)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto number = CreateNumber(env, OCI_TEXT("12345"));
        ASSERT_NE(nullptr, number);

        OCI_Char buffer[6];
        OCI_Size length = 6;
        ASSERT_TRUE(OCI_NumberToText(number, nullptr, buffer, &length));
        ASSERT_EQ(5u, length);
        ASSERT_EQ(ostring(OCI_TEXT("12345")), ostring(buffer));

        ASSERT_TRUE(OCI_NumberFree(number));
    }

    TEST(TestTextBuffer, BufferTooSmall)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto number = CreateNumber(env, OCI_TEXT("12345"));
        ASSERT_NE(nullptr, number);

        OCI_Char buffer[5] = OCI_TEXT("xxxx");
        OCI_Size length = 5;
        ASSERT_FALSE(OCI_NumberToText(number, nullptr, buffer, &length));
        ASSERT_EQ(5u, length);
        ASSERT_EQ(0, buffer[0]);

        auto err = OCI_GetLastError();
        ASSERT_NE(nullptr, err);
        ASSERT_EQ(OCI_ERR_CAT_LIB, OCI_ErrorGetCategory(err));
        ASSERT_EQ(OCI_ERR_BUFFER_TOO_SMALL, OCI_ErrorGetCode(err));

        ASSERT_TRUE(OCI_NumberFree(number));
    }

    TEST(TestTextBuffer, SizeQueryThenFill)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto date = OCI_DateCreate(env);
        ASSERT_NE(nullptr, date);
        ASSERT_TRUE(OCI_DateFromText(date, OCI_TEXT("2026-12-05"), OCI_TEXT("YYYY-MM-DD")));

        OCI_Size length = 0;
        ASSERT_TRUE(OCI_DateToText(date, OCI_TEXT("YYYY-MM-DD"), nullptr, &length));
        ASSERT_EQ(10u, length);

        std::vector<OCI_Char> buffer(length + 1);
        length = static_cast<OCI_Size>(buffer.size());
        ASSERT_TRUE(OCI_DateToText(date, OCI_TEXT("YYYY-MM-DD"), buffer.data(), &length));
        ASSERT_EQ(10u, length);
        ASSERT_EQ(ostring(OCI_TEXT("2026-12-05")), ostring(buffer.data()));

        ASSERT_TRUE(OCI_DateFree(date));
    }

    TEST(TestTextBuffer, NullLength)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto number = CreateNumber(env, OCI_TEXT("1"));
        ASSERT_NE(nullptr, number);

        OCI_Char buffer[8];
        ASSERT_FALSE(OCI_NumberToText(number, nullptr, buffer, nullptr));

        auto err = OCI_GetLastError();
        ASSERT_NE(nullptr, err);
        ASSERT_EQ(OCI_ERR_NULL_POINTER, OCI_ErrorGetCode(err));

        ASSERT_TRUE(OCI_NumberFree(number));
    }
}

namespace TestCppApi
{
    TEST(TestTextBufferCpp, NumberToString_ReturnsFullText)
    {
        Environment& env = GetEnvironmentCpp();

        Number number(env, OCI_TEXT("123456789"));
        ASSERT_EQ(ostring(OCI_TEXT("123456789")), number.ToString());
    }
}
