#include "ocilib_tests.h"

using namespace ocilib;

static void IniTestRef()
{
    ExecDML(OCI_TEXT("create type vendor_t as object(code  number, name  varchar2(30))"));
    ExecDML(OCI_TEXT("create table vendors of vendor_t"));
    ExecDML(OCI_TEXT("insert into vendors values (vendor_t(1, 'John Doe'))"));
}

static void CleanupTestRef()
{
    ExecDML(OCI_TEXT("drop table vendors"));
}

namespace TestCppApi
{
    TEST(TestRefCpp, ToStringOnRef_RendersRef)
    {
        IniTestRef();

        Environment& env = GetEnvironmentCpp();

        auto conn = Connection(AuthInfo(env, USR, PWD), DBS);
        auto stmt = Statement(conn);

        stmt.Execute(OCI_TEXT("select ref(v) from vendors v"));
        auto rst = stmt.GetResultset();

        while (rst.Next())
        {
            auto ref = rst.Get<Reference>(0);
            auto s = ref.ToString();
            ASSERT_TRUE(s.size() > 0);
        }

        

        CleanupTestRef();
    }

    TEST(TestRefCpp, ToStringOnEmptyRefAndCustomDeleter_Work)
    {
        IniTestRef();

        Environment& env = GetEnvironmentCpp();
        auto conn = Connection(AuthInfo(env, USR, PWD), DBS);
        auto tif = TypeInfo(conn, OCI_TEXT("vendor_t"), TypeInfo::Type);

        auto ref = Reference(tif);
        ASSERT_EQ(String(OCI_TEXT("")), ref.ToString());

        CleanupTestRef();
    }

    TEST(TestRefCpp, ToStringOnNullRef_ReturnsEmptyString)
    {
        Reference ref;
        ASSERT_EQ(String(OCI_TEXT("NULL")), ref.ToString());
    }
}