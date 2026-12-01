#include "ocilib_tests.h"
#include "TestFeatures.h"

using namespace ocilib;

namespace TestCppApi
{
    /* SQL BOOLEAN columns (Oracle 23ai) */

    class TestBooleanCpp : public ::testing::Test
    {
    protected:

        static void SetUpTestCase()
        {
            if (FeatureAvailableCaps(OCI_FEATURE_SQL_BOOLEAN))
            {
                ExecDML(OCI_TEXT("CREATE TABLE TestBooleanCpp_Tab (id NUMBER, flag BOOLEAN)"));
                ExecDML(OCI_TEXT("INSERT INTO TestBooleanCpp_Tab VALUES (1, TRUE)"));
                ExecDML(OCI_TEXT("INSERT INTO TestBooleanCpp_Tab VALUES (2, FALSE)"));
                ExecDML(OCI_TEXT("INSERT INTO TestBooleanCpp_Tab VALUES (3, NULL)"));
            }
        }

        static void TearDownTestCase()
        {
            if (FeatureAvailableCaps(OCI_FEATURE_SQL_BOOLEAN))
            {
                ExecDML(OCI_TEXT("DROP TABLE TestBooleanCpp_Tab PURGE"));
            }
        }
    };

    TEST_F(TestBooleanCpp, GetBoolByIndex_ReturnsTrueFalseAndNull)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        SKIP_IF_FEATURE_UNAVAILABLE(env, &con, OCI_FEATURE_SQL_BOOLEAN);

        auto stmt = Statement(con);
        stmt.Execute(OCI_TEXT("SELECT flag FROM TestBooleanCpp_Tab ORDER BY id"));

        auto rs = stmt.GetResultset();

        ASSERT_TRUE(rs.Next());
        EXPECT_TRUE(rs.Get<bool>(0));
        EXPECT_FALSE(rs.IsColumnNull(0));

        ASSERT_TRUE(rs.Next());
        EXPECT_FALSE(rs.Get<bool>(0));
        EXPECT_FALSE(rs.IsColumnNull(0));

        ASSERT_TRUE(rs.Next());
        EXPECT_FALSE(rs.Get<bool>(0));
        EXPECT_TRUE(rs.IsColumnNull(0));

