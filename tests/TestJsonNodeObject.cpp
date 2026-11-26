#include "ocilib_tests.h"
#include "TestFeatures.h"
#include "NullArgs.h"

#include <cstring>

using namespace ocilib;

namespace TestCApi
{
    TEST(TestJsonNodeObject, ObjectFieldAccess_ReturnsValues)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, conn);

        const auto json = OCI_JsonCreate(conn);
        ASSERT_NE(nullptr, json);
        ASSERT_TRUE(OCI_JsonSetMutable(json, TRUE));
        ASSERT_TRUE(OCI_JsonLoadText(json, OCI_TEXT("null"), 0, OCI_JTV_ALLOW_ALL, OCI_JTE_DETECT));

        OCI_JsonNode* root = OCI_JsonNodeCreateObject(json);
        ASSERT_NE(nullptr, root);

        OCI_JsonNode* field = OCI_JsonNodeCreateString(json, OCI_TEXT("alpha"), 0);

        ASSERT_TRUE(OCI_JsonNodeSetField(root, OCI_TEXT("only"), field));

        OCI_JsonNodeFree(field);

        ASSERT_EQ(1u, OCI_JsonNodeGetFieldCount(root));

        OCI_JsonNode* a = OCI_JsonNodeGetFieldByName(root, OCI_TEXT("only"));
        ASSERT_NE(nullptr, a);
        ASSERT_EQ(OCI_JNT_STRING, OCI_JsonNodeGetType(a));
        OCI_JsonNodeFree(a);

        OCI_JsonNode* b = OCI_JsonNodeGetFieldByIndex(root, 0);
        ASSERT_NE(nullptr, b);
        ASSERT_EQ(OCI_JNT_STRING, OCI_JsonNodeGetType(b));
        OCI_JsonNodeFree(b);

        ASSERT_TRUE(OCI_JsonSetRoot(json, root));
        OCI_JsonNodeFree(root);

        OCI_JsonNode* verify = OCI_JsonGetRoot(json);
        ASSERT_NE(nullptr, verify);
        ASSERT_EQ(1u, OCI_JsonNodeGetFieldCount(verify));
        OCI_JsonNodeFree(verify);

        ASSERT_TRUE(OCI_JsonFree(json));
        ASSERT_TRUE(OCI_ConnectionFree(conn));
    }
    TEST(TestJsonNodeObject, GetFieldNameAtIndex_ReturnsName)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, conn);

        const auto json = OCI_JsonCreate(conn);
        ASSERT_NE(nullptr, json);
        ASSERT_TRUE(OCI_JsonSetMutable(json, TRUE));
        ASSERT_TRUE(OCI_JsonLoadText(json, OCI_TEXT("null"), 0, OCI_JTV_ALLOW_ALL, OCI_JTE_DETECT));

        OCI_JsonNode* root = OCI_JsonNodeCreateObject(json);
        ASSERT_NE(nullptr, root);

        OCI_JsonNode* field = OCI_JsonNodeCreateString(json, OCI_TEXT("alpha"), 1);
        ASSERT_TRUE(OCI_JsonNodeSetField(root, OCI_TEXT("only"), field));
        OCI_JsonNodeFree(field);

        const OCI_Char* name = OCI_JsonNodeGetFieldName(root, 0);
        ASSERT_NE(nullptr, name);
        ASSERT_EQ(String(OCI_TEXT("only")), String(name));

        OCI_JsonNodeFree(root);

        ASSERT_TRUE(OCI_JsonFree(json));
        ASSERT_TRUE(OCI_ConnectionFree(conn));
    }






    TEST(TestJsonNodeObject, SetField_OnScalarNode_ReturnsFalse)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        const auto env = GetEnvironment(nullptr);
        const auto conn = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        const auto json = OCI_JsonCreate(conn);
        ASSERT_NE(nullptr, json);
        ASSERT_TRUE(OCI_JsonLoadText(json, OCI_TEXT("{\"a\":\"v\"}"), 9, OCI_JTV_ALLOW_NONE, OCI_JTE_DETECT));
        const auto root = OCI_JsonGetRoot(json);
        ASSERT_NE(nullptr, root);
        const auto node = OCI_JsonNodeGetFieldByName(root, OCI_TEXT("a"));
        ASSERT_NE(nullptr, node);

        ASSERT_FALSE(OCI_JsonNodeSetField(node, OCI_TEXT("f"), nullptr));

        OCI_JsonNodeFree(node);
        OCI_JsonNodeFree(root);
        OCI_JsonFree(json);
        ASSERT_TRUE(OCI_ConnectionFree(conn));
    }

    class TestJsonNodeObjectNullArgs : public ::testing::TestWithParam<NullArgCase> {};

    TEST_P(TestJsonNodeObjectNullArgs, CalledWithNullHandle_ReturnsFailure)
    {
        RunNullArgCase(GetParam());
    }

    INSTANTIATE_TEST_CASE_P(NullArgs, TestJsonNodeObjectNullArgs,
        ::testing::ValuesIn(NullArgCases
        {
            { "JsonNodeGetFieldByIndex", [] { return nullptr == OCI_JsonNodeGetFieldByIndex(nullptr, 1); } },
            { "JsonNodeGetFieldByName", [] { return nullptr == OCI_JsonNodeGetFieldByName(nullptr, OCI_TEXT("x")); } },
            { "JsonNodeGetFieldCount", [] { return 0 == OCI_JsonNodeGetFieldCount(nullptr); } },
            { "JsonNodeGetFieldName", [] { return nullptr == OCI_JsonNodeGetFieldName(nullptr, 1); } },
            { "JsonNodeHasField", [] { return !OCI_JsonNodeHasField(nullptr, OCI_TEXT("x")); } },
            { "JsonNodeRemoveField", [] { return !OCI_JsonNodeRemoveField(nullptr, OCI_TEXT("x")); } },
            { "JsonNodeRenameField", [] { return !OCI_JsonNodeRenameField(nullptr, OCI_TEXT("x"), OCI_TEXT("x")); } },
            { "JsonNodeSetField", [] { return !OCI_JsonNodeSetField(nullptr, OCI_TEXT("x"), nullptr); } },
        }));

}
