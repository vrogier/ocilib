#include "ocilib_tests.h"
#include "NullArgs.h"

namespace TestCApi
{
    template<typename T, OCI_Int32 C>
    void SetAndGetValue(T value)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto number = OCI_NumberCreate(env);
        T value_in = value, value_out{};

        ASSERT_TRUE(OCI_NumberSetValue(number, C, &value_in));
        ASSERT_TRUE(OCI_NumberGetValue(number, C, &value_out));
        ASSERT_EQ(value_in, value_out);

        ASSERT_TRUE(OCI_NumberFree(number));

    }

    template<typename T, OCI_Int32 C, typename F>
    void NumberOperation(T value1, T value2, T expected, F func)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto number = OCI_NumberCreate(env);
        T value{};

        ASSERT_TRUE(OCI_NumberSetValue(number, C, &value1));
        ASSERT_TRUE(func(number, C, &value2));
        ASSERT_TRUE(OCI_NumberGetValue(number, C, &value));
        ASSERT_EQ(expected, value);

        ASSERT_TRUE(OCI_NumberFree(number));

    }


    template<typename T, OCI_Int32 C>
    void AddValue(T value1, T value2, T expected)
    {
        NumberOperation<T, C, decltype(OCI_NumberAdd)>(value1, value2, expected, OCI_NumberAdd);
    }

    template<typename T, OCI_Int32 C>
    void SubValue(T value1, T value2, T expected)
    {
        NumberOperation<T, C, decltype(OCI_NumberSub)>(value1, value2, expected, OCI_NumberSub);
    }

    template<typename T, OCI_Int32 C>
    void MultiplyValue(T value1, T value2, T expected)
    {
        NumberOperation<T, C, decltype(OCI_NumberMultiply)>(value1, value2, expected, OCI_NumberMultiply);
    }

    template<typename T, OCI_Int32 C>
    void DivideValue(T value1, T value2, T expected)
    {
        NumberOperation<T, C, decltype(OCI_NumberDivide)>(value1, value2, expected, OCI_NumberDivide);
    }

    TEST(TestNumber, Create_ReturnsFreeableNumber)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto number = OCI_NumberCreate(env);
        ASSERT_TRUE(nullptr != number);
        ASSERT_TRUE(OCI_NumberFree(number));

    }

    TEST(TestNumber, ArrayCreate_ReturnsArrayOfNumbers)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto numbers = OCI_NumberArrayCreate(env, ARRAY_SIZE);
        ASSERT_TRUE(nullptr != numbers);

        for (OCI_Int32 i = 0; i < ARRAY_SIZE; i++)
        {
            ASSERT_TRUE(nullptr != numbers[i]);
        }
        ASSERT_TRUE(OCI_NumberArrayFree(numbers));

    }

    TEST(TestNumber, SetThenGetValueWithUnsignedShort_RoundTripsValue)
    {
        SetAndGetValue<OCI_UInt16, OCI_NUM_UINT16>(13);
    }

    TEST(TestNumber, SetThenGetValueWithSignedShort_RoundTripsValue)
    {
        SetAndGetValue<OCI_Int16, OCI_NUM_INT16>(-13);
    }

    TEST(TestNumber, SetThenGetValueWithUnsignedInt_RoundTripsValue)
    {
        SetAndGetValue<OCI_UInt32, OCI_NUM_UINT32>(99123456);
    }

    TEST(TestNumber, SetThenGetValueWithSignedInt_RoundTripsValue)
    {
        SetAndGetValue<OCI_Int32, OCI_NUM_INT32>(-99123456);
    }

    TEST(TestNumber, SetThenGetValueWithUnsignedBigInt_RoundTripsValue)
    {
        SetAndGetValue<OCI_UInt64, OCI_NUM_UINT64>(81234123412341234);
    }

    TEST(TestNumber, SetThenGetValueWithSignedBigInt_RoundTripsValue)
    {
        SetAndGetValue<OCI_Int64, OCI_NUM_INT64>(-34123412341234);
    }

    TEST(TestNumber, SetThenGetValueWithFloat_RoundTripsValue)
    {
        SetAndGetValue<OCI_Float, OCI_NUM_FLOAT>(3.14f);
    }

    TEST(TestNumber, SetThenGetValueWithDouble_RoundTripsValue)
    {
        SetAndGetValue<OCI_Double, OCI_NUM_DOUBLE>(3.14);
    }

    TEST(TestNumber, SetThenGetValueWithNumberContent_RoundTripsValue)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto number1 = OCI_NumberCreate(env);
        const auto number2 = OCI_NumberCreate(env);
        OCI_Int32 value_in = 13, value_out = 0;

        ASSERT_TRUE(OCI_NumberSetValue(number1, OCI_NUM_INT32, &value_in));
        ASSERT_TRUE(OCI_NumberSetValue(number2, OCI_NUM_NUMBER, OCI_NumberGetContent(number1)));
        ASSERT_TRUE(OCI_NumberGetValue(number2, OCI_NUM_INT32, &value_out));
        ASSERT_EQ(value_in, value_out);

        ASSERT_TRUE(OCI_NumberFree(number1));
        ASSERT_TRUE(OCI_NumberFree(number2));

    }

    TEST(TestNumber, SetContentFromOtherNumber_CopiesValue)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto number1 = OCI_NumberCreate(env);
        const auto number2 = OCI_NumberCreate(env);
        OCI_Int32 value_in = 13, value_out = 0;

        ASSERT_TRUE(OCI_NumberSetValue(number1, OCI_NUM_INT32, &value_in));
        ASSERT_TRUE(OCI_NumberSetContent(number2, OCI_NumberGetContent(number1)));
        ASSERT_TRUE(OCI_NumberGetValue(number2, OCI_NUM_INT32, &value_out));
        ASSERT_EQ(value_in, value_out);

        ASSERT_TRUE(OCI_NumberFree(number1));
        ASSERT_TRUE(OCI_NumberFree(number2));

    }

    TEST(TestNumber, AssignFromOtherNumber_CopiesValue)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto number1 = OCI_NumberCreate(env);
        const auto number2 = OCI_NumberCreate(env);
        OCI_Int32 value_in = 13, value_out = 0;

        ASSERT_TRUE(OCI_NumberSetValue(number1, OCI_NUM_INT32, &value_in));
        ASSERT_TRUE(OCI_NumberCopy(number2, number1));
        ASSERT_TRUE(OCI_NumberGetValue(number2, OCI_NUM_INT32, &value_out));
        ASSERT_EQ(value_in, value_out);

        ASSERT_TRUE(OCI_NumberFree(number1));
        ASSERT_TRUE(OCI_NumberFree(number2));

    }

    TEST(TestNumber, FromTextWithDefaultFormat_ParsesInteger)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto number = OCI_NumberCreate(env);
        OCI_Int32 value_test = 123456789, value_out = 0;

        ASSERT_TRUE(OCI_NumberFromText(number, OCI_TEXT("123456789"), OCI_STRING_FORMAT_NUM));
        ASSERT_TRUE(OCI_NumberGetValue(number, OCI_NUM_INT32, &value_out));

        ASSERT_EQ(value_test, value_out);

        ASSERT_TRUE(OCI_NumberFree(number));

    }

    TEST(TestNumber, ToTextWithDefaultFormat_FormatsInteger)
    {
        OCI_Char buffer[OCI_SIZE_BUFFER] = OCI_TEXT("");
        OCI_Int32 value_test = 123456789;

        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto number = OCI_NumberCreate(env);

        ASSERT_TRUE(OCI_NumberSetValue(number, OCI_NUM_INT32, &value_test));
        ASSERT_TRUE(OCI_NumberToText(number, OCI_STRING_FORMAT_NUM, buffer, TextCapacity(512)));

        ASSERT_EQ(String(OCI_TEXT("123456789")), String(buffer));

        ASSERT_TRUE(OCI_NumberFree(number));

    }

    TEST(TestNumber, ToTextWithNullFormat_UsesDefaultFormat)
    {
        OCI_Char buffer[OCI_SIZE_BUFFER] = {};
        OCI_Int32 value_test = 123456789;

        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto number = OCI_NumberCreate(env);

        ASSERT_TRUE(OCI_NumberSetValue(number, OCI_NUM_INT32, &value_test));
        ASSERT_TRUE(OCI_NumberToText(number, nullptr, buffer, TextCapacity(512)));

        ASSERT_EQ(String(OCI_TEXT("123456789")), String(buffer));

        ASSERT_TRUE(OCI_NumberFree(number));

    }

    TEST(TestNumber, FromTextWithNullFormat_ParsesInteger)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto number = OCI_NumberCreate(env);

        ASSERT_TRUE(OCI_NumberFromText(number, OCI_TEXT("123456789"), nullptr));

        OCI_Int32 value_out = 0;
        ASSERT_TRUE(OCI_NumberGetValue(number, OCI_NUM_INT32, &value_out));
        ASSERT_EQ(123456789, value_out);

        ASSERT_TRUE(OCI_NumberFree(number));

    }

    TEST(TestNumber, AddValueWithUnsignedShort_ComputesSum)
    {
        AddValue<OCI_UInt16, OCI_NUM_UINT16>(13, 14, 27);
    }

    TEST(TestNumber, AddValueWithSignedShort_ComputesSum)
    {
        AddValue<OCI_Int16, OCI_NUM_INT16>(-13, 4, -9);
    }

    TEST(TestNumber, AddValueWithUnsignedInt_ComputesSum)
    {
        AddValue<OCI_UInt32, OCI_NUM_UINT32>(1876543210, 1876543210, 3753086420);
    }

    TEST(TestNumber, AddValueWithSignedInt_ComputesSum)
    {
        AddValue<OCI_Int32, OCI_NUM_INT32>(-938271605, 1876543210, 938271605);
    }

    TEST(TestNumber, AddValueWithUnsignedBigInt_ComputesSum)
    {
        AddValue<OCI_UInt64, OCI_NUM_UINT64>(18765432100, 18765432100, 37530864200);
    }

    TEST(TestNumber, AddValueWithSignedBigInt_ComputesSum)
    {
        AddValue<OCI_Int64, OCI_NUM_INT64>(-18765432100, 37530864200, 18765432100);
    }

    TEST(TestNumber, AddValueWithFloat_ComputesSum)
    {
        AddValue<OCI_Float, OCI_NUM_FLOAT>(3.14f, 6.28f, 9.42f);
    }

    TEST(TestNumber, AddValueWithDouble_ComputesSum)
    {
        AddValue<OCI_Double, OCI_NUM_DOUBLE>(3.14, 6.28, 9.42);
    }

    TEST(TestNumber, AddValueWithNumberContent_ComputesSum)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto number1 = OCI_NumberCreate(env);
        const auto number2 = OCI_NumberCreate(env);
        OCI_Int32 value_in_1 = 13, value_in_2 = 15, value_out = 0;

        ASSERT_TRUE(OCI_NumberSetValue(number1, OCI_NUM_INT32, &value_in_1));
        ASSERT_TRUE(OCI_NumberSetValue(number2, OCI_NUM_INT32, &value_in_2));
        ASSERT_TRUE(OCI_NumberAdd(number1, OCI_NUM_NUMBER, OCI_NumberGetContent(number2)));
        ASSERT_TRUE(OCI_NumberGetValue(number1, OCI_NUM_INT32, &value_out));
        ASSERT_EQ(28, value_out);

        ASSERT_TRUE(OCI_NumberFree(number1));
        ASSERT_TRUE(OCI_NumberFree(number2));

    }

    TEST(TestNumber, SubValueWithUnsignedShort_ComputesDifference)
    {
        SubValue<OCI_UInt16, OCI_NUM_UINT16>(14, 13, 1);
    }

    TEST(TestNumber, SubValueWithSignedShort_ComputesDifference)
    {
        SubValue<OCI_Int16, OCI_NUM_INT16>(-13, 4, -17);
    }

    TEST(TestNumber, SubValueWithUnsignedInt_ComputesDifference)
    {
        SubValue<OCI_UInt32, OCI_NUM_UINT32>(3753086420, 1876543210, 1876543210);
    }

    TEST(TestNumber, SubValueWithSignedInt_ComputesDifference)
    {
        SubValue<OCI_Int32, OCI_NUM_INT32>(-938271605, 938271605, -1876543210);
    }

    TEST(TestNumber, SubValueWithUnsignedBigInt_ComputesDifference)
    {
        SubValue<OCI_UInt64, OCI_NUM_UINT64>(37530864200, 18765432100, 18765432100);
    }

    TEST(TestNumber, SubValueWithSignedBigInt_ComputesDifference)
    {
        SubValue<OCI_Int64, OCI_NUM_INT64>(-18765432100, 18765432100, -37530864200);
    }

    TEST(TestNumber, SubValueWithFloat_ComputesDifference)
    {
        SubValue<OCI_Float, OCI_NUM_FLOAT>(9.42f, 3.14f, 6.28f);
    }

    TEST(TestNumber, SubValueWithDouble_ComputesDifference)
    {
        SubValue<OCI_Double, OCI_NUM_DOUBLE>(9.42, 3.14, 6.28);
    }

    TEST(TestNumber, SubValueWithNumberContent_ComputesDifference)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto number1 = OCI_NumberCreate(env);
        const auto number2 = OCI_NumberCreate(env);
        OCI_Int32 value_in_1 = 13, value_in_2 = 15, value_out = 0;

        ASSERT_TRUE(OCI_NumberSetValue(number1, OCI_NUM_INT32, &value_in_1));
        ASSERT_TRUE(OCI_NumberSetValue(number2, OCI_NUM_INT32, &value_in_2));
        ASSERT_TRUE(OCI_NumberSub(number1, OCI_NUM_NUMBER, OCI_NumberGetContent(number2)));
        ASSERT_TRUE(OCI_NumberGetValue(number1, OCI_NUM_INT32, &value_out));
        ASSERT_EQ(-2, value_out);

        ASSERT_TRUE(OCI_NumberFree(number1));
        ASSERT_TRUE(OCI_NumberFree(number2));

    }

    TEST(TestNumber, MultiplyValueWithUnsignedShort_ComputesProduct)
    {
        MultiplyValue<OCI_UInt16, OCI_NUM_UINT16>(13, 2, 26);
    }

    TEST(TestNumber, MultiplyValueWithSignedShort_ComputesProduct)
    {
        MultiplyValue<OCI_Int16, OCI_NUM_INT16>(-13, 2, -26);
    }

    TEST(TestNumber, MultiplyValueWithUnsignedInt_ComputesProduct)
    {
        MultiplyValue<OCI_UInt32, OCI_NUM_UINT32>(1876543210, 2, 3753086420);
    }

    TEST(TestNumber, MultiplyValueWithSignedInt_ComputesProduct)
    {
        MultiplyValue<OCI_Int32, OCI_NUM_INT32>(-938271605, 2, -1876543210);
    }

    TEST(TestNumber, MultiplyValueWithUnsignedBigInt_ComputesProduct)
    {
        MultiplyValue<OCI_UInt64, OCI_NUM_UINT64>(18765432100, 2, 37530864200);
    }

    TEST(TestNumber, MultiplyValueWithSignedBigInt_ComputesProduct)
    {
        MultiplyValue<OCI_Int64, OCI_NUM_INT64>(-18765432100, 2, -37530864200);
    }

    TEST(TestNumber, MultiplyValueWithFloat_ComputesProduct)
    {
        MultiplyValue<OCI_Float, OCI_NUM_FLOAT>(3.14f, 2.0f, 6.28f);
    }

    TEST(TestNumber, MultiplyValueWithDouble_ComputesProduct)
    {
        MultiplyValue<OCI_Double, OCI_NUM_DOUBLE>(3.14, 2.0, 6.28);
    }

    TEST(TestNumber, MultiplyValueWithNumberContent_ComputesProduct)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto number1 = OCI_NumberCreate(env);
        const auto number2 = OCI_NumberCreate(env);
        OCI_Int32 value_in_1 = 13, value_in_2 = 2, value_out = 0;

        ASSERT_TRUE(OCI_NumberSetValue(number1, OCI_NUM_INT32, &value_in_1));
        ASSERT_TRUE(OCI_NumberSetValue(number2, OCI_NUM_INT32, &value_in_2));
        ASSERT_TRUE(OCI_NumberMultiply(number1, OCI_NUM_NUMBER, OCI_NumberGetContent(number2)));
        ASSERT_TRUE(OCI_NumberGetValue(number1, OCI_NUM_INT32, &value_out));
        ASSERT_EQ(26, value_out);

        ASSERT_TRUE(OCI_NumberFree(number1));
        ASSERT_TRUE(OCI_NumberFree(number2));

    }

    TEST(TestNumber, DivideValueWithUnsignedShort_ComputesQuotient)
    {
        DivideValue<OCI_UInt16, OCI_NUM_UINT16>(26, 2, 13);
    }

    TEST(TestNumber, DivideValueWithSignedShort_ComputesQuotient)
    {
        DivideValue<OCI_Int16, OCI_NUM_INT16>(-26, 2, -13);
    }

    TEST(TestNumber, DivideValueWithUnsignedInt_ComputesQuotient)
    {
        DivideValue<OCI_UInt32, OCI_NUM_UINT32>(3753086420, 2, 1876543210);
    }

    TEST(TestNumber, DivideValueWithSignedInt_ComputesQuotient)
    {
        DivideValue<OCI_Int32, OCI_NUM_INT32>(-1876543210, 2, -938271605);
    }

    TEST(TestNumber, DivideValueWithUnsignedBigInt_ComputesQuotient)
    {
        DivideValue<OCI_UInt64, OCI_NUM_UINT64>(37530864200, 2, 18765432100);
    }

    TEST(TestNumber, DivideValueWithSignedBigInt_ComputesQuotient)
    {
        DivideValue<OCI_Int64, OCI_NUM_INT64>(-37530864200, 2, -18765432100);
    }

    TEST(TestNumber, DivideValueWithFloat_ComputesQuotient)
    {
        DivideValue<OCI_Float, OCI_NUM_FLOAT>(6.28f, 2.0f, 3.14f);
    }

    TEST(TestNumber, DivideValueWithDouble_ComputesQuotient)
    {
        DivideValue<OCI_Double, OCI_NUM_DOUBLE>(6.28, 2.0, 3.14);
    }

    TEST(TestNumber, DivideValueWithNumberContent_ComputesQuotient)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto number1 = OCI_NumberCreate(env);
        const auto number2 = OCI_NumberCreate(env);
        OCI_Int32 value_in_1 = 13, value_in_2 = 2;
        OCI_Float value_out = 0;

        ASSERT_TRUE(OCI_NumberSetValue(number1, OCI_NUM_INT32, &value_in_1));
        ASSERT_TRUE(OCI_NumberSetValue(number2, OCI_NUM_INT32, &value_in_2));
        ASSERT_TRUE(OCI_NumberDivide(number1, OCI_NUM_NUMBER, OCI_NumberGetContent(number2)));
        ASSERT_TRUE(OCI_NumberGetValue(number1, OCI_NUM_FLOAT, &value_out));
        ASSERT_EQ(6.5f, value_out);

        ASSERT_TRUE(OCI_NumberFree(number1));
        ASSERT_TRUE(OCI_NumberFree(number2));

    }

    TEST(TestNumber, FromTextWithPositiveInfinity_RoundTripsText)
    {
        OCI_Char buffer[OCI_SIZE_BUFFER] = OCI_TEXT("");

        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto number = OCI_NumberCreate(env);

        ASSERT_TRUE(OCI_NumberFromText(number, OCI_TEXT("~"), OCI_STRING_FORMAT_NUM));
        ASSERT_TRUE(OCI_NumberToText(number, OCI_STRING_FORMAT_NUM, buffer, TextCapacity(512)));

        ASSERT_EQ(String(OCI_TEXT("~")), String(buffer));

        ASSERT_TRUE(OCI_NumberFree(number));

    }

    TEST(TestNumber, FromTextWithNegativeInfinity_RoundTripsText)
    {
        OCI_Char buffer[OCI_SIZE_BUFFER] = OCI_TEXT("");

        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto number = OCI_NumberCreate(env);

        ASSERT_TRUE(OCI_NumberFromText(number, OCI_TEXT("-~"), OCI_STRING_FORMAT_NUM));
        ASSERT_TRUE(OCI_NumberToText(number, OCI_STRING_FORMAT_NUM, buffer, TextCapacity(512)));

        ASSERT_EQ(String(OCI_TEXT("-~")), String(buffer));

        ASSERT_TRUE(OCI_NumberFree(number));

    }

    TEST(TestNumber, ToFromTextWithFormatString_AppliesNumericFormat)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto con = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, con);

        ASSERT_TRUE(OCI_EnvironmentSetFormat(env, OCI_FMT_NUMERIC, OCI_TEXT("999999")));
        const OCI_Char* fmt = OCI_EnvironmentGetFormat(env, OCI_FMT_NUMERIC);
        ASSERT_NE(nullptr, fmt);
        ASSERT_EQ(String(OCI_TEXT("999999")), String(fmt));

        auto num = OCI_NumberCreate(env);
        ASSERT_NE(nullptr, num);

        OCI_Int32 value = 12345;
        ASSERT_TRUE(OCI_NumberSetValue(num, OCI_NUM_INT32, &value));

        OCI_Char buffer[64];
        ASSERT_TRUE(OCI_NumberToText(num, OCI_TEXT("999999"), buffer, TextCapacity(64)));
        const OCI_Char* trimmed = buffer;
        while (*trimmed == OCI_TEXT(' ')) ++trimmed;
        ASSERT_EQ(String(OCI_TEXT("12345")), String(trimmed));

        ASSERT_TRUE(OCI_NumberFromText(num, OCI_TEXT("42"), OCI_TEXT("99")));
        ASSERT_TRUE(OCI_NumberToText(num, OCI_TEXT("999"), buffer, TextCapacity(64)));
        trimmed = buffer;
        while (*trimmed == OCI_TEXT(' ')) ++trimmed;
        ASSERT_EQ(String(OCI_TEXT("42")), String(trimmed));

        ASSERT_TRUE(OCI_NumberFree(num));
        ASSERT_TRUE(OCI_ConnectionFree(con));

    }

    /* --- resultset getters converting non-native column types --- */

    class TestNumberCvt : public ::testing::Test
    {
    protected:

        static void SetUpTestCase()
        {
            ExecDML(OCI_TEXT("create table testnumcvt (n number, bf binary_float, bd binary_double, t varchar2(30))"));
            ExecDML(OCI_TEXT("insert into testnumcvt values (42, 2.5, 7.25, '17')"));
        }

        static void TearDownTestCase()
        {
            ExecDML(OCI_TEXT("drop table testnumcvt"));
        }

        void SetUp() override
        {
            const auto env = GetEnvironment(nullptr);
            ASSERT_NE(nullptr, env);

            conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
            ASSERT_NE(nullptr, conn);

            stmt = OCI_StatementCreate(conn);
            ASSERT_NE(nullptr, stmt);

            ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("select n, bf, bd, t from testnumcvt")));

            rs = OCI_StatementGetResultset(stmt);
            ASSERT_NE(nullptr, rs);
            ASSERT_TRUE(OCI_ResultsetFetchNext(rs));
        }

        void TearDown() override
        {
            OCI_StatementFree(stmt);
            OCI_ConnectionFree(conn);
        }

        OCI_Connection* conn{ nullptr };
        OCI_Statement*  stmt{ nullptr };
        OCI_Resultset*  rs{ nullptr };
    };

    TEST_F(TestNumberCvt, GetIntOnNumberColumn_Converts)
    {
        ASSERT_EQ(42, OCI_ResultsetGetInt32(rs, 0));
    }

    TEST_F(TestNumberCvt, GetShortOnNumberColumn_Converts)
    {
        ASSERT_EQ(42, OCI_ResultsetGetInt16(rs, 0));
    }

    TEST_F(TestNumberCvt, GetBigIntOnNumberColumn_Converts)
    {
        ASSERT_EQ(42, OCI_ResultsetGetInt64(rs, 0));
    }

    TEST_F(TestNumberCvt, GetDoubleOnNumberColumn_Converts)
    {
        ASSERT_NEAR(42.0, OCI_ResultsetGetDouble(rs, 0), 0.001);
    }

    TEST_F(TestNumberCvt, GetFloatOnNumberColumn_Converts)
    {
        ASSERT_NEAR(42.0f, OCI_ResultsetGetFloat(rs, 0), 0.001f);
    }

    TEST_F(TestNumberCvt, GetDoubleOnBinaryFloatColumn_Converts)
    {
        ASSERT_NEAR(2.5, OCI_ResultsetGetDouble(rs, 1), 0.001);
    }

    TEST_F(TestNumberCvt, GetIntOnBinaryFloatColumn_Converts)
    {
        ASSERT_EQ(2, OCI_ResultsetGetInt32(rs, 1));
    }

    TEST_F(TestNumberCvt, GetFloatOnBinaryDoubleColumn_Converts)
    {
        ASSERT_NEAR(7.25f, OCI_ResultsetGetFloat(rs, 2), 0.001f);
    }

    TEST_F(TestNumberCvt, GetIntOnBinaryDoubleColumn_Converts)
    {
        ASSERT_EQ(7, OCI_ResultsetGetInt32(rs, 2));
    }

    TEST_F(TestNumberCvt, GetShortOnVarcharColumn_Converts)
    {
        /* VARCHAR2 column parsed to binary numeric types */

        ASSERT_EQ(17, OCI_ResultsetGetInt16(rs, 3));
    }

    TEST_F(TestNumberCvt, GetIntOnVarcharColumn_Converts)
    {
        ASSERT_EQ(17, OCI_ResultsetGetInt32(rs, 3));
    }

    TEST_F(TestNumberCvt, GetBigIntOnVarcharColumn_Converts)
    {
        ASSERT_EQ(17, OCI_ResultsetGetInt64(rs, 3));
    }

    TEST_F(TestNumberCvt, GetDoubleOnVarcharColumn_Converts)
    {
        ASSERT_NEAR(17.0, OCI_ResultsetGetDouble(rs, 3), 0.001);
    }

    TEST_F(TestNumberCvt, GetFloatOnVarcharColumn_Converts)
    {
        ASSERT_NEAR(17.0f, OCI_ResultsetGetFloat(rs, 3), 0.001f);
    }

    /* --- public-API coverage of the dropped OcilibNumber* internals:
       OCI_NumberToText / OCI_NumberFromText / OCI_NumberGetContent /
       OCI_NumberSetValue / OCI_NumberGetValue / OCI_NumberAdd exercise
       OcilibNumberToText / OcilibNumberFromText / OcilibNumberTranslate /
       OcilibNumberGetContent --- */

    TEST(TestNumber, ToTextThenFromText_RoundTripsValue)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto num = OCI_NumberCreate(env);
        ASSERT_NE(nullptr, num);

        int32_t val = 42;
        ASSERT_TRUE(OCI_NumberSetValue(num, OCI_NUM_INT32, &val));

        /* OcilibNumberToText / OcilibNumberGetContent via public text roundtrip */
        OCI_Char buf[64] = { 0 };
        ASSERT_TRUE(OCI_NumberToText(num, OCI_TEXT("999"), buf, TextCapacity((OCI_Int32)(sizeof(buf) / sizeof(OCI_Char)))));
        ASSERT_NE(0u, (OCI_UInt32)ostrlen(buf));

        const auto num2 = OCI_NumberCreate(env);
        ASSERT_NE(nullptr, num2);
        ASSERT_TRUE(OCI_NumberFromText(num2, OCI_TEXT("42"), nullptr));
        ASSERT_NE(nullptr, OCI_NumberGetContent(num2));

        int32_t val2 = 0;
        ASSERT_TRUE(OCI_NumberGetValue(num2, OCI_NUM_INT32, &val2));
        ASSERT_EQ(42, val2);

        ASSERT_TRUE(OCI_NumberFree(num));
        ASSERT_TRUE(OCI_NumberFree(num2));
    }

    TEST(TestNumber, AddValueToStoredNumber_UpdatesStoredValue)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto num = OCI_NumberCreate(env);
        ASSERT_NE(nullptr, num);

        int32_t v = 10;
        ASSERT_TRUE(OCI_NumberSetValue(num, OCI_NUM_INT32, &v));
        int32_t out = 0;
        ASSERT_TRUE(OCI_NumberGetValue(num, OCI_NUM_INT32, &out));
        ASSERT_EQ(10, out);

        /* OcilibNumberAdd via OCI_NumberAdd */
        int32_t addend = 5;
        ASSERT_TRUE(OCI_NumberAdd(num, OCI_NUM_INT32, &addend));
        ASSERT_TRUE(OCI_NumberGetValue(num, OCI_NUM_INT32, &out));
        ASSERT_EQ(15, out);

        ASSERT_TRUE(OCI_NumberFree(num));
    }

    TEST(TestNumber, ApisCalledWithNullNumber_ReturnFailure)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        int32_t v = 0;
        ASSERT_FALSE(OCI_NumberFree(nullptr));
        ASSERT_FALSE(OCI_NumberCopy(nullptr, nullptr));
        ASSERT_FALSE(OCI_NumberToText(nullptr, nullptr, nullptr, TextCapacity(0)));
        ASSERT_FALSE(OCI_NumberFromText(nullptr, nullptr, nullptr));
        ASSERT_EQ(nullptr, OCI_NumberGetContent(nullptr));
        ASSERT_FALSE(OCI_NumberSetContent(nullptr, nullptr));
        ASSERT_FALSE(OCI_NumberSetValue(nullptr, OCI_NUM_INT32, &v));
        ASSERT_FALSE(OCI_NumberGetValue(nullptr, OCI_NUM_INT32, &v));
        ASSERT_FALSE(OCI_NumberAdd(nullptr, OCI_NUM_INT32, &v));
    }


    TEST(TestNumber, CloneOnPopulatedNumber_CopiesValue)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto number = OCI_NumberCreate(env);
        OCI_Int32 value = 42;
        ASSERT_TRUE(OCI_NumberSetValue(number, OCI_NUM_INT32, &value));

        const auto clone = OCI_NumberClone(number);
        ASSERT_NE(nullptr, clone);
        EXPECT_EQ(0, OCI_NumberCompare(number, clone));

        ASSERT_TRUE(OCI_NumberFree(clone));
        ASSERT_TRUE(OCI_NumberFree(number));

    }

    TEST(TestNumber, CloneThenModifyOriginal_CloneKeepsValue)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto number = OCI_NumberCreate(env);
        OCI_Int32 value = 42;
        ASSERT_TRUE(OCI_NumberSetValue(number, OCI_NUM_INT32, &value));

        const auto clone = OCI_NumberClone(number);
        ASSERT_NE(nullptr, clone);

        value = 7;
        ASSERT_TRUE(OCI_NumberSetValue(number, OCI_NUM_INT32, &value));
        EXPECT_LT(OCI_NumberCompare(number, clone), 0);

        ASSERT_TRUE(OCI_NumberFree(clone));
        ASSERT_TRUE(OCI_NumberFree(number));

    }

    class TestNumberNullArgs : public ::testing::TestWithParam<NullArgCase> {};

    TEST_P(TestNumberNullArgs, CalledWithNullHandle_ReturnsFailure)
    {
        RunNullArgCase(GetParam());
    }

    INSTANTIATE_TEST_CASE_P(NullArgs, TestNumberNullArgs,
        ::testing::ValuesIn(NullArgCases
        {
            { "NumberAdd", [] { return !OCI_NumberAdd(nullptr, 1, NullArgBuffer()); } },
            { "NumberArrayCreate", [] { return nullptr == OCI_NumberArrayCreate(nullptr, 1); } },
            { "NumberArrayFree", [] { return !OCI_NumberArrayFree(nullptr); } },
            { "NumberAssign", [] { return !OCI_NumberCopy(nullptr, nullptr); } },
            { "NumberCompare", [] { return -1 == OCI_NumberCompare(nullptr, nullptr); } },
            { "NumberClone", [] { return nullptr == OCI_NumberClone(nullptr); } },
            { "NumberCreate", [] { return nullptr == OCI_NumberCreate(nullptr); } },
            { "NumberDivide", [] { return !OCI_NumberDivide(nullptr, 1, NullArgBuffer()); } },
            { "NumberFree", [] { return !OCI_NumberFree(nullptr); } },
            { "NumberFromText", [] { return !OCI_NumberFromText(nullptr, OCI_TEXT("x"), OCI_TEXT("x")); } },
            { "NumberGetContent", [] { return nullptr == OCI_NumberGetContent(nullptr); } },
            { "NumberGetValue", [] { return !OCI_NumberGetValue(nullptr, 1, NullArgBuffer()); } },
            { "NumberMultiply", [] { return !OCI_NumberMultiply(nullptr, 1, NullArgBuffer()); } },
            { "NumberSetContent", [] { return !OCI_NumberSetContent(nullptr, NullArgRaw()); } },
            { "NumberSetValue", [] { return !OCI_NumberSetValue(nullptr, 1, NullArgBuffer()); } },
            { "NumberSub", [] { return !OCI_NumberSub(nullptr, 1, NullArgBuffer()); } },
            { "NumberToText", [] { return !OCI_NumberToText(nullptr, OCI_TEXT("x"), NullArgText(), NullArgOut<OCI_Size>()); } },
        }));

}
