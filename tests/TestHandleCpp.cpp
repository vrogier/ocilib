    #include "ocilib_tests.h"

namespace TestCppApi
{
    using namespace ocilib;

    TEST(TestHandle, EnvironmentDestroyed_FreesConnection)
    {
        Connection con;

        {
            Environment env(Environment::Default | Environment::Threaded);
            con = Connection(env, DBS, USR, PWD);
            ASSERT_FALSE(con.IsNull());
        }

        ASSERT_TRUE(con.IsNull());
    }

    TEST(TestHandle, ConnectionDestroyed_FreesStatement)
    {
        Environment& env = GetEnvironmentCpp();
        Statement stmt;

        {
            Connection con(env, DBS, USR, PWD);
            stmt = Statement(con);
            ASSERT_FALSE(stmt.IsNull());
        }

        ASSERT_TRUE(stmt.IsNull());
    }

    TEST(TestHandle, StatementDestroyed_FreesResultset)
    {
        Environment& env = GetEnvironmentCpp();
        Connection con(env, DBS, USR, PWD);
        Resultset rs;

        {
            Statement stmt(con);
            stmt.Execute(OCI_TEXT("SELECT 1 FROM dual"));
            rs = stmt.GetResultset();
            ASSERT_FALSE(rs.IsNull());
        }

        ASSERT_TRUE(rs.IsNull());
    }

    TEST(TestHandle, ConnectionDestroyed_FreesResultset)
    {
        Environment& env = GetEnvironmentCpp();
        Statement stmt;
        Resultset rs;

        {
            Connection con(env, DBS, USR, PWD);
            stmt = Statement(con);
            stmt.Execute(OCI_TEXT("SELECT 1 FROM dual"));
            rs = stmt.GetResultset();
            ASSERT_FALSE(stmt.IsNull());
            ASSERT_FALSE(rs.IsNull());
        }

        ASSERT_TRUE(stmt.IsNull());
        ASSERT_TRUE(rs.IsNull());
    }

    TEST(TestHandle, EnvironmentDestroyed_FreesResultset)
    {
        Statement stmt;
        Resultset rs;
        Connection con;

        {
            Environment env(Environment::Default | Environment::Threaded);
            con = Connection(env, DBS, USR, PWD);
            stmt = Statement(con);
            stmt.Execute(OCI_TEXT("SELECT 1 FROM dual"));
            rs = stmt.GetResultset();
            ASSERT_FALSE(rs.IsNull());
        }

        ASSERT_TRUE(con.IsNull());
        ASSERT_TRUE(stmt.IsNull());
        ASSERT_TRUE(rs.IsNull());
    }

    TEST(TestHandle, EnvironmentDestroyed_FreesNumber)
    {
        Number n;

        {
            Environment env(Environment::Default | Environment::Threaded);
            n = Number(env, 0);
            ASSERT_FALSE(n.IsNull());
        }

        ASSERT_TRUE(n.IsNull());
    }

    TEST(TestHandle, EnvironmentDestroyed_FreesDate)
    {
        Date d;

        {
            Environment env(Environment::Default | Environment::Threaded);
            d = Date::SysDate(env);
            ASSERT_FALSE(d.IsNull());
        }

        ASSERT_TRUE(d.IsNull());
    }

    TEST(TestHandle, EnvironmentDestroyed_FreesInterval)
    {
        Interval i;

        {
            Environment env(Environment::Default | Environment::Threaded);
            i = Interval(env, Interval::DaySecond);
            ASSERT_FALSE(i.IsNull());
        }

        ASSERT_TRUE(i.IsNull());
    }

    TEST(TestHandle, EnvironmentDestroyed_FreesTimestamp)
    {
        Timestamp t;

        {
            Environment env(Environment::Default | Environment::Threaded);
            t = Timestamp::SysTimestamp(env);
            ASSERT_FALSE(t.IsNull());
        }

        ASSERT_TRUE(t.IsNull());
    }

    TEST(TestHandle, ConnectionDestroyed_FreesLob)
    {
        Environment& env = GetEnvironmentCpp();
        Clob lob;

        {
            Connection con(env, DBS, USR, PWD);
            lob = Clob(con);
            ASSERT_FALSE(lob.IsNull());
        }

        ASSERT_TRUE(lob.IsNull());
    }

