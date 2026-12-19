#include "ocilib_tests.h"
#include "NullArgs.h"

namespace TestCApi
{
    static Context context;

    static inline void AddError(void *ctx, OCI_Error* err)
    {
        context.Errs.emplace_back(Error{ OCI_ErrorGetCode(err), OCI_ErrorGetCategory(err) });

        auto str = OCI_ErrorGetString(err);

        if (str == nullptr)
        {
            str = nullptr;
        }
    }
    class TestInterval : public ::testing::TestWithParam<OCI_UInt32> {};

    static std::vector<OCI_UInt32> IntervalTypes{ OCI_INTERVAL_DS, OCI_INTERVAL_YM };

    TEST_P(TestInterval, CreateWithEachType_ReturnsIntervalOfThatType)
    {
        auto env = GetEnvironment(AddError);
        ASSERT_NE(nullptr, env);

        const auto itv = OCI_IntervalCreate(env, GetParam());
        ASSERT_EQ(GetParam(), OCI_IntervalGetType(itv));
        ASSERT_TRUE(OCI_IntervalFree(itv));

    }

    TEST_P(TestInterval, ArrayCreateWithEachType_ReturnsTypedArray)
    {
        auto env = GetEnvironment(AddError);
        ASSERT_NE(nullptr, env);

        const auto itvs = OCI_IntervalArrayCreate(env, GetParam(), ARRAY_SIZE);
        ASSERT_TRUE(nullptr != itvs);

        for (OCI_Int32 i = 0; i < ARRAY_SIZE; i++)
        {
            ASSERT_TRUE(nullptr != itvs[i]);
            ASSERT_EQ(GetParam(), OCI_IntervalGetType(itvs[i]));
        }
        ASSERT_TRUE(OCI_IntervalArrayFree(itvs));

    }

    TEST(TestInterval, AssignOnDaySecondInterval_CopiesContents)
    {
        auto env = GetEnvironment(AddError);

        ASSERT_NE(nullptr, env);

        const auto itv1 = OCI_IntervalCreate(env, OCI_INTERVAL_DS);
        const auto itv2 = OCI_IntervalCreate(env, OCI_INTERVAL_DS);

        ASSERT_TRUE(OCI_IntervalSetDaySecond(itv1, 1, 1, 1, 1, 1));
        ASSERT_TRUE(OCI_IntervalCopy(itv2, itv1));
        ASSERT_EQ(0, OCI_IntervalCompare(itv1, itv2));

        ASSERT_TRUE(OCI_IntervalFree(itv1));
        ASSERT_TRUE(OCI_IntervalFree(itv2));

    }

    TEST(TestInterval, AssignOnYearMonthInterval_CopiesContents)
    {
        auto env = GetEnvironment(AddError);

        ASSERT_NE(nullptr, env);

        const auto itv1 = OCI_IntervalCreate(env, OCI_INTERVAL_YM);
        const auto itv2 = OCI_IntervalCreate(env, OCI_INTERVAL_YM);

        ASSERT_TRUE(OCI_IntervalSetYearMonth(itv1, 1, 1));
        ASSERT_TRUE(OCI_IntervalCopy(itv2, itv1));
        ASSERT_EQ(0, OCI_IntervalCompare(itv1, itv2));

        ASSERT_TRUE(OCI_IntervalFree(itv1));
        ASSERT_TRUE(OCI_IntervalFree(itv2));

    }

    TEST(TestInterval, CompareOnUnequalDaySecondIntervals_ReturnsSignedOrder)
    {
        auto env = GetEnvironment(AddError);

        ASSERT_NE(nullptr, env);

        const auto itv1 = OCI_IntervalCreate(env, OCI_INTERVAL_DS);
        const auto itv2 = OCI_IntervalCreate(env, OCI_INTERVAL_DS);

        ASSERT_TRUE(OCI_IntervalSetDaySecond(itv1, 1, 1, 1, 1, 1));
        ASSERT_TRUE(OCI_IntervalSetDaySecond(itv2, 2, 1, 1, 1, 1));
        ASSERT_EQ(-1, OCI_IntervalCompare(itv1, itv2));
        ASSERT_EQ(1, OCI_IntervalCompare(itv2, itv1));

        ASSERT_TRUE(OCI_IntervalFree(itv1));
        ASSERT_TRUE(OCI_IntervalFree(itv2));

    }

