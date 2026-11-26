#include "ocilib_tests.h"

namespace TestCApi
{
    TEST(TestRowId, FetchRowidColumn_ReturnsRowid)
    {
        ExecDML(OCI_TEXT("create table TestRowIdFetch(code int, name varchar2(50))"));
        ExecDML(OCI_TEXT("truncate table TestRowIdFetch"));
        ExecDML(OCI_TEXT("insert into TestRowIdFetch values (1, 'name 1')"));
        ExecDML(OCI_TEXT("insert into TestRowIdFetch values (2, 'name 2')"));

        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, conn);

        OCI_Char rowid1[OCI_SIZE_ROWID + 1] = OCI_TEXT("");
        OCI_Char rowid2[OCI_SIZE_ROWID + 1] = OCI_TEXT("");

        ASSERT_TRUE(OCI_ConnectionImmediate(conn, OCI_TEXT("select rowid from TestRowIdFetch where code = 1"), OCI_ARG_TEXT, rowid1));
        ASSERT_TRUE(OCI_ConnectionImmediate(conn, OCI_TEXT("select rowid from TestRowIdFetch where code = 2"), OCI_ARG_TEXT, rowid2));

        ASSERT_TRUE(String(rowid1).length() > 0);
        ASSERT_TRUE(String(rowid2).length() > 0);

        ASSERT_NE(String(rowid1), String(rowid2));

        ASSERT_TRUE(OCI_ConnectionFree(conn));

        ExecDML(OCI_TEXT("drop table TestRowIdFetch"));
    }

    TEST(TestRowId, BindRowid_BindsValue)
    {
        ExecDML(OCI_TEXT("create table TestRowIdBind(code int, name varchar2(50))"));
        ExecDML(OCI_TEXT("truncate table TestRowIdBind"));
        ExecDML(OCI_TEXT("insert into TestRowIdBind values (1, 'name 1')"));
        ExecDML(OCI_TEXT("insert into TestRowIdBind values (2, 'name 2')"));

        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, conn);

        const auto stmt = OCI_StatementCreate(conn);
        ASSERT_NE(nullptr, stmt);

        OCI_Char rowid[OCI_SIZE_ROWID + 1] = OCI_TEXT("");

        ASSERT_TRUE(OCI_ConnectionImmediate(conn, OCI_TEXT("select rowid from TestRowIdBind where code = 2"), OCI_ARG_TEXT, rowid));

        ASSERT_TRUE(String(rowid).length() > 0);

        ASSERT_TRUE(OCI_StatementPrepare(stmt, OCI_TEXT("select code, name, rowid from TestRowIdBind where rowid = :id")));
        ASSERT_NE(nullptr, OCI_StatementBindString(stmt, OCI_TEXT(":id"), rowid, OCI_SIZE_ROWID, OCI_BDM_IN));
        ASSERT_TRUE(OCI_StatementExecutePrepared(stmt));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);

        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));

        ASSERT_EQ(2, OCI_ResultsetGetInt32(rs, 0));
        ASSERT_EQ(String(OCI_TEXT("name 2")), OCI_ResultsetGetString(rs, 1));

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

        ExecDML(OCI_TEXT("drop table TestRowIdBind"));
    }
}