    TEST(TestHandle, ConnectionDestroyed_FreesFile)
    {
        Environment& env = GetEnvironmentCpp();
        File file;

        {
            Connection con(env, DBS, USR, PWD);
            file = File(con);
            ASSERT_FALSE(file.IsNull());
        }

        ASSERT_TRUE(file.IsNull());
    }

    TEST(TestHandle, TypeInfoDestroyed_KeepsObject)
    {
        Environment& env = GetEnvironmentCpp();
        Connection con(env, DBS, USR, PWD);
        Object obj;

        {
            ExecDML(OCI_TEXT("create or replace type TestHandleTypeCpp as object(code number, name varchar2(30))"));
            TypeInfo ti(con, OCI_TEXT("TestHandleTypeCpp"), TypeInfo::Type);
            obj = Object(ti);
            ASSERT_FALSE(obj.IsNull());
        }

        /* objects are owned by the connection, not by the type info */
        ASSERT_FALSE(obj.IsNull());

        ExecDML(OCI_TEXT("drop type TestHandleTypeCpp force"));
    }

    TEST(TestHandle, ConnectionDestroyed_FreesObject)
    {
        Environment& env = GetEnvironmentCpp();
        Object obj;

        {
            Connection con(env, DBS, USR, PWD);
            ExecDML(OCI_TEXT("create or replace type TestHandleTypeCpp as object(code number, name varchar2(30))"));
            TypeInfo ti(con, OCI_TEXT("TestHandleTypeCpp"), TypeInfo::Type);
            obj = Object(ti);
            ASSERT_FALSE(obj.IsNull());
        }

        ASSERT_TRUE(obj.IsNull());
        ExecDML(OCI_TEXT("drop type TestHandleTypeCpp force"));
    }

    TEST(TestHandle, ConnectionDestroyed_FreesCollection)
    {
        Environment& env = GetEnvironmentCpp();
        Collection<String> coll;

        {
            Connection con(env, DBS, USR, PWD);
            TypeInfo ti(con, OCI_TEXT("SYS.ODCIVARCHAR2LIST"), TypeInfo::Type);
            coll = Collection<String>(ti);
            ASSERT_FALSE(coll.IsNull());
        }

        ASSERT_TRUE(coll.IsNull());
    }

    TEST(TestHandle, ConnectionDestroyed_FreesTypeInfoAndObject)
    {
        Environment& env = GetEnvironmentCpp();
        TypeInfo ti;
        Object obj;

        {
            Connection con(env, DBS, USR, PWD);
            ExecDML(OCI_TEXT("create or replace type TestHandleTypeCpp as object(code number, name varchar2(30))"));
            ti = TypeInfo(con, OCI_TEXT("TestHandleTypeCpp"), TypeInfo::Type);
            obj = Object(ti);
            ASSERT_FALSE(ti.IsNull());
            ASSERT_FALSE(obj.IsNull());
        }

        ASSERT_TRUE(ti.IsNull());
        ASSERT_TRUE(obj.IsNull());
        ExecDML(OCI_TEXT("drop type TestHandleTypeCpp force"));
    }

    /* C2/C3-class coverage: user-data round-trip on the C++ layer and
       ownership semantics on copy/assignment and null handles */

    TEST(TestHandleCpp, UserDataRoundTrip_OnConnection_PersistsAcrossCopies)
    {
        Environment& env = GetEnvironmentCpp();
        Connection con(env, DBS, USR, PWD);
        int token = 42;

        con.SetUserData(&token);

        Connection copy = con;
        ASSERT_EQ(&token, con.GetUserData());
        ASSERT_EQ(&token, copy.GetUserData());
    }

    TEST(TestHandleCpp, UserData_OnDefaultHandle_QuietlyIgnored)
    {
        /* OCI_HandleSetUserData on NULL is a silent safe-fail (no error raised)
           -> core::Check does not throw -> the call is a no-op */
        Connection con;
        ASSERT_TRUE(con.IsNull());

        ASSERT_NO_THROW(con.SetUserData(nullptr));
        ASSERT_EQ(nullptr, con.GetUserData());
    }

    TEST(TestHandleCpp, AssignedHandle_SharesLifetime_NotIndependent)
    {
        Environment& env = GetEnvironmentCpp();
        Statement stmt1;
        Statement stmt2;

        {
            Connection con(env, DBS, USR, PWD);
            stmt1 = Statement(con);
            stmt2 = stmt1;
        }

        /* both references to the same underlying statement die together */
        ASSERT_TRUE(stmt1.IsNull());
        ASSERT_TRUE(stmt2.IsNull());
    }
}