    TEST(TestInterval, CompareOnUnequalYearMonthIntervals_ReturnsSignedOrder)
    {
        auto env = GetEnvironment(AddError);

        ASSERT_NE(nullptr, env);

        const auto itv1 = OCI_IntervalCreate(env, OCI_INTERVAL_YM);
        const auto itv2 = OCI_IntervalCreate(env, OCI_INTERVAL_YM);

        ASSERT_TRUE(OCI_IntervalSetYearMonth(itv1, 1, 1));
        ASSERT_TRUE(OCI_IntervalSetYearMonth(itv2, 2, 1));
        ASSERT_EQ(-1, OCI_IntervalCompare(itv1, itv2));
        ASSERT_EQ(1, OCI_IntervalCompare(itv2, itv1));

        ASSERT_TRUE(OCI_IntervalFree(itv1));
        ASSERT_TRUE(OCI_IntervalFree(itv2));

    }


    TEST(TestInterval, CompareOnEqualDaySecondIntervals_ReturnsZero)
    {
        auto env = GetEnvironment(AddError);

        ASSERT_NE(nullptr, env);

        const auto itv1 = OCI_IntervalCreate(env, OCI_INTERVAL_DS);
        const auto itv2 = OCI_IntervalCreate(env, OCI_INTERVAL_DS);

        ASSERT_TRUE(OCI_IntervalSetDaySecond(itv1, 1, 1, 1, 1, 1));
        ASSERT_TRUE(OCI_IntervalSetDaySecond(itv2, 1, 1, 1, 1, 1));
        ASSERT_EQ(0, OCI_IntervalCompare(itv1, itv2));

        ASSERT_TRUE(OCI_IntervalFree(itv1));
        ASSERT_TRUE(OCI_IntervalFree(itv2));

    }

    TEST(TestInterval, CompareOnEqualYearMonthIntervals_ReturnsZero)
    {
        auto env = GetEnvironment(AddError);

        ASSERT_NE(nullptr, env);

        const auto itv1 = OCI_IntervalCreate(env, OCI_INTERVAL_YM);
        const auto itv2 = OCI_IntervalCreate(env, OCI_INTERVAL_YM);

        ASSERT_TRUE(OCI_IntervalSetYearMonth(itv1, 1, 1));
        ASSERT_TRUE(OCI_IntervalSetYearMonth(itv2, 1, 1));
        ASSERT_EQ(0, OCI_IntervalCompare(itv1, itv2));

        ASSERT_TRUE(OCI_IntervalFree(itv1));
        ASSERT_TRUE(OCI_IntervalFree(itv2));

    }

    TEST(TestInterval, FromTextWithDaySecondLiteral_ParsesAllFields)
    {
        auto env = GetEnvironment(AddError);

        ASSERT_NE(nullptr, env);

        const auto itv = OCI_IntervalCreate(env, OCI_INTERVAL_DS);
        OCI_Int32 day = 0, hour = 0, min = 0, sec = 0, msec = 0;

        ASSERT_TRUE(OCI_IntervalFromText(itv, OCI_TEXT("+001 02:03:04.000000567")));
        ASSERT_TRUE(OCI_IntervalGetDaySecond(itv, &day, &hour, &min, &sec, &msec));

        ASSERT_EQ(1, day);
        ASSERT_EQ(2, hour);
        ASSERT_EQ(3, min);
        ASSERT_EQ(4, sec);
        ASSERT_EQ(567, msec);

        ASSERT_TRUE(OCI_IntervalFree(itv));

    }

