#include "ocilib_tests.h"

namespace TestCppApi
{
    using namespace ocilib;

    TEST(TestBindCpp, ArrayBindIntegers_InsertsRows)
    {
        ExecDML(OCI_TEXT("drop table TestBindCpp_Array"));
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

        con.Rollback();

        ExecDML(OCI_TEXT("drop table TestBindCpp_Array"));
    }

    TEST(TestBindCpp, ArrayBindStrings_InsertsRows)
    {
        ExecDML(OCI_TEXT("drop table TestBindCpp_ArrayString"));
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

        con.Rollback();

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
    TEST(TestBindCpp, ScalarBindStringExactlyMaxSize_InsertsRow)
    {
        ExecDML(OCI_TEXT("drop table TestBindCpp_ScalarStrFit"));
        ExecDML(OCI_TEXT("create table TestBindCpp_ScalarStrFit (val varchar2(10))"));

        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto stmt = Statement(con);

        String value(10, OCI_TEXT('x'));

        stmt.Prepare(OCI_TEXT("insert into TestBindCpp_ScalarStrFit values (:val)"));
        stmt.Bind(OCI_TEXT(":val"), value, 10u, BindInfo::In);

        stmt.ExecutePrepared();

        auto verify = Statement(con);
        verify.Execute(OCI_TEXT("select count(*) from TestBindCpp_ScalarStrFit where val = 'xxxxxxxxxx'"));
        auto rs = verify.GetResultset();
        ASSERT_TRUE(rs.Next());
        ASSERT_EQ(1, rs.Get<OCI_Int32>(0));

        con.Rollback();

        ExecDML(OCI_TEXT("drop table TestBindCpp_ScalarStrFit"));
    }

    TEST(TestBindCpp, ScalarBindOversizedString_ThrowsAndInsertsNothing)
    {
        ExecDML(OCI_TEXT("drop table TestBindCpp_ScalarStrOvf"));
        ExecDML(OCI_TEXT("create table TestBindCpp_ScalarStrOvf (val varchar2(50))"));

        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto stmt = Statement(con);

        String value(OCI_TEXT("this-string-is-much-longer-than-the-bound-maxsize"));

        stmt.Prepare(OCI_TEXT("insert into TestBindCpp_ScalarStrOvf values (:val)"));
        stmt.Bind(OCI_TEXT(":val"), value, 10u, BindInfo::In);

        EXPECT_THROW(stmt.ExecutePrepared(), Exception);

        auto verify = Statement(con);
        verify.Execute(OCI_TEXT("select count(*) from TestBindCpp_ScalarStrOvf"));
        auto rs = verify.GetResultset();
        ASSERT_TRUE(rs.Next());
        ASSERT_EQ(0, rs.Get<OCI_Int32>(0));

        con.Rollback();

        ExecDML(OCI_TEXT("drop table TestBindCpp_ScalarStrOvf"));
    }

    TEST(TestBindCpp, ScalarBindStringMaxSizePlusOne_Throws)
    {
        ExecDML(OCI_TEXT("drop table TestBindCpp_ScalarStrEdge"));
        ExecDML(OCI_TEXT("create table TestBindCpp_ScalarStrEdge (val varchar2(50))"));

        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto stmt = Statement(con);

        String value(11, OCI_TEXT('x'));

        stmt.Prepare(OCI_TEXT("insert into TestBindCpp_ScalarStrEdge values (:val)"));
        stmt.Bind(OCI_TEXT(":val"), value, 10u, BindInfo::In);

        EXPECT_THROW(stmt.ExecutePrepared(), Exception);

        con.Rollback();

        ExecDML(OCI_TEXT("drop table TestBindCpp_ScalarStrEdge"));
    }

    TEST(TestBindCpp, ArrayBindStringsExactlyMaxSize_InsertRows)
    {
        ExecDML(OCI_TEXT("drop table TestBindCpp_ArrayStrFit"));
        ExecDML(OCI_TEXT("create table TestBindCpp_ArrayStrFit (id int, val varchar2(10))"));

        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto stmt = Statement(con);

        static std::vector<OCI_Int32> ids = { 1, 2 };
        static std::vector<String> vals = { String(10, OCI_TEXT('x')), String(10, OCI_TEXT('y')) };

        stmt.Prepare(OCI_TEXT("insert into TestBindCpp_ArrayStrFit values (:id, :val)"));
        stmt.SetBindArraySize(static_cast<OCI_UInt32>(ids.size()));
        stmt.Bind(OCI_TEXT(":id"), ids, BindInfo::In);
        stmt.Bind(OCI_TEXT(":val"), vals, 10u, BindInfo::In);
        stmt.ExecutePrepared();

        auto verify = Statement(con);
        verify.Execute(OCI_TEXT("select count(*) from TestBindCpp_ArrayStrFit where val in ('xxxxxxxxxx', 'yyyyyyyyyy')"));
        auto rs = verify.GetResultset();
        ASSERT_TRUE(rs.Next());
        ASSERT_EQ(2, rs.Get<OCI_Int32>(0));

        con.Rollback();

        ExecDML(OCI_TEXT("drop table TestBindCpp_ArrayStrFit"));
    }

    TEST(TestBindCpp, ArrayBindOversizedMiddleElement_ReportsBatchError)
    {
        ExecDML(OCI_TEXT("drop table TestBindCpp_ArrayStrOvf"));
        ExecDML(OCI_TEXT("create table TestBindCpp_ArrayStrOvf (id int, val varchar2(50))"));

        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto stmt = Statement(con);

        static std::vector<OCI_Int32> ids = { 1, 2, 3 };
        static std::vector<String> vals = { String(OCI_TEXT("ok-first")), String(OCI_TEXT("this-middle-element-is-way-too-long")), String(OCI_TEXT("ok-last")) };

        stmt.Prepare(OCI_TEXT("insert into TestBindCpp_ArrayStrOvf values (:id, :val)"));
        stmt.SetBindArraySize(static_cast<OCI_UInt32>(ids.size()));
        stmt.Bind(OCI_TEXT(":id"), ids, BindInfo::In);
        stmt.Bind(OCI_TEXT(":val"), vals, 10u, BindInfo::In);
        stmt.ExecutePrepared();

        auto errors = stmt.GetBatchErrors();
        ASSERT_EQ(1u, errors.size());
        EXPECT_EQ(1, errors[0].GetRow());

        auto verify = Statement(con);
        verify.Execute(OCI_TEXT("select count(*) from TestBindCpp_ArrayStrOvf where id in (1, 3)"));
        auto rs = verify.GetResultset();
        ASSERT_TRUE(rs.Next());
        ASSERT_EQ(2, rs.Get<OCI_Int32>(0));

        con.Rollback();

        ExecDML(OCI_TEXT("drop table TestBindCpp_ArrayStrOvf"));
    }

    TEST(TestBindCpp, ArrayBindOversizedLastElement_ReportsBatchError)
    {
        ExecDML(OCI_TEXT("drop table TestBindCpp_ArrayStrOvfLast"));
        ExecDML(OCI_TEXT("create table TestBindCpp_ArrayStrOvfLast (id int, val varchar2(50))"));

        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto stmt = Statement(con);

        static std::vector<OCI_Int32> ids = { 1, 2 };
        static std::vector<String> vals = { String(OCI_TEXT("ok")), String(OCI_TEXT("this-last-element-is-way-too-long-for-the-slot")) };

        stmt.Prepare(OCI_TEXT("insert into TestBindCpp_ArrayStrOvfLast values (:id, :val)"));
        stmt.SetBindArraySize(static_cast<OCI_UInt32>(ids.size()));
        stmt.Bind(OCI_TEXT(":id"), ids, BindInfo::In);
        stmt.Bind(OCI_TEXT(":val"), vals, 10u, BindInfo::In);
        stmt.ExecutePrepared();

        auto errors = stmt.GetBatchErrors();
        ASSERT_EQ(1u, errors.size());
        EXPECT_EQ(1, errors[0].GetRow());

        auto verify = Statement(con);
        verify.Execute(OCI_TEXT("select count(*) from TestBindCpp_ArrayStrOvfLast where id = 1 and val = 'ok'"));
        auto rs = verify.GetResultset();
        ASSERT_TRUE(rs.Next());
        ASSERT_EQ(1, rs.Get<OCI_Int32>(0));

        con.Rollback();

        ExecDML(OCI_TEXT("drop table TestBindCpp_ArrayStrOvfLast"));
    }
}

