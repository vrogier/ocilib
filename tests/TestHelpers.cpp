#include "ocilib_tests.h"

namespace TestCApi
{
    TEST(TestHelpers, BindHelpersOnTimestampAndInterval_BindValues)
    {
        ExecDML(OCI_TEXT("create table TestHelpersTable (id int, ts timestamp, itv interval day to second)"));

        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto con = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, con);

        const auto stmt = OCI_StatementCreate(con);
        ASSERT_NE(nullptr, stmt);

        const auto tmsp = OCI_TimestampCreate(env, OCI_TIMESTAMP);
        const auto itv = OCI_IntervalCreate(env, OCI_INTERVAL_DS);

        ASSERT_NE(nullptr, tmsp);
        ASSERT_NE(nullptr, itv);

        ASSERT_TRUE(OCI_TimestampSysTimestamp(tmsp));
        ASSERT_TRUE(OCI_IntervalSetDaySecond(itv, 1, 2, 3, 4, 0));

        ASSERT_TRUE(OCI_StatementPrepare(stmt, OCI_TEXT("insert into TestHelpersTable values (1, :1, :2)")));
        ASSERT_NE(nullptr, OCI_StatementBindTimestamp(stmt, OCI_TEXT(":1"), tmsp, OCI_BDM_IN));
        ASSERT_NE(nullptr, OCI_StatementBindInterval(stmt, OCI_TEXT(":2"), itv, OCI_BDM_IN));
        ASSERT_TRUE(OCI_StatementExecutePrepared(stmt));

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("select count(*) from TestHelpersTable")));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));
        ASSERT_EQ(1, OCI_ResultsetGetInt32(rs, 0));

        ASSERT_TRUE(OCI_IntervalFree(itv));
        ASSERT_TRUE(OCI_TimestampFree(tmsp));
        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(con));

        ExecDML(OCI_TEXT("drop table TestHelpersTable"));
    }

    TEST(TestHelpers, FetchLongColumn_ReturnsData)
    {
        ExecDML(OCI_TEXT("create table TestHelpersLongTable (id int, content long)"));
        ExecDML(OCI_TEXT("insert into TestHelpersLongTable values (1, 'hello world')"));

        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto con = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, con);

        const auto stmt = OCI_StatementCreate(con);
        ASSERT_NE(nullptr, stmt);

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("select content from TestHelpersLongTable where id = 1")));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));

        const auto lg = OCI_ResultsetGetLong(rs, 0);
        ASSERT_NE(nullptr, lg);
        ASSERT_GT(OCI_LongGetSize(lg), 0u);

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(con));

        ExecDML(OCI_TEXT("drop table TestHelpersLongTable"));
    }
}
