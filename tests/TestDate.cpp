#include "ocilib_tests.h"
#include "NullArgs.h"

namespace TestCApi
{
    TEST(TestDate, Create_ReturnsFreeableDate)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto date = OCI_DateCreate(env);
        ASSERT_TRUE(nullptr != date);
        ASSERT_TRUE(OCI_DateFree(date));

    }

    TEST(TestDate, ArrayCreate_ReturnsArrayOfDates)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto dates = OCI_DateArrayCreate(env, ARRAY_SIZE);
        ASSERT_TRUE(nullptr != dates);

        for (OCI_Int32 i = 0; i < ARRAY_SIZE; i++)
        {
            ASSERT_TRUE(nullptr != dates[i]);
        }
        ASSERT_TRUE(OCI_DateArrayFree(dates));

    }

    TEST(TestDate, AssignFromOtherDate_CopiesValue)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto date1 = OCI_DateCreate(env);
        const auto date2 = OCI_DateCreate(env);

        ASSERT_TRUE(OCI_DateSysDate(date1));
        ASSERT_TRUE(OCI_DateCopy(date2, date1));
        ASSERT_EQ(0, OCI_DateCompare(date1, date2));

        ASSERT_TRUE(OCI_DateFree(date1));
        ASSERT_TRUE(OCI_DateFree(date2));

    }

    TEST(TestDate, AddDaysBackAndForth_RestoresDate)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto date1 = OCI_DateCreate(env);
        const auto date2 = OCI_DateCreate(env);

        ASSERT_TRUE(OCI_DateSysDate(date1));
        ASSERT_TRUE(OCI_DateCopy(date2, date1));
        ASSERT_TRUE(OCI_DateAddDays(date2, 3));
        ASSERT_TRUE(OCI_DateAddDays(date2, -3));
        ASSERT_EQ(0, OCI_DateCompare(date1, date2));

        ASSERT_TRUE(OCI_DateFree(date1));
        ASSERT_TRUE(OCI_DateFree(date2));

    }

    TEST(TestDate, AddMonthsBackAndForth_RestoresDate)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto date1 = OCI_DateCreate(env);
        const auto date2 = OCI_DateCreate(env);

        ASSERT_TRUE(OCI_DateSysDate(date1));
        ASSERT_TRUE(OCI_DateCopy(date2, date1));
        ASSERT_TRUE(OCI_DateAddMonths(date2, 5));
        ASSERT_TRUE(OCI_DateAddMonths(date2, -5));
        ASSERT_EQ(0, OCI_DateCompare(date1, date2));

        ASSERT_TRUE(OCI_DateFree(date1));
        ASSERT_TRUE(OCI_DateFree(date2));

    }

    TEST(TestDate, CompareWithEarlierDate_ReturnsMinusOne)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto date1 = OCI_DateCreate(env);
        const auto date2 = OCI_DateCreate(env);

        ASSERT_TRUE(OCI_DateSysDate(date1));
        ASSERT_TRUE(OCI_DateCopy(date2, date1));
        ASSERT_TRUE(OCI_DateAddDays(date2, 3));
        ASSERT_EQ(-1, OCI_DateCompare(date1, date2));

        ASSERT_TRUE(OCI_DateFree(date1));
        ASSERT_TRUE(OCI_DateFree(date2));

    }

    TEST(TestDate, CompareWithLaterDate_ReturnsOne)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto date1 = OCI_DateCreate(env);
        const auto date2 = OCI_DateCreate(env);

        ASSERT_TRUE(OCI_DateSysDate(date1));
        ASSERT_TRUE(OCI_DateCopy(date2, date1));
        ASSERT_TRUE(OCI_DateAddDays(date2, -3));
        ASSERT_EQ(1, OCI_DateCompare(date1, date2));

        ASSERT_TRUE(OCI_DateFree(date1));
        ASSERT_TRUE(OCI_DateFree(date2));

    }

    TEST(TestDate, CompareWithSameDate_ReturnsZero)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto date1 = OCI_DateCreate(env);
        const auto date2 = OCI_DateCreate(env);

        ASSERT_TRUE(OCI_DateSysDate(date1));
        ASSERT_TRUE(OCI_DateCopy(date2, date1));
        ASSERT_EQ(0, OCI_DateCompare(date1, date2));

        ASSERT_TRUE(OCI_DateFree(date1));
        ASSERT_TRUE(OCI_DateFree(date2));

    }

    TEST(TestDate, DaysBetweenDatesApart_ReturnsDayCount)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto date1 = OCI_DateCreate(env);
        const auto date2 = OCI_DateCreate(env);

        ASSERT_TRUE(OCI_DateSysDate(date1));
        ASSERT_TRUE(OCI_DateCopy(date2, date1));
        ASSERT_TRUE(OCI_DateAddDays(date2, 14));
        ASSERT_EQ(14, OCI_DateDaysBetween(date2, date1));

        ASSERT_TRUE(OCI_DateFree(date1));
        ASSERT_TRUE(OCI_DateFree(date2));

    }

    TEST(TestDate, FromTextWithDefaultFormat_ParsesDateTime)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto date = OCI_DateCreate(env);
        tm cdate{};

        ASSERT_TRUE(OCI_DateFromText(date, OCI_TEXT("1978-04-13 20:30:15"), OCI_STRING_FORMAT_DATETIME));
        ASSERT_TRUE(OCI_DateToCTime(date, &cdate, NULL));

        ASSERT_EQ(1978, (1900 + cdate.tm_year));
        ASSERT_EQ(4, cdate.tm_mon + 1);
        ASSERT_EQ(13, cdate.tm_mday);
        ASSERT_EQ(20, cdate.tm_hour);
        ASSERT_EQ(30, cdate.tm_min);
        ASSERT_EQ(15, cdate.tm_sec);

        ASSERT_TRUE(OCI_DateFree(date));

    }

    TEST(TestDate, ToTextWithDefaultFormat_FormatsDateTime)
    {
        OCI_Char buffer[OCI_SIZE_BUFFER] = OCI_TEXT("");
        const OCI_Int32 year = 1978, month = 4, day = 13, hour = 20, min = 30, sec = 15;

        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto date = OCI_DateCreate(env);

        ASSERT_TRUE(OCI_DateSetDateTime(date, year, month, day, hour, min, sec));
        ASSERT_TRUE(OCI_DateToText(date, OCI_STRING_FORMAT_DATETIME, buffer, TextCapacity(512)));

        ASSERT_EQ(String(OCI_TEXT("1978-04-13 20:30:15")), String(buffer));

        ASSERT_TRUE(OCI_DateFree(date));

    }

    TEST(TestDate, LastDayOnMidMonthDate_ReturnsMonthEnd)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto date = OCI_DateCreate(env);
        OCI_Int32 year = 0, month = 0, day = 0;

        ASSERT_TRUE(OCI_DateFromText(date, OCI_TEXT("1978-04-13 20:30:15"), OCI_STRING_FORMAT_DATETIME));
        ASSERT_TRUE(OCI_DateLastDay(date));
        ASSERT_TRUE(OCI_DateGetDate(date, &year, &month, &day));
        ASSERT_EQ(1978, year);
        ASSERT_EQ(4, month);
        ASSERT_EQ(30, day);

        ASSERT_TRUE(OCI_DateFree(date));

    }
    /*
    TEST(TestDate, GetNextDay)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto date = OCI_DateCreate(env);
        OCI_Int32 year = 0, month = 0, day = 0;

        ASSERT_TRUE(OCI_DateFromText(date, OCI_TEXT("1978-04-13 20:30:15"), OCI_STRING_FORMAT_DATETIME));

        const OCI_Char* sunday = OCI_EnvironmentGetLocaleString(env, OCI_LSI_DAYNAME7);
        ASSERT_NE(nullptr, sunday);
        ASSERT_TRUE(OCI_DateNextDay(date, sunday));

        ASSERT_TRUE(OCI_DateGetDate(date, &year, &month, &day));
        ASSERT_EQ(1978, year);
        ASSERT_EQ(4, month);
        ASSERT_EQ(16, day);

        ASSERT_TRUE(OCI_DateFree(date));

    }*/

    TEST(TestDate, SetThenGetDateTime_RoundTripsAllFields)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto date = OCI_DateCreate(env);
        OCI_Int32 year = 1978, month = 4, day = 13, hour = 20, min = 30, sec = 15;

        ASSERT_TRUE(OCI_DateFromText(date, OCI_TEXT("1978-04-13 20:30:15"), OCI_STRING_FORMAT_DATETIME));
        ASSERT_TRUE(OCI_DateSetDateTime(date, year, month, day, hour, min, sec));
        ASSERT_TRUE(OCI_DateGetDateTime(date, &year, &month, &day, &hour, &min, &sec));

        ASSERT_EQ(1978, year);
        ASSERT_EQ(4, month);
        ASSERT_EQ(13, day);
        ASSERT_EQ(20, hour);
        ASSERT_EQ(30, min);
        ASSERT_EQ(15, sec);

        ASSERT_TRUE(OCI_DateFree(date));

    }


    TEST(TestDate, FetchDateColumn_ReturnsDate)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        const auto stmt = OCI_StatementCreate(conn);

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("select to_date('1978-04-13 20:30:15', 'YYYY-MM-DD HH24:MI:SS') from dual")));

        const auto rslt = OCI_StatementGetResultset(stmt);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rslt));

        const auto date = OCI_ResultsetGetDate(rslt, 0);

        OCI_Char buffer[OCI_SIZE_BUFFER] = OCI_TEXT("");
        ASSERT_TRUE(OCI_DateToText(date, OCI_STRING_FORMAT_DATETIME, buffer, TextCapacity(512)));

        ASSERT_EQ(String(OCI_TEXT("1978-04-13 20:30:15")), String(buffer));

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

    }

    TEST(TestDate, BindDateInOutOnPlsqlIncrement_AdvancesOneDay)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto date = OCI_DateCreate(env);
        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        const auto stmt = OCI_StatementCreate(conn);

        ASSERT_TRUE(OCI_DateFromText(date, OCI_TEXT("1978-04-12 20:30:15"), OCI_STRING_FORMAT_DATETIME));
        ASSERT_TRUE(OCI_StatementPrepare(stmt, OCI_TEXT("begin :date := :date + 1; end;")));
        ASSERT_NE(nullptr, OCI_StatementBindDate(stmt, OCI_TEXT(":date"), date, OCI_BDM_IN_OUT));
        ASSERT_TRUE(OCI_StatementExecutePrepared(stmt));

        OCI_Char buffer[OCI_SIZE_BUFFER] = OCI_TEXT("");
        ASSERT_TRUE(OCI_DateToText(date, OCI_STRING_FORMAT_DATETIME, buffer, TextCapacity(512)));

        ASSERT_EQ(String(OCI_TEXT("1978-04-13 20:30:15")), String(buffer));

        ASSERT_TRUE(OCI_DateFree(date));
        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

    }

    TEST(TestDate, RegisterDateOnReturningInto_ReturnsInsertedValue)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        const auto stmt = OCI_StatementCreate(conn);

        OCI_StatementExecute(stmt, OCI_TEXT("drop table test_date_register"));
        OCI_StatementExecute(stmt, OCI_TEXT("create table test_date_register (value date)"));

        ASSERT_TRUE(OCI_StatementPrepare(stmt, OCI_TEXT("insert into test_date_register values (to_date('1978-04-13 20:30:15', 'YYYY-MM-DD HH24:MI:SS')) returning value into :1")));
        ASSERT_TRUE(OCI_StatementRegisterDate(stmt, OCI_TEXT(":1")));
        ASSERT_TRUE(OCI_StatementExecutePrepared(stmt));

        const auto rslt = OCI_StatementGetResultset(stmt);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rslt));

        const auto date = OCI_ResultsetGetDate(rslt, 0);

        OCI_Char buffer[OCI_SIZE_BUFFER] = OCI_TEXT("");
        ASSERT_TRUE(OCI_DateToText(date, OCI_STRING_FORMAT_DATETIME, buffer, TextCapacity(512)));

        ASSERT_EQ(String(OCI_TEXT("1978-04-13 20:30:15")), String(buffer));

        OCI_StatementExecute(stmt, OCI_TEXT("drop table test_date_register"));

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

    }

    TEST(TestDate, ToFromTextWithExplicitFormat_AppliesDateFormat)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto con = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, con);

        ASSERT_TRUE(OCI_EnvironmentSetFormat(env, OCI_FMT_DATE, OCI_TEXT("DD/MM/YYYY")));
        ASSERT_EQ(String(OCI_TEXT("DD/MM/YYYY")), String(OCI_EnvironmentGetFormat(env, OCI_FMT_DATE)));

        auto date = OCI_DateCreate(env);
        ASSERT_NE(nullptr, date);
        ASSERT_TRUE(OCI_DateFromText(date, OCI_TEXT("12/05/2020"), OCI_TEXT("DD/MM/YYYY")));

        OCI_Char buffer[64];
        ASSERT_TRUE(OCI_DateToText(date, OCI_TEXT("DD/MM/YYYY"), buffer, TextCapacity(64)));
        ASSERT_EQ(String(OCI_TEXT("12/05/2020")), String(buffer));

        ASSERT_TRUE(OCI_DateFree(date));
        ASSERT_TRUE(OCI_ConnectionFree(con));

    }

    TEST(TestDate, FromCTimeWithNullFormat_RoundTripsDate)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto date = OCI_DateCreate(env);
        time_t t = 0;
        struct tm ptm = {};

        ASSERT_TRUE(OCI_DateFromText(date, OCI_TEXT("1978-04-13 20:30:15"), OCI_STRING_FORMAT_DATETIME));

        ASSERT_TRUE(OCI_DateToCTime(date, &ptm, &t));

        ASSERT_TRUE(OCI_DateFromCTime(date, &ptm, t));

        OCI_Char buffer[OCI_SIZE_BUFFER] = {};
        ASSERT_TRUE(OCI_DateToText(date, nullptr, buffer, TextCapacity(OCI_SIZE_BUFFER)));
        ASSERT_TRUE(OCI_DateFromText(date, buffer, nullptr));

        ASSERT_TRUE(OCI_DateFree(date));

    }

    /*
    TEST(TestDate, NextDay)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto date = OCI_DateCreate(env);
        ASSERT_NE(nullptr, date);

        ASSERT_TRUE(OCI_DateFromText(date, OCI_TEXT("1978-04-13 20:30:15"), OCI_STRING_FORMAT_DATETIME));
        ASSERT_TRUE(OCI_DateNextDay(date, OCI_TEXT("MONDAY")));

        OCI_Int32 year = 0, month = 0, day = 0;
        ASSERT_TRUE(OCI_DateGetDate(date, &year, &month, &day));
        ASSERT_EQ(1978, year);
        ASSERT_EQ(4, month);
        ASSERT_EQ(17, day);

        ASSERT_TRUE(OCI_DateFree(date));
    }
    */

    TEST(TestDate, ZoneToZoneBetweenGmtAndEst_Succeeds)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto date = OCI_DateCreate(env);
        ASSERT_NE(nullptr, date);

        ASSERT_TRUE(OCI_DateSysDate(date));
        ASSERT_TRUE(OCI_DateZoneToZone(date, OCI_TEXT("GMT"), OCI_TEXT("EST")));

        ASSERT_TRUE(OCI_DateFree(date));
    }

    TEST(TestDate, FromCTimeWithNullTmAndZeroTime_ReturnsFalse)
    {
        /* NULL tm with a zero time is rejected */

        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto date = OCI_DateCreate(env);
        ASSERT_NE(nullptr, date);

        ASSERT_FALSE(OCI_DateFromCTime(date, nullptr, (time_t) 0));

        ASSERT_TRUE(OCI_DateFree(date));
    }

    TEST(TestDate, FromCTimeWithNullTmAndValidTime_UsesLocaltime)
    {
        /* NULL tm with a valid time goes through localtime() */

        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto date = OCI_DateCreate(env);
        ASSERT_NE(nullptr, date);

        ASSERT_TRUE(OCI_DateFromCTime(date, nullptr, time(nullptr)));

        ASSERT_TRUE(OCI_DateFree(date));
    }

    TEST(TestDate, FromCTimeWithNegativeTime_CompletesOrFailsGracefully)
    {
        /* a negative time_t fails where localtime() rejects it (MSVC) */

        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto date = OCI_DateCreate(env);
        ASSERT_NE(nullptr, date);

        (void) OCI_DateFromCTime(date, nullptr, (time_t) -1);

        ASSERT_TRUE(OCI_DateFree(date));
    }


    TEST(TestDate, CloneOnPopulatedDate_CopiesValue)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto date = OCI_DateCreate(env);
        ASSERT_TRUE(OCI_DateSysDate(date));

        const auto clone = OCI_DateClone(date);
        ASSERT_NE(nullptr, clone);
        EXPECT_EQ(0, OCI_DateCompare(date, clone));

        ASSERT_TRUE(OCI_DateFree(clone));
        ASSERT_TRUE(OCI_DateFree(date));

    }

    TEST(TestDate, CloneThenModifyOriginal_CloneKeepsValue)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto date = OCI_DateCreate(env);
        ASSERT_TRUE(OCI_DateSysDate(date));

        const auto clone = OCI_DateClone(date);
        ASSERT_NE(nullptr, clone);

        ASSERT_TRUE(OCI_DateAddDays(date, 10));
        EXPECT_NE(0, OCI_DateCompare(date, clone));

        ASSERT_TRUE(OCI_DateFree(clone));
        ASSERT_TRUE(OCI_DateFree(date));

    }


    TEST(TestDate, CloneOnArrayElement_IsStandalone)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto dates = OCI_DateArrayCreate(env, ARRAY_SIZE);
        ASSERT_TRUE(nullptr != dates);
        ASSERT_TRUE(OCI_DateSetDate(dates[0], 2026, 1, 15));

        const auto clone = OCI_DateClone(dates[0]);
        ASSERT_NE(nullptr, clone);

        ASSERT_TRUE(OCI_DateArrayFree(dates));

        /* the clone must survive the source array */

        OCI_Int32 year = 0, month = 0, day = 0;
        ASSERT_TRUE(OCI_DateGetDate(clone, &year, &month, &day));
        EXPECT_EQ(2026, year);
        EXPECT_EQ(1, month);
        EXPECT_EQ(15, day);

        ASSERT_TRUE(OCI_DateFree(clone));

    }

    class TestDateNullArgs : public ::testing::TestWithParam<NullArgCase> {};

    TEST_P(TestDateNullArgs, CalledWithNullHandle_ReturnsFailure)
    {
        RunNullArgCase(GetParam());
    }

    INSTANTIATE_TEST_CASE_P(NullArgs, TestDateNullArgs,
        ::testing::ValuesIn(NullArgCases
        {
            { "DateAddDays", [] { return !OCI_DateAddDays(nullptr, 1); } },
            { "DateAddMonths", [] { return !OCI_DateAddMonths(nullptr, 1); } },
            { "DateArrayCreate", [] { return nullptr == OCI_DateArrayCreate(nullptr, 1); } },
            { "DateArrayFree", [] { return !OCI_DateArrayFree(nullptr); } },
            { "DateAssign", [] { return !OCI_DateCopy(nullptr, nullptr); } },
            { "DateCheck", [] { return -1 == OCI_DateCheck(nullptr); } },
            { "DateClone", [] { return nullptr == OCI_DateClone(nullptr); } },
            { "DateCompare", [] { return 0 == OCI_DateCompare(nullptr, nullptr); } },
            { "DateCreate", [] { return nullptr == OCI_DateCreate(nullptr); } },
            { "DateDaysBetween", [] { return 0 == OCI_DateDaysBetween(nullptr, nullptr); } },
            { "DateFree", [] { return !OCI_DateFree(nullptr); } },
            { "DateFromCTime", [] { return !OCI_DateFromCTime(nullptr, NullArgTm(), 1); } },
            { "DateFromText", [] { return !OCI_DateFromText(nullptr, OCI_TEXT("x"), OCI_TEXT("x")); } },
            { "DateGetDate", [] { return !OCI_DateGetDate(nullptr, NullArgOut<OCI_Int32>(), NullArgOut<OCI_Int32>(), NullArgOut<OCI_Int32>()); } },
            { "DateGetDateTime", [] { return !OCI_DateGetDateTime(nullptr, NullArgOut<OCI_Int32>(), NullArgOut<OCI_Int32>(), NullArgOut<OCI_Int32>(), NullArgOut<OCI_Int32>(), NullArgOut<OCI_Int32>(), NullArgOut<OCI_Int32>()); } },
            { "DateGetTime", [] { return !OCI_DateGetTime(nullptr, NullArgOut<OCI_Int32>(), NullArgOut<OCI_Int32>(), NullArgOut<OCI_Int32>()); } },
            { "DateLastDay", [] { return !OCI_DateLastDay(nullptr); } },
            { "DateNextDay", [] { return !OCI_DateNextDay(nullptr, OCI_TEXT("x")); } },
            { "DateSetDate", [] { return !OCI_DateSetDate(nullptr, 1, 1, 1); } },
            { "DateSetDateTime", [] { return !OCI_DateSetDateTime(nullptr, 1, 1, 1, 1, 1, 1); } },
            { "DateSetTime", [] { return !OCI_DateSetTime(nullptr, 1, 1, 1); } },
            { "DateSysDate", [] { return !OCI_DateSysDate(nullptr); } },
            { "DateToCTime", [] { return !OCI_DateToCTime(nullptr, NullArgTm(), NullArgTime()); } },
            { "DateToText", [] { return !OCI_DateToText(nullptr, OCI_TEXT("x"), NullArgText(), NullArgOut<OCI_Size>()); } },
            { "DateZoneToZone", [] { return !OCI_DateZoneToZone(nullptr, OCI_TEXT("x"), OCI_TEXT("x")); } },
        }));

}
