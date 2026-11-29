#include "ocilib_tests.h"

namespace TestCApi
{
    TEST(TestException, ConnectWithBadCredentials_RaisesError)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        /* the error must be inspected before freeing the auth handle:
           entering any other API resets the thread error */

        auto* auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);
        ASSERT_TRUE(OCI_AuthInfoSetCredentials(auth, USR, PWD_WRONG));

        const auto conn = OCI_ConnectionCreate(auth, DBS);
        ASSERT_EQ(nullptr, conn);

        const auto err = OCI_GetLastError();
        ASSERT_NE(nullptr, err);

        ASSERT_NE(nullptr, OCI_ErrorGetString(err));
        ASSERT_NE(0u, (OCI_UInt32) OCI_ErrorGetCategory(err));
        ASSERT_NE(0, OCI_ErrorGetCode(err));

        OCI_AuthInfoFree(auth);

    }

    TEST(TestException, ExecuteInvalidSql_RaisesError)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, conn);

        const auto stmt = OCI_StatementCreate(conn);
        ASSERT_NE(nullptr, stmt);

        ASSERT_FALSE(OCI_StatementExecute(stmt, OCI_TEXT("select * from non_existent_table_for_exception_test")));

        const auto err = OCI_GetLastError();
        ASSERT_NE(nullptr, err);

        ASSERT_NE(nullptr, OCI_ErrorGetString(err));
        ASSERT_EQ(conn, OCI_ErrorGetConnection(err));
        ASSERT_EQ(env, OCI_HandleGetEnvironment(err));
        ASSERT_EQ(stmt, OCI_ErrorGetStatement(err));
        ASSERT_NE(nullptr, OCI_ErrorGetLocation(err));

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

    }
}