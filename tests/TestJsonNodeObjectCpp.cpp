#include "ocilib_tests.h"
#include "TestFeatures.h"

#include <cstring>

using namespace ocilib;

namespace TestCppApi
{

    TEST(TestJsonNodeObjectCpp, ObjectFieldAccess_ReturnsValues)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        SKIP_IF_FEATURE_UNAVAILABLE(env, &con, OCI_FEATURE_JSON);

        auto json = Json(con);
        json.SetMutable(true);
        json.FromString(OCI_TEXT("null"));

        auto root = json.CreateObject();

        auto field = json.CreateString(OCI_TEXT("alpha"));

        root.SetField(OCI_TEXT("only"), field);

        ASSERT_EQ(1u, root.GetFieldCount());

        auto a = root.GetFieldByName(OCI_TEXT("only"));
        ASSERT_EQ(Json::NodeString, a.GetType());

        auto b = root.GetFieldByIndex(0);
        ASSERT_EQ(Json::NodeString, b.GetType());

        json.SetRoot(root);

        auto verify = json.GetRoot();
        ASSERT_EQ(1u, verify.GetFieldCount());
    }
    TEST(TestJsonNodeObjectCpp, GetFieldNameAtIndex_ReturnsName)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        SKIP_IF_FEATURE_UNAVAILABLE(env, &con, OCI_FEATURE_JSON);

        auto json = Json(con);
        json.SetMutable(true);
        json.FromString(OCI_TEXT("null"));

        auto root = json.CreateObject();
        auto field = json.CreateString(OCI_TEXT("alpha"));
        root.SetField(OCI_TEXT("only"), field);

        auto name = root.GetFieldName(0);
        ASSERT_EQ(String(OCI_TEXT("only")), name);
    }

    TEST(TestJsonNodeObjectCpp, RenameThenAssignThenClone_PropagatesValues)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        SKIP_IF_FEATURE_UNAVAILABLE(env, &con, OCI_FEATURE_JSON);

        auto json = Json(con);
        json.SetMutable(true);
        json.FromString(OCI_TEXT("{\"a\":1,\"b\":2}"));

        auto root = json.GetRoot();

        root.RenameField(OCI_TEXT("a"), OCI_TEXT("c"));
        ASSERT_TRUE(root.HasField(OCI_TEXT("c")));
        ASSERT_FALSE(root.HasField(OCI_TEXT("a")));

        auto clone = root.Clone();
        ASSERT_TRUE(root.Equals(clone));
        ASSERT_TRUE(clone.Equals(root));
        ASSERT_FALSE(clone.GetJson().IsNull());

        auto other = json.CreateObject();
        other.CopyFrom(root);
        ASSERT_TRUE(other.Equals(root));

        /* same shape, one different value — proves Equals detects a real diff
           (comparing two totally-unrelated objects would pass even on error) */
        auto different = root.Clone();
        different.SetField(OCI_TEXT("b"), json.CreateString(OCI_TEXT("changed")));
        ASSERT_FALSE(different.Equals(root));
    }
}