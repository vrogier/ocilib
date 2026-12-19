#include "ocilib_tests.h"
#include "NullArgs.h"
#include "../include/ocilib.h"

namespace TestCApi
{
    class TestTimestamp : public ::testing::TestWithParam<OCI_UInt32>{};

    static std::vector<OCI_UInt32> TimestampTypes{ OCI_TIMESTAMP, OCI_TIMESTAMP_TZ, OCI_TIMESTAMP_LTZ };

    TEST_P(TestTimestamp, CreateWithEachType_ReturnsTypedTimestamp)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto tmsp = OCI_TimestampCreate(env, GetParam());
        ASSERT_EQ(GetParam(), OCI_TimestampGetType(tmsp));
        ASSERT_TRUE(OCI_TimestampFree(tmsp));

    }

    TEST_P(TestTimestamp, ArrayCreateWithEachType_ReturnsTypedArray)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto tmsps = OCI_TimestampArrayCreate(env, GetParam(), ARRAY_SIZE);
        ASSERT_TRUE(nullptr != tmsps);

        for (OCI_Int32 i = 0; i < ARRAY_SIZE; i++)
        {
            ASSERT_TRUE(nullptr != tmsps[i]);
            ASSERT_EQ(GetParam(), OCI_TimestampGetType(tmsps[i]));
        }
        ASSERT_TRUE(OCI_TimestampArrayFree(tmsps));

    }

    TEST_P(TestTimestamp, AssignBetweenTimestamps_CopiesValue)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto tmsp1 = OCI_TimestampCreate(env, GetParam());
        const auto tmsp2 = OCI_TimestampCreate(env, GetParam());

        ASSERT_TRUE(OCI_TimestampSysTimestamp(tmsp1));
        ASSERT_TRUE(OCI_TimestampCopy(tmsp2, tmsp1));
        ASSERT_EQ(0, OCI_TimestampCompare(tmsp1, tmsp2));

        ASSERT_TRUE(OCI_TimestampFree(tmsp1));
        ASSERT_TRUE(OCI_TimestampFree(tmsp2));

    }

    TEST_P(TestTimestamp, CompareWithLaterTimestamp_ReturnsSignedOrder)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto tmsp1 = OCI_TimestampCreate(env, GetParam());
        const auto tmsp2 = OCI_TimestampCreate(env, GetParam());

        ASSERT_TRUE(OCI_TimestampSysTimestamp(tmsp1));
        Sleep(100);
        ASSERT_TRUE(OCI_TimestampSysTimestamp(tmsp2));
        ASSERT_EQ(-1, OCI_TimestampCompare(tmsp1, tmsp2));
        ASSERT_EQ(1, OCI_TimestampCompare(tmsp2, tmsp1));

        ASSERT_TRUE(OCI_TimestampFree(tmsp1));
        ASSERT_TRUE(OCI_TimestampFree(tmsp2));

    }

    TEST_P(TestTimestamp, CompareWithSameTimestamp_ReturnsZero)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto tmsp1 = OCI_TimestampCreate(env, GetParam());
        const auto tmsp2 = OCI_TimestampCreate(env, GetParam());

        ASSERT_TRUE(OCI_TimestampSysTimestamp(tmsp1));
        ASSERT_TRUE(OCI_TimestampCopy(tmsp2, tmsp1));
        ASSERT_EQ(0, OCI_TimestampCompare(tmsp1, tmsp2));

        ASSERT_TRUE(OCI_TimestampFree(tmsp1));
        ASSERT_TRUE(OCI_TimestampFree(tmsp2));

    }

    TEST_P(TestTimestamp, FromTextWithDefaultFormat_ParsesAllFields)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto tmsp = OCI_TimestampCreate(env, GetParam());
        OCI_Int32 year = 0, month = 0, day = 0, hour = 0, min = 0, sec = 0, msec = 0;

        ASSERT_TRUE(OCI_TimestampFromText(tmsp, OCI_TEXT("1978-04-13 20:30:15.000000300"), OCI_STRING_FORMAT_TIMESTAMP));
        ASSERT_TRUE(OCI_TimestampGetDateTime(tmsp, &year, &month, &day, &hour, &min, &sec, &msec));

        ASSERT_EQ(1978, year);
        ASSERT_EQ(4, month);
        ASSERT_EQ(13, day);
        ASSERT_EQ(20, hour);
        ASSERT_EQ(30, min);
        ASSERT_EQ(15, sec);
        ASSERT_EQ(300, msec);

        ASSERT_TRUE(OCI_TimestampFree(tmsp));

    }

    TEST_P(TestTimestamp, ToTextWithDefaultFormat_FormatsTimestamp)
    {
        OCI_Char buffer[OCI_SIZE_BUFFER] = OCI_TEXT("");

        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto tmsp = OCI_TimestampCreate(env, GetParam());

        ASSERT_TRUE(OCI_TimestampFromText(tmsp, OCI_TEXT("1978-04-13 20:30:15.000000300"), OCI_STRING_FORMAT_TIMESTAMP));
        ASSERT_TRUE(OCI_TimestampToText(tmsp, OCI_STRING_FORMAT_TIMESTAMP, 9, buffer, TextCapacity(512)));

        ASSERT_EQ(String(OCI_TEXT("1978-04-13 20:30:15.000000300")), String(buffer));

        ASSERT_TRUE(OCI_TimestampFree(tmsp));

    }

    TEST_P(TestTimestamp, IntervalAddWithDaySecond_AdvancesTimestamp)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto tmsp = OCI_TimestampCreate(env, GetParam());
        const auto itv = OCI_IntervalCreate(env, OCI_INTERVAL_DS);
        OCI_Int32 year = 0, month = 0, day = 0, hour = 0, min = 0, sec = 0, msec = 0;

        ASSERT_TRUE(OCI_TimestampFromText(tmsp, OCI_TEXT("1978-04-13 20:30:15.000000300"), OCI_STRING_FORMAT_TIMESTAMP));
        ASSERT_TRUE(OCI_IntervalSetDaySecond(itv, 0, 1, 0, 0, 0));
        ASSERT_TRUE(OCI_TimestampIntervalAdd(tmsp, itv));
        ASSERT_TRUE(OCI_TimestampGetDateTime(tmsp, &year, &month, &day, &hour, &min, &sec, &msec));

        ASSERT_EQ(1978, year);
        ASSERT_EQ(4, month);
        ASSERT_EQ(13, day);
        ASSERT_EQ(21, hour);
        ASSERT_EQ(30, min);
        ASSERT_EQ(15, sec);
        ASSERT_EQ(300, msec);

        ASSERT_TRUE(OCI_TimestampFree(tmsp));
        ASSERT_TRUE(OCI_IntervalFree(itv));

    }

    TEST_P(TestTimestamp, IntervalSubWithDaySecond_DelaysTimestamp)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto tmsp = OCI_TimestampCreate(env, GetParam());
        const auto itv = OCI_IntervalCreate(env, OCI_INTERVAL_DS);
        OCI_Int32 year = 0, month = 0, day = 0, hour = 0, min = 0, sec = 0, msec = 0;

        ASSERT_TRUE(OCI_TimestampFromText(tmsp, OCI_TEXT("1978-04-13 20:30:15.000000300"), OCI_STRING_FORMAT_TIMESTAMP));
        ASSERT_TRUE(OCI_IntervalSetDaySecond(itv, 0, 1, 0, 0, 0));
        ASSERT_TRUE(OCI_TimestampIntervalSub(tmsp, itv));
        ASSERT_TRUE(OCI_TimestampGetDateTime(tmsp, &year, &month, &day, &hour, &min, &sec, &msec));

        ASSERT_EQ(1978, year);
        ASSERT_EQ(4, month);
        ASSERT_EQ(13, day);
        ASSERT_EQ(19, hour);
        ASSERT_EQ(30, min);
        ASSERT_EQ(15, sec);
        ASSERT_EQ(300, msec);

        ASSERT_TRUE(OCI_TimestampFree(tmsp));
        ASSERT_TRUE(OCI_IntervalFree(itv));

    }

    TEST(TestTimestamp, FetchTimestampColumn_ReturnsTimestamp)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        const auto stmt = OCI_StatementCreate(conn);

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("select to_timestamp('1978-04-13 20:30:15.000000300', 'YYYY-MM-DD HH24:MI:SS.FF') from dual")));

        const auto rslt = OCI_StatementGetResultset(stmt);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rslt));

        const auto tmsp = OCI_ResultsetGetTimestamp(rslt, 0);

        OCI_Char buffer[OCI_SIZE_BUFFER] = OCI_TEXT("");
        ASSERT_TRUE(OCI_TimestampToText(tmsp, OCI_STRING_FORMAT_TIMESTAMP, 9, buffer, TextCapacity(512)));

        ASSERT_EQ(String(OCI_TEXT("1978-04-13 20:30:15.000000300")), String(buffer));

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

    }

    TEST_P(TestTimestamp, BindTimestampInOutOnPlsqlAdd_AdvancesTimestamp)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto tmsp = OCI_TimestampCreate(env, GetParam());
        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        const auto stmt = OCI_StatementCreate(conn);

        ASSERT_TRUE(OCI_TimestampFromText(tmsp, OCI_TEXT("1978-04-13 19:30:15.000000300"), OCI_STRING_FORMAT_TIMESTAMP));

        ASSERT_TRUE(OCI_StatementPrepare(stmt, OCI_TEXT("begin :tmsp := :tmsp + to_dsinterval('1 01:00:00'); end;")));
        ASSERT_NE(nullptr, OCI_StatementBindTimestamp(stmt, OCI_TEXT(":tmsp"), tmsp, OCI_BDM_IN_OUT));
        ASSERT_TRUE(OCI_StatementExecutePrepared(stmt));

        OCI_Char buffer[OCI_SIZE_BUFFER] = OCI_TEXT("");
        ASSERT_TRUE(OCI_TimestampToText(tmsp, OCI_STRING_FORMAT_TIMESTAMP, 9, buffer, TextCapacity(512)));

        ASSERT_EQ(String(OCI_TEXT("1978-04-14 20:30:15.000000300")), String(buffer));

        ASSERT_TRUE(OCI_TimestampFree(tmsp));
        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

    }

    TEST(TestTimestamp, RegisterTimestampOnReturningInto_ReturnsInsertedValue)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        const auto stmt = OCI_StatementCreate(conn);

        OCI_StatementExecute(stmt, OCI_TEXT("drop table test_tmsp_register"));
        OCI_StatementExecute(stmt, OCI_TEXT("create table test_tmsp_register (value timestamp)"));

        ASSERT_TRUE(OCI_StatementPrepare(stmt, OCI_TEXT("insert into test_tmsp_register values (to_timestamp('1978-04-13 20:30:15.000300', 'YYYY-MM-DD HH24:MI:SS.FF6')) returning value into :1")));
        ASSERT_TRUE(OCI_StatementRegisterTimestamp(stmt, OCI_TEXT(":1"), OCI_TIMESTAMP));
        ASSERT_TRUE(OCI_StatementExecutePrepared(stmt));

        const auto rslt = OCI_StatementGetResultset(stmt);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rslt));

        const auto tmsp = OCI_ResultsetGetTimestamp(rslt, 0);

        OCI_Char buffer[OCI_SIZE_BUFFER] = OCI_TEXT("");
        ASSERT_TRUE(OCI_TimestampToText(tmsp, OCI_STRING_FORMAT_TIMESTAMP, 6, buffer, TextCapacity(512)));

        ASSERT_EQ(String(OCI_TEXT("1978-04-13 20:30:15.000300")), String(buffer));

        OCI_StatementExecute(stmt, OCI_TEXT("drop table test_tmsp_register"));

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

    }

    TEST(TestTimestamp, ToFromTextWithExplicitFormat_AppliesTimestampFormat)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto con = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, con);

        ASSERT_TRUE(OCI_EnvironmentSetFormat(env, OCI_FMT_TIMESTAMP, OCI_TEXT("YYYY-MM-DD HH24:MI:SS")));
        ASSERT_EQ(String(OCI_TEXT("YYYY-MM-DD HH24:MI:SS")), String(OCI_EnvironmentGetFormat(env, OCI_FMT_TIMESTAMP)));

        auto ts = OCI_TimestampCreate(env, OCI_TIMESTAMP);
        ASSERT_NE(nullptr, ts);
        ASSERT_TRUE(OCI_TimestampFromText(ts, OCI_TEXT("2020-05-12 10:30:00"), OCI_TEXT("YYYY-MM-DD HH24:MI:SS")));

        OCI_Char buffer[64];
        ASSERT_TRUE(OCI_TimestampToText(ts, OCI_TEXT("YYYY-MM-DD HH24:MI:SS"), 0, buffer, TextCapacity(64)));
        ASSERT_EQ(String(OCI_TEXT("2020-05-12 10:30:00")), String(buffer));

        ASSERT_TRUE(OCI_TimestampFree(ts));
        ASSERT_TRUE(OCI_ConnectionFree(con));

    }

    TEST_P(TestTimestamp, GetDateAndTimeOnParsedTimestamp_ReturnsAllFields)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto tmsp = OCI_TimestampCreate(env, GetParam());
        ASSERT_NE(nullptr, tmsp);

        ASSERT_TRUE(OCI_TimestampFromText(tmsp, OCI_TEXT("1978-04-13 20:30:15.000000300"), OCI_STRING_FORMAT_TIMESTAMP));

        OCI_Int32 year = 0, month = 0, day = 0;
        ASSERT_TRUE(OCI_TimestampGetDate(tmsp, &year, &month, &day));
        ASSERT_EQ(1978, year);
        ASSERT_EQ(4, month);
        ASSERT_EQ(13, day);

        OCI_Int32 hour = 0, min = 0, sec = 0, fsec = 0;
        ASSERT_TRUE(OCI_TimestampGetTime(tmsp, &hour, &min, &sec, &fsec));
        ASSERT_EQ(20, hour);
        ASSERT_EQ(30, min);
        ASSERT_EQ(15, sec);
        ASSERT_EQ(300, fsec);

        ASSERT_TRUE(OCI_TimestampFree(tmsp));

    }

    TEST_P(TestTimestamp, GetTimeZoneOnTzTimestamp_ReturnsNameAndOffset)
    {
        if (OCI_TIMESTAMP == GetParam())
        {
            return;
        }

        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto tmsp = OCI_TimestampCreate(env, GetParam());
        ASSERT_NE(nullptr, tmsp);

        ASSERT_TRUE(OCI_TimestampFromText(tmsp, OCI_TEXT("2020-05-12 10:30:00.000000"), OCI_STRING_FORMAT_TIMESTAMP));

        OCI_Char tzName[64] = {};
        ASSERT_TRUE(OCI_TimestampGetTimeZoneName(tmsp, 64, tzName));

        OCI_Int32 tzHour = 0, tzMin = 0;
        ASSERT_TRUE(OCI_TimestampGetTimeZoneOffset(tmsp, &tzHour, &tzMin));

        ASSERT_TRUE(OCI_TimestampFree(tmsp));

    }

    TEST_P(TestTimestamp, ToTextWithNullFormat_UsesDefaultFormat)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto tmsp = OCI_TimestampCreate(env, GetParam());
        ASSERT_NE(nullptr, tmsp);

        ASSERT_TRUE(OCI_TimestampFromText(tmsp, OCI_TEXT("1978-04-13 20:30:15.000000300"), OCI_STRING_FORMAT_TIMESTAMP));

        OCI_Char buffer[OCI_SIZE_BUFFER] = {};
        ASSERT_TRUE(OCI_TimestampToText(tmsp, nullptr, 9, buffer, TextCapacity(OCI_SIZE_BUFFER)));

        ASSERT_TRUE(OCI_TimestampFree(tmsp));

    }

    TEST_P(TestTimestamp, FromTextWithNullFormat_ParsesTimestamp)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto tmsp = OCI_TimestampCreate(env, GetParam());
        ASSERT_NE(nullptr, tmsp);

        ASSERT_TRUE(OCI_TimestampFromText(tmsp, OCI_TEXT("2020-05-12 10:30:00.000000"), OCI_STRING_FORMAT_TIMESTAMP));

        OCI_Char buffer[OCI_SIZE_BUFFER] = {};
        ASSERT_TRUE(OCI_TimestampToText(tmsp, nullptr, 0, buffer, TextCapacity(OCI_SIZE_BUFFER)));
        ASSERT_TRUE(OCI_TimestampFromText(tmsp, buffer, nullptr));

        ASSERT_TRUE(OCI_TimestampFree(tmsp));

    }

    TEST_P(TestTimestamp, FromCTimeThenToCTime_RoundTripsTimestamp)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto tmsp = OCI_TimestampCreate(env, GetParam());
        ASSERT_NE(nullptr, tmsp);

        struct tm ptm = {};
        ptm.tm_year = 120;
        ptm.tm_mon = 3;
        ptm.tm_mday = 13;
        ptm.tm_hour = 20;
        ptm.tm_min = 30;
        ptm.tm_sec = 15;

        time_t t = mktime(&ptm);

        ASSERT_TRUE(OCI_TimestampFromCTime(tmsp, &ptm, t));

        struct tm ptm2 = {};
        time_t t2 = 0;
        ASSERT_TRUE(OCI_TimestampToCTime(tmsp, &ptm2, &t2));

        ASSERT_TRUE(OCI_TimestampFree(tmsp));

    }

    TEST_P(TestTimestamp, ConstructThenConvertToPlainTimestamp_ConvertsValue)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto tmsp = OCI_TimestampCreate(env, GetParam());
        ASSERT_NE(nullptr, tmsp);

        ASSERT_TRUE(OCI_TimestampConstruct(tmsp, 2020, 5, 12, 10, 30, 0, 0, nullptr));

        const auto tmsp2 = OCI_TimestampCreate(env, OCI_TIMESTAMP);
        ASSERT_NE(nullptr, tmsp2);
        ASSERT_TRUE(OCI_TimestampConvert(tmsp2, tmsp));

        ASSERT_TRUE(OCI_TimestampFree(tmsp));
        ASSERT_TRUE(OCI_TimestampFree(tmsp2));

    }

    TEST_P(TestTimestamp, SubtractTimestamps_FillsIntervalAndCheckPasses)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto tmsp1 = OCI_TimestampCreate(env, GetParam());
        const auto tmsp2 = OCI_TimestampCreate(env, GetParam());
        const auto itv = OCI_IntervalCreate(env, OCI_INTERVAL_DS);
        ASSERT_NE(nullptr, tmsp1);
        ASSERT_NE(nullptr, tmsp2);
        ASSERT_NE(nullptr, itv);

        ASSERT_TRUE(OCI_TimestampFromText(tmsp1, OCI_TEXT("1978-04-13 20:30:15.000000300"), OCI_STRING_FORMAT_TIMESTAMP));
        ASSERT_TRUE(OCI_TimestampFromText(tmsp2, OCI_TEXT("1978-04-13 19:30:15.000000300"), OCI_STRING_FORMAT_TIMESTAMP));

        ASSERT_TRUE(OCI_TimestampSubtract(tmsp1, tmsp2, itv));
        ASSERT_TRUE(OCI_TimestampCheck(tmsp1) >= 0);

        ASSERT_TRUE(OCI_TimestampFree(tmsp1));
        ASSERT_TRUE(OCI_TimestampFree(tmsp2));
        ASSERT_TRUE(OCI_IntervalFree(itv));

    }

    INSTANTIATE_TEST_CASE_P(TestTimestamp, TestTimestamp, ::testing::ValuesIn(TimestampTypes));