    TEST(TestInterval, FromTextWithYearMonthLiteral_ParsesYearAndMonth)
    {
        auto env = GetEnvironment(AddError);

        ASSERT_NE(nullptr, env);

        const auto itv = OCI_IntervalCreate(env, OCI_INTERVAL_YM);
        OCI_Int32 year = 0, month = 0;

        ASSERT_TRUE(OCI_IntervalFromText(itv, OCI_TEXT("+101-09")));
        ASSERT_TRUE(OCI_IntervalGetYearMonth(itv, &year, &month));

        ASSERT_EQ(101, year);
        ASSERT_EQ(9, month);

        ASSERT_TRUE(OCI_IntervalFree(itv));

    }

    TEST(TestInterval, ToTextOnDaySecondInterval_FormatsLiteral)
    {
        OCI_Char buffer[OCI_SIZE_BUFFER] = OCI_TEXT("");

        auto env = GetEnvironment(AddError);

        ASSERT_NE(nullptr, env);

        const auto itv = OCI_IntervalCreate(env, OCI_INTERVAL_DS);

        ASSERT_TRUE(OCI_IntervalSetDaySecond(itv, 1, 2, 3, 4, 567));
        ASSERT_TRUE(OCI_IntervalToText(itv, 3, 9, buffer, TextCapacity(512)));

        ASSERT_EQ(String(OCI_TEXT("+001 02:03:04.000000567")), String(buffer));

        ASSERT_TRUE(OCI_IntervalFree(itv));

    }

    TEST(TestInterval, ToTextOnYearMonthInterval_FormatsLiteral)
    {
        OCI_Char buffer[OCI_SIZE_BUFFER] = OCI_TEXT("");

        auto env = GetEnvironment(AddError);

        ASSERT_NE(nullptr, env);

        const auto itv = OCI_IntervalCreate(env, OCI_INTERVAL_YM);

        ASSERT_TRUE(OCI_IntervalSetYearMonth(itv, 101, 9));
        ASSERT_TRUE(OCI_IntervalToText(itv, 3, 3, buffer, TextCapacity(512)));

        ASSERT_EQ(String(OCI_TEXT("+101-09")), String(buffer));

        ASSERT_TRUE(OCI_IntervalFree(itv));

    }

    TEST(TestInterval, AddDaySecondIntervals_AccumulatesFields)
    {
        auto env = GetEnvironment(AddError);

        ASSERT_NE(nullptr, env);

        OCI_Int32 day = 0, hour = 0, min = 0, sec = 0, msec = 0;

        const auto itv1 = OCI_IntervalCreate(env, OCI_INTERVAL_DS);
        const auto itv2 = OCI_IntervalCreate(env, OCI_INTERVAL_DS);

        ASSERT_TRUE(OCI_IntervalSetDaySecond(itv1, 1, 2, 3, 4, 200));
        ASSERT_TRUE(OCI_IntervalSetDaySecond(itv2, 2, 3, 4, 5, 300));
        ASSERT_TRUE(OCI_IntervalAdd(itv1, itv2));

        ASSERT_TRUE(OCI_IntervalGetDaySecond(itv1, &day, &hour, &min, &sec, &msec));

        ASSERT_EQ(3, day);
        ASSERT_EQ(5, hour);
        ASSERT_EQ(7, min);
        ASSERT_EQ(9, sec);
        ASSERT_EQ(500, msec);

        ASSERT_TRUE(OCI_IntervalFree(itv1));
        ASSERT_TRUE(OCI_IntervalFree(itv2));

    }

