#include "ocilib_tests.h"

namespace TestCApi
{
    TEST(TestMemory, SetThenGetPrefetchMemory_RoundTripsSize)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, conn);

        const auto stmt = OCI_StatementCreate(conn);
        ASSERT_NE(nullptr, stmt);

        ExecDML(OCI_TEXT("drop table TestMemoryPrefetch"));
        ExecDML(OCI_TEXT("create table TestMemoryPrefetch (id number)"));
        ExecDML(OCI_TEXT("insert into TestMemoryPrefetch values (1)"));

        ASSERT_TRUE(OCI_StatementSetPrefetchMemory(stmt, 8192));
        ASSERT_EQ(8192u, OCI_StatementGetPrefetchMemory(stmt));

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("select * from TestMemoryPrefetch")));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));
        ASSERT_EQ(1, OCI_ResultsetGetInt32(rs, 0));

        ExecDML(OCI_TEXT("drop table TestMemoryPrefetch"));

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

    }
}
