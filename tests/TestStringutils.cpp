#include "ocilib_tests.h"

namespace TestCApi
{
    TEST(TestStringutils, GetStringOnTypedColumns_ConvertsToText)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, conn);

        const auto stmt = OCI_StatementCreate(conn);
        ASSERT_NE(nullptr, stmt);

        ASSERT_TRUE(OCI_EnvironmentSetFormat(env, OCI_FMT_NUMERIC, OCI_TEXT("FM999999")));

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("select 'hello' as str, 123 as num from dual")));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));

        ASSERT_EQ(String(OCI_TEXT("hello")), String(OCI_ResultsetGetString(rs, 0)));
        ASSERT_EQ(String(OCI_TEXT("hello")), String(OCI_ResultsetGetStringByName(rs, OCI_TEXT("STR"))));

        ASSERT_EQ(String(OCI_TEXT("123")), String(OCI_ResultsetGetString(rs, 1)));
        ASSERT_EQ(String(OCI_TEXT("123")), String(OCI_ResultsetGetStringByName(rs, OCI_TEXT("NUM"))));

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

    }

    TEST(TestStringutils, ToStringOnNumberAndDate_FormatsValues)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, conn);

        const auto stmt = OCI_StatementCreate(conn);
        ASSERT_NE(nullptr, stmt);

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("select 123456 as n, to_date('2020-05-12', 'YYYY-MM-DD') as d, 3.14 as f from dual")));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));

        ASSERT_EQ(String(OCI_TEXT("123456")), String(OCI_ResultsetGetString(rs, 0)));
        ASSERT_EQ(String(OCI_TEXT("2020-05-12")), String(OCI_ResultsetGetString(rs, 1)));
        ASSERT_NE(nullptr, OCI_ResultsetGetString(rs, 2));

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

    }

    TEST(TestStringutils, UnicodeAndRawConversions_PreserveData)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, conn);

        const auto stmt = OCI_StatementCreate(conn);
        ASSERT_NE(nullptr, stmt);

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("select 'hello' as s, UTL_RAW.CAST_TO_RAW('world') as r, cast('test' as nvarchar2(50)) as n from dual")));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));

        ASSERT_EQ(String(OCI_TEXT("hello")), String(OCI_ResultsetGetString(rs, 0)));
        ASSERT_TRUE(nullptr != OCI_ResultsetGetString(rs, 1));
        ASSERT_EQ(String(OCI_TEXT("test")), String(OCI_ResultsetGetString(rs, 2)));

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

    }

    TEST(TestStringutils, GetStringOnNumericSubtypes_ConvertsToText)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, conn);

        const auto stmt = OCI_StatementCreate(conn);
        ASSERT_NE(nullptr, stmt);

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("select cast(12 as number(4)) as s, cast(12345 as number(10)) as i, cast(3.14 as binary_float) as f, cast(3.14 as binary_double) as d from dual")));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));

        ASSERT_EQ(String(OCI_TEXT("12")), String(OCI_ResultsetGetString(rs, 0)));
        ASSERT_EQ(String(OCI_TEXT("12345")), String(OCI_ResultsetGetString(rs, 1)));
        ASSERT_NE(nullptr, OCI_ResultsetGetString(rs, 2));
        ASSERT_NE(nullptr, OCI_ResultsetGetString(rs, 3));

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

    }

    TEST(TestStringutils, BindStringThenGetString_RoundTripsText)
    {
        ExecDML(OCI_TEXT("drop table TestStringutilsData"));
        ExecDML(OCI_TEXT("create table TestStringutilsData (value varchar2(50))"));

        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, conn);

        const auto insertStmt = OCI_StatementCreate(conn);
        ASSERT_NE(nullptr, insertStmt);

        OCI_Char value[50] = OCI_TEXT("bound value");
        ASSERT_TRUE(OCI_StatementPrepare(insertStmt, OCI_TEXT("insert into TestStringutilsData values (:1)")));
        ASSERT_NE(nullptr, OCI_StatementBindString(insertStmt, OCI_TEXT(":1"), value, 49, OCI_BDM_IN));
        ASSERT_TRUE(OCI_StatementExecutePrepared(insertStmt));

        ASSERT_TRUE(OCI_StatementFree(insertStmt));

        const auto selectStmt = OCI_StatementCreate(conn);
        ASSERT_NE(nullptr, selectStmt);

        ASSERT_TRUE(OCI_StatementExecute(selectStmt, OCI_TEXT("select value from TestStringutilsData")));

        const auto rs = OCI_StatementGetResultset(selectStmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));

        ASSERT_EQ(String(OCI_TEXT("bound value")), String(OCI_ResultsetGetString(rs, 0)));

        ASSERT_TRUE(OCI_StatementFree(selectStmt));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

        ExecDML(OCI_TEXT("drop table TestStringutilsData"));
    }

    /* --- public-API coverage of the dropped OcilibString* internals:
       OCI_StatementParseFormat / OCI_ResultsetGetString / OCI_ColumnGetSqlType /
       OCI_ColumnGetFullSqlType exercise OcilibStringAddToBuffer /
       OcilibStringRequestBuffer / OcilibStringGetTypeName /
       OcilibStringGetFullTypeName / OcilibStringTranslate ---
       through the public surface --- */

    TEST(TestStringutils, ParseFmtStringOnStatement_AppendsToBuffer)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, conn);

        const auto stmt = OCI_StatementCreate(conn);
        ASSERT_NE(nullptr, stmt);

        /* OCI_StatementParseFormat formats SQL values -> OcilibParseFmt +
           OcilibStringAddToBuffer / OcilibStringRequestBuffer paths */
        ASSERT_TRUE(OCI_StatementParseFormat(stmt, OCI_TEXT("select %i as n, %s as s from dual"), 42, OCI_TEXT("test")));
        ASSERT_TRUE(OCI_StatementExecutePrepared(stmt));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));
        ASSERT_EQ(42, OCI_ResultsetGetInt32(rs, 0));
        ASSERT_EQ(String(OCI_TEXT("test")), String(OCI_ResultsetGetString(rs, 1)));

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(conn));
    }

    TEST(TestStringutils, GetSQLTypeNameOnColumns_ReturnsNames)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        ExecDML(OCI_TEXT("drop table TestStrTypeTbl"));
        ExecDML(OCI_TEXT("create table TestStrTypeTbl (num number, str varchar2(30), rawc raw(8), dt date)"));

        const auto conn = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, conn);

        const auto stmt = OCI_StatementCreate(conn);
        ASSERT_NE(nullptr, stmt);
        ASSERT_TRUE(OCI_StatementPrepare(stmt, OCI_TEXT("select * from TestStrTypeTbl")));
        ASSERT_TRUE(OCI_StatementExecutePrepared(stmt));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);

        /* OcilibStringGetTypeName / OcilibStringGetFullTypeName via public
           column getters */
        OCI_Column* colNum = OCI_ResultsetGetColumn(rs, 0);
        OCI_Column* colStr = OCI_ResultsetGetColumn(rs, 1);
        ASSERT_NE(nullptr, colNum);
        ASSERT_NE(nullptr, colStr);
        ASSERT_NE(nullptr, OCI_ColumnGetSqlType(colNum));
        ASSERT_NE(nullptr, OCI_ColumnGetSqlType(colStr));

        OCI_Char fullBuf[128] = { 0 };
        ASSERT_NE(0u, OCI_ColumnGetFullSqlType(colNum, fullBuf, (OCI_UInt32)sizeof(fullBuf) / sizeof(OCI_Char)));

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(conn));
        ExecDML(OCI_TEXT("drop table TestStrTypeTbl"));
    }
}
