#include "ocilib_tests.h"

namespace TestCppApi
{
    using namespace ocilib;

    TEST(TestTypeInfoCpp, TypeInfoGetters_ReturnMetadata)
    {
        ExecDML(OCI_TEXT("CREATE OR REPLACE TYPE TestTypeInfoCovType AS OBJECT(code NUMBER, name VARCHAR2(50))"));

        Environment& env = GetEnvironmentCpp();
        auto conn = Connection(AuthInfo(env, USR, PWD), DBS);

        auto typeInfo = TypeInfo(conn, OCI_TEXT("TestTypeInfoCovType"), TypeInfo::TypeInfoType(TypeInfo::Type));

        ASSERT_TRUE(typeInfo.GetType() == TypeInfo::Type);
        ASSERT_EQ(String(OCI_TEXT("TESTTYPEINFOCOVTYPE")), ToUpper(typeInfo.GetName()));
        ASSERT_TRUE(typeInfo.GetConnection());
        ASSERT_EQ(2u, typeInfo.GetColumnCount());
        ASSERT_TRUE(typeInfo.IsFinalType());

        auto col = typeInfo.GetColumn(0);
        ASSERT_FALSE(col.GetName().empty());
        ASSERT_TRUE(col.GetType() == TypeNumeric);

        col = typeInfo.GetColumn(1);
        ASSERT_FALSE(col.GetName().empty());
        ASSERT_TRUE(col.GetType() == TypeString);

        ASSERT_EQ(0, typeInfo.GetColumnIndex(OCI_TEXT("code")));
        ASSERT_EQ(1, typeInfo.GetColumnIndex(OCI_TEXT("NAME")));
        ASSERT_EQ(-1, typeInfo.GetColumnIndex(OCI_TEXT("NOSUCHCOL")));
        ASSERT_EQ(String(OCI_TEXT("NAME")), typeInfo.GetColumn(OCI_TEXT("name")).GetName());

        ASSERT_FALSE(typeInfo.GetSuperType());

        ExecDML(OCI_TEXT("DROP TYPE TestTypeInfoCovType"));
    }
}