    TEST(TestInterval, SubtractDaySecondIntervals_DeductsFields)
    {
        auto env = GetEnvironment(AddError);

        ASSERT_NE(nullptr, env);

        OCI_Int32 day = 0, hour = 0, min = 0, sec = 0, msec = 0;

        const auto itv1 = OCI_IntervalCreate(env, OCI_INTERVAL_DS);
        const auto itv2 = OCI_IntervalCreate(env, OCI_INTERVAL_DS);

        ASSERT_TRUE(OCI_IntervalSetDaySecond(itv1, 1, 2, 3, 4, 200));
        ASSERT_TRUE(OCI_IntervalSetDaySecond(itv2, 2, 3, 4, 5, 300));
        ASSERT_TRUE(OCI_IntervalSubtract(itv2, itv1));

        ASSERT_TRUE(OCI_IntervalGetDaySecond(itv2, &day, &hour, &min, &sec, &msec));

        ASSERT_EQ(1, day);
        ASSERT_EQ(1, hour);
        ASSERT_EQ(1, min);
        ASSERT_EQ(1, sec);
        ASSERT_EQ(100, msec);

        ASSERT_TRUE(OCI_IntervalFree(itv1));
        ASSERT_TRUE(OCI_IntervalFree(itv2));

    }


    TEST(TestInterval, AddYearMonthIntervals_AccumulatesFields)
    {
        auto env = GetEnvironment(AddError);

        ASSERT_NE(nullptr, env);

        OCI_Int32 year = 0, month = 0;

        const auto itv1 = OCI_IntervalCreate(env, OCI_INTERVAL_YM);
        const auto itv2 = OCI_IntervalCreate(env, OCI_INTERVAL_YM);

        ASSERT_TRUE(OCI_IntervalSetYearMonth(itv1, 1, 2));
        ASSERT_TRUE(OCI_IntervalSetYearMonth(itv2, 3, 4));
        ASSERT_TRUE(OCI_IntervalAdd(itv1, itv2));

        ASSERT_TRUE(OCI_IntervalGetYearMonth(itv1, &year, &month));

        ASSERT_EQ(4, year);
        ASSERT_EQ(6, month);

        ASSERT_TRUE(OCI_IntervalFree(itv1));
        ASSERT_TRUE(OCI_IntervalFree(itv2));

    }

    TEST(TestInterval, SubtractYearMonthIntervals_DeductsFields)
    {
        auto env = GetEnvironment(AddError);

        ASSERT_NE(nullptr, env);

        OCI_Int32 year = 0, month = 0;

        const auto itv1 = OCI_IntervalCreate(env, OCI_INTERVAL_YM);
        const auto itv2 = OCI_IntervalCreate(env, OCI_INTERVAL_YM);

        ASSERT_TRUE(OCI_IntervalSetYearMonth(itv1, 1, 2));
        ASSERT_TRUE(OCI_IntervalSetYearMonth(itv2, 3, 4));
        ASSERT_TRUE(OCI_IntervalSubtract(itv2, itv1));

        ASSERT_TRUE(OCI_IntervalGetYearMonth(itv2, &year, &month));

        ASSERT_EQ(2, year);
        ASSERT_EQ(2, month);

        ASSERT_TRUE(OCI_IntervalFree(itv1));
        ASSERT_TRUE(OCI_IntervalFree(itv2));

    }