        EXPECT_FALSE(rs.Next());
    }

    TEST_F(TestBooleanCpp, GetBoolByName_ReturnsTrueFalseAndNull)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        SKIP_IF_FEATURE_UNAVAILABLE(env, &con, OCI_FEATURE_SQL_BOOLEAN);

        auto stmt = Statement(con);
        stmt.Execute(OCI_TEXT("SELECT flag FROM TestBooleanCpp_Tab ORDER BY id"));

        auto rs = stmt.GetResultset();

        ASSERT_TRUE(rs.Next());
        EXPECT_TRUE(rs.Get<bool>(OCI_TEXT("flag")));
        EXPECT_FALSE(rs.IsColumnNull(OCI_TEXT("flag")));

        ASSERT_TRUE(rs.Next());
        EXPECT_FALSE(rs.Get<bool>(OCI_TEXT("flag")));
        EXPECT_FALSE(rs.IsColumnNull(OCI_TEXT("flag")));

        ASSERT_TRUE(rs.Next());
        EXPECT_FALSE(rs.Get<bool>(OCI_TEXT("flag")));
        EXPECT_TRUE(rs.IsColumnNull(OCI_TEXT("flag")));
    }

    TEST_F(TestBooleanCpp, GetBoolOptional_NullRowReturnsNullopt)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        SKIP_IF_FEATURE_UNAVAILABLE(env, &con, OCI_FEATURE_SQL_BOOLEAN);

        auto stmt = Statement(con);
        stmt.Execute(OCI_TEXT("SELECT flag FROM TestBooleanCpp_Tab ORDER BY id"));

        auto rs = stmt.GetResultset();

        ASSERT_TRUE(rs.Next());
        EXPECT_TRUE(rs.GetOptional<bool>(0).value_or(false));

        ASSERT_TRUE(rs.Next());
        ASSERT_TRUE(rs.GetOptional<bool>(0).has_value());
        EXPECT_FALSE(rs.GetOptional<bool>(0).value());

        ASSERT_TRUE(rs.Next());
        EXPECT_FALSE(rs.GetOptional<bool>(0).has_value());
    }

    TEST_F(TestBooleanCpp, BindBoolToSqlColumn_RoundTrips)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        SKIP_IF_FEATURE_UNAVAILABLE(env, &con, OCI_FEATURE_SQL_BOOLEAN);

        auto stmt = Statement(con);
        bool flag = true;

        stmt.Prepare(OCI_TEXT("INSERT INTO TestBooleanCpp_Tab VALUES (10, :flag)"));
        stmt.Bind<bool>(OCI_TEXT(":flag"), flag, BindInfo::In);
        stmt.ExecutePrepared();

        auto verify = Statement(con);
        verify.Execute(OCI_TEXT("SELECT flag FROM TestBooleanCpp_Tab WHERE id = 10"));

        auto rs = verify.GetResultset();
        ASSERT_TRUE(rs.Next());
        EXPECT_TRUE(rs.Get<bool>(0));

        ExecDML(OCI_TEXT("DELETE FROM TestBooleanCpp_Tab WHERE id = 10"));
    }

    TEST_F(TestBooleanCpp, BindBoolArrayToSqlColumn_RoundTrips)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        SKIP_IF_FEATURE_UNAVAILABLE(env, &con, OCI_FEATURE_SQL_BOOLEAN);

        auto stmt = Statement(con);

        static std::vector<OCI_Int32> ids = { 10, 11, 12 };
        static std::vector<bool> flags = { true, false, true };

        stmt.Prepare(OCI_TEXT("INSERT INTO TestBooleanCpp_Tab VALUES (:id, :flag)"));
        stmt.SetBindArraySize(static_cast<OCI_UInt32>(ids.size()));
        stmt.Bind(OCI_TEXT(":id"), ids, BindInfo::In);
        stmt.Bind(OCI_TEXT(":flag"), flags, BindInfo::In);
        stmt.ExecutePrepared();

        auto verify = Statement(con);
        verify.Execute(OCI_TEXT("SELECT flag FROM TestBooleanCpp_Tab WHERE id IN (10, 11, 12) ORDER BY id"));

        auto rs = verify.GetResultset();

        ASSERT_TRUE(rs.Next());
        EXPECT_TRUE(rs.Get<bool>(0));
        ASSERT_TRUE(rs.Next());
        EXPECT_FALSE(rs.Get<bool>(0));
        ASSERT_TRUE(rs.Next());
        EXPECT_TRUE(rs.Get<bool>(0));
        EXPECT_FALSE(rs.Next());

        ExecDML(OCI_TEXT("DELETE FROM TestBooleanCpp_Tab WHERE id IN (10, 11, 12)"));
    }

    TEST_F(TestBooleanCpp, RegisterBool_ReturningClause)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        SKIP_IF_FEATURE_UNAVAILABLE(env, &con, OCI_FEATURE_SQL_BOOLEAN);

        auto stmt = Statement(con);

        stmt.Prepare(OCI_TEXT("INSERT INTO TestBooleanCpp_Tab VALUES (20, TRUE) RETURNING flag INTO :flag"));
        stmt.Register<bool>(OCI_TEXT(":flag"));
        stmt.ExecutePrepared();

        ExecDML(OCI_TEXT("DELETE FROM TestBooleanCpp_Tab WHERE id = 20"));
    }

    /* PL/SQL BOOLEAN regression through the C++ surface */

    TEST(TestBooleanCppPlsql, PlsqlBooleanBind_StillWorks)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto stmt = Statement(con);

        bool b = false;

        stmt.Prepare(OCI_TEXT("BEGIN :b := TRUE; END;"));
        stmt.Bind<bool>(OCI_TEXT(":b"), b, BindInfo::Out);
        stmt.ExecutePrepared();

        EXPECT_TRUE(b);
    }
}
