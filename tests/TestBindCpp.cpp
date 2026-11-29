#include "ocilib_tests.h"

namespace TestCppApi
{
    using namespace ocilib;

    TEST(TestBindCpp, ArrayBindIntegers_InsertsRows)
    {
        ExecDML(OCI_TEXT("create table TestBindCpp_Array (id int)"));

        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto stmt = Statement(con);

        static std::vector<OCI_Int32> ids = { 10, 20, 30 };

        stmt.Prepare(OCI_TEXT("insert into TestBindCpp_Array values (:id)"));
        stmt.SetBindArraySize(static_cast<OCI_UInt32>(ids.size()));
        stmt.Bind(OCI_TEXT(":id"), ids, BindInfo::In);
        stmt.AllowRebinding(true);
        stmt.Bind(OCI_TEXT(":id"), ids, BindInfo::In);
        stmt.ExecutePrepared();

        auto verify = Statement(con);
        verify.Execute(OCI_TEXT("select count(*) from TestBindCpp_Array where id in (10, 20, 30)"));
        auto rs = verify.GetResultset();
        ASSERT_TRUE(rs.Next());
        ASSERT_EQ(3, rs.Get<OCI_Int32>(0));

        ExecDML(OCI_TEXT("drop table TestBindCpp_Array"));
    }

    TEST(TestBindCpp, ArrayBindStrings_InsertsRows)
    {
        ExecDML(OCI_TEXT("create table TestBindCpp_ArrayString (id int, name varchar2(50))"));

        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto stmt = Statement(con);

        static std::vector<OCI_Int32> ids = { 1, 2, 3 };
        static std::vector<String> names = { String(OCI_TEXT("alice")), String(OCI_TEXT("bob")), String(OCI_TEXT("charlie")) };

        stmt.Prepare(OCI_TEXT("insert into TestBindCpp_ArrayString values (:id, :name)"));
        stmt.SetBindArraySize(static_cast<OCI_UInt32>(ids.size()));
        stmt.Bind(OCI_TEXT(":id"), ids, BindInfo::In);
        stmt.Bind(OCI_TEXT(":name"), names, 50u, BindInfo::In);
        stmt.AllowRebinding(true);
        stmt.Bind(OCI_TEXT(":name"), names, 50u, BindInfo::In);
        stmt.ExecutePrepared();

        auto verify = Statement(con);
        verify.Execute(OCI_TEXT("select count(*) from TestBindCpp_ArrayString where name in ('alice','bob','charlie')"));
        auto rs = verify.GetResultset();
        ASSERT_TRUE(rs.Next());
        ASSERT_EQ(3, rs.Get<OCI_Int32>(0));

        ExecDML(OCI_TEXT("drop table TestBindCpp_ArrayString"));
    }

    TEST(TestBindCpp, ScalarOutBind_ReturnsValue)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto stmt = Statement(con);

        OCI_Int32 value1 = 0;
        OCI_Int32 value2 = 0;

        stmt.Prepare(OCI_TEXT("BEGIN :value := 123; END;"));
        stmt.Bind(OCI_TEXT(":value"), value1, BindInfo::Out);
        stmt.AllowRebinding(true);
        stmt.Bind(OCI_TEXT(":value"), value2, BindInfo::Out);
        stmt.ExecutePrepared();

        ASSERT_EQ(123, value2);
    }

    TEST(TestBindCpp, PlSqlTableIntOutBind_ReturnsTable)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto stmt = Statement(con);

        static std::vector<OCI_Int32> out(3);

        stmt.Prepare(OCI_TEXT("DECLARE TYPE num_tab IS TABLE OF INTEGER INDEX BY BINARY_INTEGER; v num_tab; BEGIN v(1) := 10; v(2) := 20; v(3) := 30; :ids := v; END;"));
        stmt.Bind(OCI_TEXT(":ids"), out, BindInfo::Out, BindInfo::AsPlSqlTable);
        stmt.ExecutePrepared();

        ASSERT_EQ(10, out[0]);
        ASSERT_EQ(20, out[1]);
        ASSERT_EQ(30, out[2]);
    }

    TEST(TestBindCpp, PlSqlTableStringOutBind_ReturnsTable)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto stmt = Statement(con);

        static std::vector<String> out(2);

        stmt.Prepare(OCI_TEXT("DECLARE TYPE str_tab IS TABLE OF VARCHAR2(50) INDEX BY BINARY_INTEGER; v str_tab; BEGIN v(1) := 'alice'; v(2) := 'bob'; :names := v; END;"));
        stmt.Bind(OCI_TEXT(":names"), out, 50u, BindInfo::Out, BindInfo::AsPlSqlTable);
        stmt.ExecutePrepared();

        ASSERT_EQ(String(OCI_TEXT("alice")), out[0]);
        ASSERT_EQ(String(OCI_TEXT("bob")), out[1]);
    }

    TEST(TestBindCpp, BindWithBindInfo_AppliesDirection)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto stmt = Statement(con);

        OCI_Int32 value = 0;
        stmt.Prepare(OCI_TEXT("BEGIN :value := 456; END;"));
        stmt.Bind(OCI_TEXT(":value"), value, BindInfo::Out);

        auto bind = stmt.GetBind(OCI_TEXT(":value"));
        ASSERT_EQ(String(OCI_TEXT(":value")), bind.GetName());

        stmt.ExecutePrepared();
        ASSERT_EQ(456, value);
    }

    TEST(TestBindCpp, BindDuplicateVectorName_Throws)
    {
        ExecDML(OCI_TEXT("create table TestBind_Dup (id int)"));

        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto stmt = Statement(con);

        static std::vector<OCI_Int32> ids = { 1, 2, 3 };

        stmt.Prepare(OCI_TEXT("insert into TestBind_Dup values (:id)"));
        stmt.SetBindArraySize(static_cast<OCI_UInt32>(ids.size()));
        stmt.Bind(OCI_TEXT(":id"), ids, BindInfo::In);

        ASSERT_THROW((void)(stmt.Bind(OCI_TEXT(":id"), ids, BindInfo::In)), Exception);

        ExecDML(OCI_TEXT("drop table TestBind_Dup"));
    }

    TEST(TestBindCpp, BindDuplicateStringVectorName_Throws)
    {
        ExecDML(OCI_TEXT("create table TestBind_DupStr (name varchar2(50))"));

        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto stmt = Statement(con);

        static std::vector<String> names(1, OCI_TEXT("a"));

        stmt.Prepare(OCI_TEXT("insert into TestBind_DupStr values (:name)"));
        stmt.SetBindArraySize(static_cast<OCI_UInt32>(names.size()));
        stmt.Bind(OCI_TEXT(":name"), names, 50u, BindInfo::In);

        ASSERT_THROW((void)(stmt.Bind(OCI_TEXT(":name"), names, 50u, BindInfo::In)), Exception);

        ExecDML(OCI_TEXT("drop table TestBind_DupStr"));
    }
}