    TEST(TestInterval, FetchDaySecondColumn_ReturnsInterval)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        const auto stmt = OCI_StatementCreate(conn);

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("select to_dsinterval('1 02:03:04') from dual")));

        const auto rslt = OCI_StatementGetResultset(stmt);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rslt));

        const auto itv = OCI_ResultsetGetInterval(rslt, 0);

        OCI_Char buffer[OCI_SIZE_BUFFER] = OCI_TEXT("");
        ASSERT_TRUE(OCI_IntervalToText(itv, 3, 9, buffer, TextCapacity(512)));

        ASSERT_EQ(String(OCI_TEXT("+001 02:03:04.000000000")), String(buffer));

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

    }

    TEST(TestInterval, BindIntervalInOutOnPlsqlMultiply_DoublesValue)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto itv = OCI_IntervalCreate(env, OCI_INTERVAL_DS);
        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        const auto stmt = OCI_StatementCreate(conn);

        ASSERT_TRUE(OCI_IntervalFromText(itv, OCI_TEXT("+001 02:03:04.000000004")));

        ASSERT_TRUE(OCI_StatementPrepare(stmt, OCI_TEXT("begin :itv := :itv * 2; end;")));
        ASSERT_NE(nullptr, OCI_StatementBindInterval(stmt, OCI_TEXT(":itv"), itv, OCI_BDM_IN_OUT));
        ASSERT_TRUE(OCI_StatementExecutePrepared(stmt));

        OCI_Char buffer[OCI_SIZE_BUFFER] = OCI_TEXT("");
        ASSERT_TRUE(OCI_IntervalToText(itv, 3, 9, buffer, TextCapacity(512)));

        ASSERT_EQ(String(OCI_TEXT("+002 04:06:08.000000008")), String(buffer));

        ASSERT_TRUE(OCI_IntervalFree(itv));
        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

    }

    TEST(TestInterval, RegisterIntervalOnReturningInto_ReturnsInsertedValue)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        const auto stmt = OCI_StatementCreate(conn);

        OCI_StatementExecute(stmt, OCI_TEXT("drop table test_interval_register"));
        OCI_StatementExecute(stmt, OCI_TEXT("create table test_interval_register (value interval day to second)"));

        ASSERT_TRUE(OCI_StatementPrepare(stmt, OCI_TEXT("insert into test_interval_register values(to_dsinterval('1 02:03:04')) returning value into :1")));
        ASSERT_TRUE(OCI_StatementRegisterInterval(stmt, OCI_TEXT(":1"), OCI_INTERVAL_DS));
        ASSERT_TRUE(OCI_StatementExecutePrepared(stmt));

        const auto rslt = OCI_StatementGetResultset(stmt);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rslt));

        const auto itv = OCI_ResultsetGetInterval(rslt, 0);

        OCI_Char buffer[OCI_SIZE_BUFFER] = OCI_TEXT("");
        ASSERT_TRUE(OCI_IntervalToText(itv, 3, 9, buffer, TextCapacity(512)));

        ASSERT_EQ(String(OCI_TEXT("+001 02:03:04.000000000")), String(buffer));

        OCI_StatementExecute(stmt, OCI_TEXT("drop table test_interval_register"));

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

    }

    INSTANTIATE_TEST_CASE_P(TestInterval, TestInterval, ::testing::ValuesIn(IntervalTypes));

    TEST(TestInterval, CheckOnValidInterval_ReturnsZero)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto itv = OCI_IntervalCreate(env, OCI_INTERVAL_DS);
        ASSERT_NE(nullptr, itv);

        ASSERT_EQ(0, OCI_IntervalCheck(itv));

        ASSERT_TRUE(OCI_IntervalFree(itv));
    }

    TEST(TestInterval, FromTimeZoneWithNegativeOffset_SetsNegativeHour)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto itv = OCI_IntervalCreate(env, OCI_INTERVAL_DS);
        ASSERT_NE(nullptr, itv);

        ASSERT_TRUE(OCI_IntervalFromTimeZone(itv, OCI_TEXT("-05:00")));

        OCI_Int32 day = 0, hour = 0, minute = 0, second = 0, fsecond = 0;
        ASSERT_TRUE(OCI_IntervalGetDaySecond(itv, &day, &hour, &minute, &second, &fsecond));
        ASSERT_EQ(-5, hour);

        ASSERT_TRUE(OCI_IntervalFree(itv));
    }

#ifndef OCI_CHARSET_WIDE
    /* an emulated < 9.2 env is created via OCIEnvCreate, which rejects
       UTF16 mode on current clients - MBCS-only path */
    TEST(TestInterval, Create_PreClient9_Fails)
    {
        const auto env = GetSpecificEnvironment(nullptr, OCI_8_1);
        ASSERT_NE(nullptr, env);

        ASSERT_EQ(nullptr, OCI_IntervalCreate(env, OCI_INTERVAL_YM));
        ASSERT_NE(nullptr, OCI_GetLastError());

        ASSERT_TRUE(OCI_EnvironmentFree(env));
    }