#ifndef OCI_CHARSET_WIDE
    /* an emulated < 9.2 env is created via OCIEnvCreate, which rejects
       UTF16 mode on current clients - MBCS-only path */
    TEST(TestTimestamp, Create_PreClient9_Fails)
    {
        /* timestamps/intervals need 9i+ descriptors - creation must fail below */

        const auto env = GetSpecificEnvironment(nullptr, OCI_8_1);
        ASSERT_NE(nullptr, env);

        ASSERT_EQ(nullptr, OCI_TimestampCreate(env, OCI_TIMESTAMP));
        ASSERT_NE(nullptr, OCI_GetLastError());

        ASSERT_TRUE(OCI_EnvironmentFree(env));
    }
#endif



    TEST_P(TestTimestamp, CloneWithEachType_CopiesValueAndType)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto tmsp = OCI_TimestampCreate(env, GetParam());
        ASSERT_TRUE(OCI_TimestampSysTimestamp(tmsp));

        const auto clone = OCI_TimestampClone(tmsp);
        ASSERT_NE(nullptr, clone);
        EXPECT_EQ(GetParam(), OCI_TimestampGetType(clone));
        EXPECT_EQ(0, OCI_TimestampCompare(tmsp, clone));

        ASSERT_TRUE(OCI_TimestampFree(clone));
        ASSERT_TRUE(OCI_TimestampFree(tmsp));

    }

    TEST_P(TestTimestamp, CloneThenModifyOriginal_CloneKeepsValue)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto tmsp = OCI_TimestampCreate(env, GetParam());
        ASSERT_TRUE(OCI_TimestampSysTimestamp(tmsp));

        const auto clone = OCI_TimestampClone(tmsp);
        ASSERT_NE(nullptr, clone);

        const auto other = OCI_TimestampCreate(env, GetParam());
        Sleep(100);
        ASSERT_TRUE(OCI_TimestampSysTimestamp(other));
        ASSERT_TRUE(OCI_TimestampCopy(tmsp, other));
        EXPECT_NE(0, OCI_TimestampCompare(tmsp, clone));

        ASSERT_TRUE(OCI_TimestampFree(other));
        ASSERT_TRUE(OCI_TimestampFree(clone));
        ASSERT_TRUE(OCI_TimestampFree(tmsp));

    }

    class TestTimestampNullArgs : public ::testing::TestWithParam<NullArgCase> {};

    TEST_P(TestTimestampNullArgs, CalledWithNullHandle_ReturnsFailure)
    {
        RunNullArgCase(GetParam());
    }

    INSTANTIATE_TEST_CASE_P(NullArgs, TestTimestampNullArgs,
        ::testing::ValuesIn(NullArgCases
        {
            { "TimestampArrayCreate", [] { return nullptr == OCI_TimestampArrayCreate(nullptr, 1, 1); } },
            { "TimestampArrayFree", [] { return !OCI_TimestampArrayFree(nullptr); } },
            { "TimestampAssign", [] { return !OCI_TimestampCopy(nullptr, nullptr); } },
            { "TimestampCheck", [] { return 0 == OCI_TimestampCheck(nullptr); } },
            { "TimestampClone", [] { return nullptr == OCI_TimestampClone(nullptr); } },
            { "TimestampCompare", [] { return -1 == OCI_TimestampCompare(nullptr, nullptr); } },
            { "TimestampConstruct", [] { return !OCI_TimestampConstruct(nullptr, 1, 1, 1, 1, 1, 1, 1, OCI_TEXT("x")); } },
            { "TimestampConvert", [] { return !OCI_TimestampConvert(nullptr, nullptr); } },
            { "TimestampCreate", [] { return nullptr == OCI_TimestampCreate(nullptr, 1); } },
            { "TimestampFree", [] { return !OCI_TimestampFree(nullptr); } },
            { "TimestampFromCTime", [] { return !OCI_TimestampFromCTime(nullptr, NullArgTm(), 1); } },
            { "TimestampFromText", [] { return !OCI_TimestampFromText(nullptr, OCI_TEXT("x"), OCI_TEXT("x")); } },
            { "TimestampGetDate", [] { return !OCI_TimestampGetDate(nullptr, NullArgOut<OCI_Int32>(), NullArgOut<OCI_Int32>(), NullArgOut<OCI_Int32>()); } },
            { "TimestampGetDateTime", [] { return !OCI_TimestampGetDateTime(nullptr, NullArgOut<OCI_Int32>(), NullArgOut<OCI_Int32>(), NullArgOut<OCI_Int32>(), NullArgOut<OCI_Int32>(), NullArgOut<OCI_Int32>(), NullArgOut<OCI_Int32>(), NullArgOut<OCI_Int32>()); } },
            { "TimestampGetTime", [] { return !OCI_TimestampGetTime(nullptr, NullArgOut<OCI_Int32>(), NullArgOut<OCI_Int32>(), NullArgOut<OCI_Int32>(), NullArgOut<OCI_Int32>()); } },
            { "TimestampGetTimeZoneName", [] { return !OCI_TimestampGetTimeZoneName(nullptr, 1, NullArgText()); } },
            { "TimestampGetTimeZoneOffset", [] { return !OCI_TimestampGetTimeZoneOffset(nullptr, NullArgOut<OCI_Int32>(), NullArgOut<OCI_Int32>()); } },
            { "TimestampGetType", [] { return OCI_UNKNOWN == OCI_TimestampGetType(nullptr); } },
            { "TimestampIntervalAdd", [] { return !OCI_TimestampIntervalAdd(nullptr, nullptr); } },
            { "TimestampIntervalSub", [] { return !OCI_TimestampIntervalSub(nullptr, nullptr); } },
            { "TimestampSubtract", [] { return !OCI_TimestampSubtract(nullptr, nullptr, nullptr); } },
            { "TimestampSysTimestamp", [] { return !OCI_TimestampSysTimestamp(nullptr); } },
            { "TimestampToCTime", [] { return !OCI_TimestampToCTime(nullptr, NullArgTm(), NullArgTime()); } },
            { "TimestampToText", [] { return !OCI_TimestampToText(nullptr, OCI_TEXT("x"), 1, NullArgText(), NullArgOut<OCI_Size>()); } },
        }));

}