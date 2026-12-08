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

    TEST(TestTypeInfoCpp, WrongKind_Throws)
    {
        /* the constructor must throw on ANY failed probe - wrong-kind describe
           failures used to complete silently with a null handle, breaking
           probing-by-exception consumers (found via the sqlshell demo app) */

        ExecDML(OCI_TEXT("create table TestTiCppWkTab(code number)"));
        ExecDML(OCI_TEXT("create or replace view TestTiCppWkView as select * from TestTiCppWkTab"));

        Environment& env = GetEnvironmentCpp();
        auto conn = Connection(AuthInfo(env, USR, PWD), DBS);

        ASSERT_THROW(TypeInfo(conn, OCI_TEXT("TestTiCppWkTab"),  TypeInfo::TypeInfoType(TypeInfo::View)),  Exception);
        ASSERT_THROW(TypeInfo(conn, OCI_TEXT("TestTiCppWkView"), TypeInfo::TypeInfoType(TypeInfo::Table)), Exception);
        ASSERT_THROW(TypeInfo(conn, OCI_TEXT("TestTiCppWkTab"),  TypeInfo::TypeInfoType(TypeInfo::Type)),  Exception);

        /* right-kind construction still succeeds after the failures */

        const TypeInfo tabInfo(conn, OCI_TEXT("TestTiCppWkTab"), TypeInfo::TypeInfoType(TypeInfo::Table));
        ASSERT_TRUE(tabInfo);
        ASSERT_TRUE(tabInfo.GetType() == TypeInfo::Table);

        ExecDML(OCI_TEXT("drop view TestTiCppWkView"));
        ExecDML(OCI_TEXT("drop table TestTiCppWkTab"));
    }

    TEST(TestTypeInfoCpp, NonexistentObject_Throws)
    {
        Environment& env = GetEnvironmentCpp();
        auto conn = Connection(AuthInfo(env, USR, PWD), DBS);

        ASSERT_THROW(TypeInfo(conn, OCI_TEXT("TestTiCppNoSuchXYZ"), TypeInfo::TypeInfoType(TypeInfo::Table)), Exception);
    }

    TEST(TestTypeInfoCpp, ProbingLoop_FindsCorrectKind)
    {
        /* the canonical probing idiom (as used by the sqlshell demo app):
           try each kind in order, keep the first construction that yields
           a usable object */

        ExecDML(OCI_TEXT("create table TestTiCppPrbTab(code number)"));
        ExecDML(OCI_TEXT("create or replace view TestTiCppPrbView as select * from TestTiCppPrbTab"));

        Environment& env = GetEnvironmentCpp();
        auto conn = Connection(AuthInfo(env, USR, PWD), DBS);

        const auto probe = [&conn](const String& name) -> TypeInfo
        {
            for (const auto kind : { TypeInfo::Table, TypeInfo::View, TypeInfo::Type })
            {
                try
                {
                    const TypeInfo found(conn, name, TypeInfo::TypeInfoType(kind));
                    if (found)
                    {
                        return found;
                    }
                }
                catch (const Exception&)
                {
                    /* try the next object kind */
                }
            }

            return TypeInfo();
        };

        /* a view is found although the TABLE probe is tried first and fails */

        const TypeInfo viewInfo = probe(OCI_TEXT("TestTiCppPrbView"));
        ASSERT_TRUE(viewInfo);
        ASSERT_TRUE(viewInfo.GetType() == TypeInfo::View);
        ASSERT_EQ(1u, viewInfo.GetColumnCount());

        /* a table is found on the first probe */

        const TypeInfo tabInfo = probe(OCI_TEXT("TestTiCppPrbTab"));
        ASSERT_TRUE(tabInfo);
        ASSERT_TRUE(tabInfo.GetType() == TypeInfo::Table);

        /* an unknown object exhausts all kinds and yields a null TypeInfo */

        ASSERT_FALSE(probe(OCI_TEXT("TestTiCppNoSuchXYZ")));

        ExecDML(OCI_TEXT("drop view TestTiCppPrbView"));
        ExecDML(OCI_TEXT("drop table TestTiCppPrbTab"));
    }
}
