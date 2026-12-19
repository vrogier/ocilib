#include "ocilib_tests.h"

using namespace ocilib;

namespace TestCppApi
{
    TEST(TestObjectCpp, ToStringOnObject_RendersObject)
    {
        ExecDML(OCI_TEXT("create type TestObjectToStringCpp as object(code number, name varchar2(30))"));

        Environment& env = GetEnvironmentCpp();

        auto conn = Connection(AuthInfo(env, USR, PWD), DBS);
        auto typinf = TypeInfo(conn, OCI_TEXT("TestObjectToStringCpp"), TypeInfo::Type);
        auto obj = Object(typinf);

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

    TEST(TestObjectCpp, CloneOnPopulatedObject_CopiesAttributeValues)
    {
        ExecDML(OCI_TEXT("create type TestObjectCloneCpp as object(code number, name varchar2(30))"));

        Environment& env = GetEnvironmentCpp();

        auto conn = Connection(AuthInfo(env, USR, PWD), DBS);
        auto typinf = TypeInfo(conn, OCI_TEXT("TestObjectCloneCpp"), TypeInfo::Type);
        auto obj = Object(typinf);

        obj.Set<OCI_Int32>(OCI_TEXT("code"), 42);
        obj.Set<String>(OCI_TEXT("name"), OCI_TEXT("clone me"));

        const auto clone = obj.Clone();
        ASSERT_FALSE(clone.IsNull());
        EXPECT_EQ(42, clone.Get<OCI_Int32>(OCI_TEXT("code")));
        EXPECT_EQ(String(OCI_TEXT("clone me")), clone.Get<String>(OCI_TEXT("name")));

        ExecDML(OCI_TEXT("drop type TestObjectCloneCpp"));
    }

    TEST(TestObjectCpp, CloneThenModifyOriginal_CloneKeepsValue)
    {
        ExecDML(OCI_TEXT("create type TestObjectCloneIndepCpp as object(code number, name varchar2(30))"));

        Environment& env = GetEnvironmentCpp();

        auto conn = Connection(AuthInfo(env, USR, PWD), DBS);
        auto typinf = TypeInfo(conn, OCI_TEXT("TestObjectCloneIndepCpp"), TypeInfo::Type);
        auto obj = Object(typinf);

        obj.Set<OCI_Int32>(OCI_TEXT("code"), 42);

        const auto clone = obj.Clone();
        ASSERT_FALSE(clone.IsNull());

        obj.Set<OCI_Int32>(OCI_TEXT("code"), 1);
        EXPECT_EQ(42, clone.Get<OCI_Int32>(OCI_TEXT("code")));

        ExecDML(OCI_TEXT("drop type TestObjectCloneIndepCpp"));
    }


    TEST(TestObjectCpp, CopyConstructOnPopulatedObject_CopiesAttributeValues)
    {
        ExecDML(OCI_TEXT("create type TestObjectCopyCtorCpp as object(code number, name varchar2(30))"));

        Environment& env = GetEnvironmentCpp();

        auto conn = Connection(AuthInfo(env, USR, PWD), DBS);
        auto typinf = TypeInfo(conn, OCI_TEXT("TestObjectCopyCtorCpp"), TypeInfo::Type);
        auto obj = Object(typinf);

        obj.Set<OCI_Int32>(OCI_TEXT("code"), 42);

        auto copy = obj;
        ASSERT_FALSE(copy.IsNull());
        EXPECT_EQ(42, copy.Get<OCI_Int32>(OCI_TEXT("code")));

        obj.Set<OCI_Int32>(OCI_TEXT("code"), 1);
        EXPECT_EQ(42, copy.Get<OCI_Int32>(OCI_TEXT("code")));

        ExecDML(OCI_TEXT("drop type TestObjectCopyCtorCpp"));
    }

    TEST(TestObjectCpp, CopyAssignIntoNullTarget_CopiesAttributeValues)
    {
        ExecDML(OCI_TEXT("create type TestObjectCopyNullCpp as object(code number, name varchar2(30))"));

        Environment& env = GetEnvironmentCpp();

        auto conn = Connection(AuthInfo(env, USR, PWD), DBS);
        auto typinf = TypeInfo(conn, OCI_TEXT("TestObjectCopyNullCpp"), TypeInfo::Type);
        auto obj = Object(typinf);

        obj.Set<OCI_Int32>(OCI_TEXT("code"), 42);

        Object target;
        ASSERT_TRUE(target.IsNull());
        target = obj;
        ASSERT_FALSE(target.IsNull());
        EXPECT_EQ(42, target.Get<OCI_Int32>(OCI_TEXT("code")));

        obj.Set<OCI_Int32>(OCI_TEXT("code"), 1);
        EXPECT_EQ(42, target.Get<OCI_Int32>(OCI_TEXT("code")));

        ExecDML(OCI_TEXT("drop type TestObjectCopyNullCpp"));
    }

    TEST(TestObjectCpp, CopyAssignIntoNonNullTarget_CopiesAttributeValues)
    {
        ExecDML(OCI_TEXT("create type TestObjectCopyAssignCpp as object(code number, name varchar2(30))"));

        Environment& env = GetEnvironmentCpp();

        auto conn = Connection(AuthInfo(env, USR, PWD), DBS);
        auto typinf = TypeInfo(conn, OCI_TEXT("TestObjectCopyAssignCpp"), TypeInfo::Type);
        auto obj = Object(typinf);
        auto target = Object(typinf);

        obj.Set<OCI_Int32>(OCI_TEXT("code"), 42);
        obj.Set<String>(OCI_TEXT("name"), OCI_TEXT("copied"));

        target = obj;
        EXPECT_EQ(42, target.Get<OCI_Int32>(OCI_TEXT("code")));
        EXPECT_EQ(String(OCI_TEXT("copied")), target.Get<String>(OCI_TEXT("name")));

        obj.Set<OCI_Int32>(OCI_TEXT("code"), 1);
        EXPECT_EQ(42, target.Get<OCI_Int32>(OCI_TEXT("code")));

        ExecDML(OCI_TEXT("drop type TestObjectCopyAssignCpp"));
    }



    TEST(TestObjectCpp, CopyConstructFromNullObject_YieldsNull)
    {
        Object a;
        Object b(a);
        EXPECT_TRUE(b.IsNull());

        Object c;
        c = a;
        EXPECT_TRUE(c.IsNull());

        std::vector<Object> v(3, Object());
        EXPECT_TRUE(v[0].IsNull());
    }

    TEST(TestObjectCpp, CloneOfFetchedObject_SurvivesStatement)
    {
        ExecDML(OCI_TEXT("create type TestObjectCloneSurvT as object(code number)"));
        ExecDML(OCI_TEXT("create table TestObjectCloneSurvTab(v TestObjectCloneSurvT)"));
        ExecDML(OCI_TEXT("insert into TestObjectCloneSurvTab values (TestObjectCloneSurvT(7))"));

        Environment& env = GetEnvironmentCpp();
        auto conn = Connection(AuthInfo(env, USR, PWD), DBS);

        Object clone;
        {
            Statement st(conn);
            st.Execute(OCI_TEXT("select v from TestObjectCloneSurvTab"));
            auto rs = st.GetResultset();
            ASSERT_TRUE(rs.Next());
            auto obj = rs.Get<Object>(0);
            ASSERT_FALSE(obj.IsNull());
            clone = obj.Clone();
        }

        ASSERT_FALSE(clone.IsNull());
        EXPECT_EQ(7, clone.Get<OCI_Int32>(OCI_TEXT("code")));

        ExecDML(OCI_TEXT("drop table TestObjectCloneSurvTab"));
        ExecDML(OCI_TEXT("drop type TestObjectCloneSurvT"));
    }

    TEST(TestObjectCpp, CloneOfFetchedObject_DoesNotSurviveConnection)
    {
        ExecDML(OCI_TEXT("create type TestObjectCloneConnT as object(code number)"));
        ExecDML(OCI_TEXT("create table TestObjectCloneConnTab(v TestObjectCloneConnT)"));
        ExecDML(OCI_TEXT("insert into TestObjectCloneConnTab values (TestObjectCloneConnT(7))"));

        Environment& env = GetEnvironmentCpp();

        Object clone;
        {
            auto conn = Connection(AuthInfo(env, USR, PWD), DBS);

            Statement st(conn);
            st.Execute(OCI_TEXT("select v from TestObjectCloneConnTab"));
            auto rs = st.GetResultset();
            ASSERT_TRUE(rs.Next());
            auto obj = rs.Get<Object>(0);
            ASSERT_FALSE(obj.IsNull());
            clone = obj.Clone();
        }

        EXPECT_TRUE(clone.IsNull());

        ExecDML(OCI_TEXT("drop table TestObjectCloneConnTab"));
        ExecDML(OCI_TEXT("drop type TestObjectCloneConnT"));
    }
}