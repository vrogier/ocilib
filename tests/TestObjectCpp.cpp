#include "ocilib_tests.h"

using namespace ocilib;

namespace TestCppApi
{
    TEST(TestObjectCpp, ToStringOnObject_RendersObject)
    {
        ExecDML(OCI_TEXT("create type TestObjectToStringCpp as object(code number, name varchar2(30))"));

        Environment& env = GetEnvironmentCpp();

        Connection conn(env, DBS, USR, PWD);
        TypeInfo typinf(conn, OCI_TEXT("TestObjectToStringCpp"), TypeInfo::Type);
        Object obj(typinf);

        obj.Set<OCI_Int32>(OCI_TEXT("code"), 1);
        obj.Set<String>(OCI_TEXT("name"), OCI_TEXT("computer"));

        String expected = OCI_TEXT("TestObjectToStringCpp(1, 'computer')");

        ASSERT_EQ(ToUpper(expected), ToUpper(obj.ToString()));

        

        ExecDML(OCI_TEXT("drop type TestObjectToStringCpp"));
    }

    TEST(TestObjectCpp, ToStringOnNullObject_ReturnsEmptyString)
    {
        Object obj;
        ASSERT_EQ(String(OCI_TEXT("NULL")), obj.ToString());
    }
}