#include "ocilib_tests.h"

using namespace ocilib;

namespace TestCppApi
{
    TEST(TestCollectionCpp, ToStringOnColl_RendersElements)
    {
        ExecDML(OCI_TEXT("create type CollToStringCpp_Type as object(code int, name varchar2(50))"));
        ExecDML(OCI_TEXT("create type CollToStringCpp_Coll as varray(2) of CollToStringCpp_Type"));

        Environment& env = GetEnvironmentCpp();

        auto conn = Connection(AuthInfo(env, USR, PWD), DBS);
        auto typinfColl = TypeInfo(conn, OCI_TEXT("CollToStringCpp_Coll"), TypeInfo::Type);
        auto typinfObj = TypeInfo(conn, OCI_TEXT("CollToStringCpp_Type"), TypeInfo::Type);
        Collection<Object> coll(typinfColl);

        auto obj1 = Object(typinfObj);
        obj1.Set<OCI_Int32>(OCI_TEXT("code"), 1);
        obj1.Set<String>(OCI_TEXT("name"), OCI_TEXT("computer"));
        coll.Append(obj1);

        auto obj2 = Object(typinfObj);
        obj2.Set<OCI_Int32>(OCI_TEXT("code"), 2);
        obj2.Set<String>(OCI_TEXT("name"), OCI_TEXT("book"));
        coll.Append(obj2);

        String expected = OCI_TEXT("CollToStringCpp_Coll(CollToStringCpp_Type(1, 'computer'), CollToStringCpp_Type(2, 'book'))");

        ASSERT_EQ(ToUpper(expected), ToUpper(coll.ToString()));

        

        ExecDML(OCI_TEXT("drop type CollToStringCpp_Coll"));
        ExecDML(OCI_TEXT("drop type CollToStringCpp_Type"));
    }

    TEST(TestCollectionCpp, ToStringOnNullColl_ReturnsEmptyString)
    {
        Collection<String> coll;
        ASSERT_EQ(String(OCI_TEXT("NULL")), coll.ToString());
    }
}

