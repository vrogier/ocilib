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


    TEST(TestCollectionCpp, CloneOnPopulatedCollection_CopiesElements)
    {
        ExecDML(OCI_TEXT("create type CollCloneCpp_Coll as varray(10) of number"));

        Environment& env = GetEnvironmentCpp();

        auto conn = Connection(AuthInfo(env, USR, PWD), DBS);
        auto typinfColl = TypeInfo(conn, OCI_TEXT("CollCloneCpp_Coll"), TypeInfo::Type);
        Collection<int> coll(typinfColl);

        coll.Append(10);
        coll.Append(20);

        const auto clone = coll.Clone();
        ASSERT_FALSE(clone.IsNull());
        ASSERT_EQ(coll.GetCount(), clone.GetCount());
        EXPECT_EQ(10, clone.Get(0));
        EXPECT_EQ(20, clone.Get(1));

        ExecDML(OCI_TEXT("drop type CollCloneCpp_Coll"));
    }

    TEST(TestCollectionCpp, CloneThenModifyOriginal_CloneKeepsElements)
    {
        ExecDML(OCI_TEXT("create type CollCloneIndepCpp_Coll as varray(10) of number"));

        Environment& env = GetEnvironmentCpp();

        auto conn = Connection(AuthInfo(env, USR, PWD), DBS);
        auto typinfColl = TypeInfo(conn, OCI_TEXT("CollCloneIndepCpp_Coll"), TypeInfo::Type);
        Collection<int> coll(typinfColl);

        coll.Append(10);

        const auto clone = coll.Clone();
        ASSERT_FALSE(clone.IsNull());

        coll.Append(20);
        EXPECT_EQ(1u, clone.GetCount());

        ExecDML(OCI_TEXT("drop type CollCloneIndepCpp_Coll"));
    }

    TEST(TestCollectionCpp, ToStringOnNullColl_ReturnsEmptyString)
    {
        Collection<String> coll;
        ASSERT_EQ(String(OCI_TEXT("NULL")), coll.ToString());
    }
    TEST(TestCollectionCpp, CopyConstructOnPopulatedCollection_CopiesElements)
    {
        ExecDML(OCI_TEXT("create type CollCopyCtorCpp_Coll as varray(10) of number"));

        Environment& env = GetEnvironmentCpp();

        auto conn = Connection(AuthInfo(env, USR, PWD), DBS);
        auto typinfColl = TypeInfo(conn, OCI_TEXT("CollCopyCtorCpp_Coll"), TypeInfo::Type);
        Collection<int> coll(typinfColl);

        coll.Append(10);
        coll.Append(20);

        auto copy = coll;
        ASSERT_FALSE(copy.IsNull());
        ASSERT_EQ(coll.GetCount(), copy.GetCount());
        EXPECT_EQ(10, copy.Get(0));
        EXPECT_EQ(20, copy.Get(1));

        coll.Set(0, 99);
        EXPECT_EQ(10, copy.Get(0));

        ExecDML(OCI_TEXT("drop type CollCopyCtorCpp_Coll"));
    }

    TEST(TestCollectionCpp, CopyAssignIntoNullTarget_CopiesElements)
    {
        ExecDML(OCI_TEXT("create type CollCopyNullCpp_Coll as varray(10) of number"));

        Environment& env = GetEnvironmentCpp();

        auto conn = Connection(AuthInfo(env, USR, PWD), DBS);
        auto typinfColl = TypeInfo(conn, OCI_TEXT("CollCopyNullCpp_Coll"), TypeInfo::Type);
        Collection<int> coll(typinfColl);

        coll.Append(10);

        Collection<int> target;
        ASSERT_TRUE(target.IsNull());
        target = coll;
        ASSERT_FALSE(target.IsNull());
        ASSERT_EQ(coll.GetCount(), target.GetCount());
        EXPECT_EQ(10, target.Get(0));

        coll.Set(0, 99);
        EXPECT_EQ(10, target.Get(0));

        ExecDML(OCI_TEXT("drop type CollCopyNullCpp_Coll"));
    }

    TEST(TestCollectionCpp, CopyAssignIntoNonNullTarget_CopiesElements)
    {
        ExecDML(OCI_TEXT("create type CollCopyAssignCpp_Coll as varray(10) of number"));

        Environment& env = GetEnvironmentCpp();

        auto conn = Connection(AuthInfo(env, USR, PWD), DBS);
        auto typinfColl = TypeInfo(conn, OCI_TEXT("CollCopyAssignCpp_Coll"), TypeInfo::Type);
        Collection<int> coll(typinfColl);
        Collection<int> target(typinfColl);

        coll.Append(10);
        coll.Append(20);

        target = coll;
        ASSERT_EQ(coll.GetCount(), target.GetCount());
        EXPECT_EQ(10, target.Get(0));
        EXPECT_EQ(20, target.Get(1));

        coll.Set(0, 99);
        EXPECT_EQ(10, target.Get(0));

        ExecDML(OCI_TEXT("drop type CollCopyAssignCpp_Coll"));
    }


}