#endif



    TEST(TestInterval, CloneOnPopulatedInterval_CopiesValueAndType)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto itv = OCI_IntervalCreate(env, OCI_INTERVAL_DS);
        ASSERT_TRUE(OCI_IntervalSetDaySecond(itv, 2, 3, 4, 5, 0));

        const auto clone = OCI_IntervalClone(itv);
        ASSERT_NE(nullptr, clone);
        EXPECT_EQ(OCI_INTERVAL_DS, OCI_IntervalGetType(clone));
        EXPECT_EQ(0, OCI_IntervalCompare(itv, clone));

        ASSERT_TRUE(OCI_IntervalFree(clone));
        ASSERT_TRUE(OCI_IntervalFree(itv));

    }

    TEST(TestInterval, CloneThenModifyOriginal_CloneKeepsValue)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto itv = OCI_IntervalCreate(env, OCI_INTERVAL_YM);
        ASSERT_TRUE(OCI_IntervalSetYearMonth(itv, 1, 6));

        const auto clone = OCI_IntervalClone(itv);
        ASSERT_NE(nullptr, clone);

        ASSERT_TRUE(OCI_IntervalSetYearMonth(itv, 5, 2));
        EXPECT_NE(0, OCI_IntervalCompare(itv, clone));

        ASSERT_TRUE(OCI_IntervalFree(clone));
        ASSERT_TRUE(OCI_IntervalFree(itv));

    }

    class TestIntervalNullArgs : public ::testing::TestWithParam<NullArgCase> {};

    TEST_P(TestIntervalNullArgs, CalledWithNullHandle_ReturnsFailure)
    {
        RunNullArgCase(GetParam());
    }

    INSTANTIATE_TEST_CASE_P(NullArgs, TestIntervalNullArgs,
        ::testing::ValuesIn(NullArgCases
        {
            { "IntervalAdd", [] { return !OCI_IntervalAdd(nullptr, nullptr); } },
            { "IntervalArrayCreate", [] { return nullptr == OCI_IntervalArrayCreate(nullptr, 1, 1); } },
            { "IntervalArrayFree", [] { return !OCI_IntervalArrayFree(nullptr); } },
            { "IntervalAssign", [] { return !OCI_IntervalCopy(nullptr, nullptr); } },
            { "IntervalCheck", [] { return -1 == OCI_IntervalCheck(nullptr); } },
            { "IntervalClone", [] { return nullptr == OCI_IntervalClone(nullptr); } },
            { "IntervalCompare", [] { return 0 == OCI_IntervalCompare(nullptr, nullptr); } },
            { "IntervalCreate", [] { return nullptr == OCI_IntervalCreate(nullptr, 1); } },
            { "IntervalFree", [] { return !OCI_IntervalFree(nullptr); } },
            { "IntervalFromText", [] { return !OCI_IntervalFromText(nullptr, OCI_TEXT("x")); } },
            { "IntervalFromTimeZone", [] { return !OCI_IntervalFromTimeZone(nullptr, OCI_TEXT("x")); } },
            { "IntervalGetDaySecond", [] { return !OCI_IntervalGetDaySecond(nullptr, NullArgOut<OCI_Int32>(), NullArgOut<OCI_Int32>(), NullArgOut<OCI_Int32>(), NullArgOut<OCI_Int32>(), NullArgOut<OCI_Int32>()); } },
            { "IntervalGetType", [] { return OCI_UNKNOWN == OCI_IntervalGetType(nullptr); } },
            { "IntervalGetYearMonth", [] { return !OCI_IntervalGetYearMonth(nullptr, NullArgOut<OCI_Int32>(), NullArgOut<OCI_Int32>()); } },
            { "IntervalSetDaySecond", [] { return !OCI_IntervalSetDaySecond(nullptr, 1, 1, 1, 1, 1); } },
            { "IntervalSetYearMonth", [] { return !OCI_IntervalSetYearMonth(nullptr, 1, 1); } },
            { "IntervalSubtract", [] { return !OCI_IntervalSubtract(nullptr, nullptr); } },
            { "IntervalToText", [] { return !OCI_IntervalToText(nullptr, 1, 1, NullArgText(), NullArgOut<OCI_Size>()); } },
        }));

}
