#include "ocilib_tests.h"
#include "TestFeatures.h"
#include "NullArgs.h"

#include <cstring>

using namespace ocilib;

namespace
{
    OCI_Number* MakeDoubleNumber(OCI_Environment* env, OCI_Double value)
    {
        OCI_Number* num = OCI_NumberCreate(env);
        if (num)
        {
            OCI_NumberSetValue(num, OCI_NUM_DOUBLE, &value);
        }
        return num;
    }
}

namespace TestCApi
{
    TEST(TestJsonNodeArray, ArrayItemAccess_ReturnsElements)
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

        OCI_JsonNode* arr = OCI_JsonNodeCreateArray(json);
        ASSERT_NE(nullptr, arr);

        OCI_JsonNode* item1 = OCI_JsonNodeCreateString(json, OCI_TEXT("first"), 0);
        OCI_JsonNode* item2 = OCI_JsonNodeCreateString(json, OCI_TEXT("second"), 0);

        ASSERT_TRUE(OCI_JsonNodeAppendItem(arr, item1));
        ASSERT_TRUE(OCI_JsonNodeAppendItem(arr, item2));

        ASSERT_EQ(2u, OCI_JsonNodeGetItemCount(arr));

        OCI_JsonNode* it1 = OCI_JsonNodeGetItem(arr, 0);
        ASSERT_NE(nullptr, it1);
        ASSERT_EQ(OCI_JNT_STRING, OCI_JsonNodeGetType(it1));
        ASSERT_EQ(String(OCI_TEXT("first")), String(OCI_JsonNodeGetString(it1, nullptr)));
        OCI_JsonNodeFree(it1);

        OCI_JsonNode* it2 = OCI_JsonNodeGetItem(arr, 1);
        ASSERT_NE(nullptr, it2);
        ASSERT_EQ(OCI_JNT_STRING, OCI_JsonNodeGetType(it2));
        ASSERT_EQ(String(OCI_TEXT("second")), String(OCI_JsonNodeGetString(it2, nullptr)));
        OCI_JsonNodeFree(it2);

        OCI_JsonNode* v1 = OCI_JsonNodeGetItem(arr, 0);
        ASSERT_NE(nullptr, v1);
        ASSERT_EQ(OCI_JNT_STRING, OCI_JsonNodeGetType(v1));
        ASSERT_EQ(String(OCI_TEXT("first")), String(OCI_JsonNodeGetString(v1, nullptr)));
        OCI_JsonNodeFree(v1);

        OCI_JsonNodeFree(item1);
        OCI_JsonNodeFree(item2);

        ASSERT_TRUE(OCI_JsonSetRoot(json, arr));
        OCI_JsonNodeFree(arr);

        OCI_JsonNode* verify = OCI_JsonGetRoot(json);
        ASSERT_NE(nullptr, verify);
        ASSERT_EQ(2u, OCI_JsonNodeGetItemCount(verify));
        OCI_JsonNodeFree(verify);

        ASSERT_TRUE(OCI_JsonFree(json));
        ASSERT_TRUE(OCI_ConnectionFree(conn));
    }
    TEST(TestJsonNodeArray, GetItemsWithBadPaths_ReturnNull)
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

        OCI_JsonNode* scalar = OCI_JsonNodeCreateString(json, OCI_TEXT("hello"), 5);
        OCI_JsonNode* obj = OCI_JsonNodeCreateObject(json);
        OCI_JsonNode* arr = OCI_JsonNodeCreateArray(json);
        OCI_JsonNode* child = OCI_JsonNodeCreateString(json, OCI_TEXT("child"), 5);

        ASSERT_EQ(nullptr, OCI_JsonNodeGetFieldByName(scalar, OCI_TEXT("x")));
        ASSERT_EQ(nullptr, OCI_JsonNodeGetFieldByIndex(scalar, 1));
        ASSERT_EQ(nullptr, OCI_JsonNodeGetFieldName(scalar, 1));
        ASSERT_FALSE(OCI_JsonNodeSetField(scalar, OCI_TEXT("x"), child));

        ASSERT_EQ(nullptr, OCI_JsonNodeGetItem(obj, 1));
        ASSERT_FALSE(OCI_JsonNodeAppendItem(obj, child));
        ASSERT_FALSE(OCI_JsonNodeSetItem(obj, 1, child));

        ASSERT_FALSE(OCI_JsonNodeSetField(arr, OCI_TEXT("x"), child));
        ASSERT_EQ(nullptr, OCI_JsonNodeGetFieldByName(arr, OCI_TEXT("x")));
        ASSERT_EQ(nullptr, OCI_JsonNodeGetFieldByIndex(arr, 1));

        OCI_Double v = 1.0;
        OCI_Number* num = MakeDoubleNumber(env, v);
        OCI_JsonNode* number = OCI_JsonNodeCreateNumber(json, num);
        OCI_NumberFree(num);

        ASSERT_FALSE(OCI_JsonNodeSetString(number, OCI_TEXT("x"), 1));

        OCI_JsonNode* one = OCI_JsonNodeCreateString(json, OCI_TEXT("only"), 4);
        ASSERT_TRUE(OCI_JsonNodeAppendItem(arr, one));
        OCI_JsonNodeFree(one);

        ASSERT_TRUE(OCI_JsonNodeSetField(obj, OCI_TEXT("f"), child));

        ASSERT_EQ(nullptr, OCI_JsonNodeGetItem(arr, 100));
        ASSERT_FALSE(OCI_JsonNodeSetItem(arr, 100, child));
        ASSERT_EQ(nullptr, OCI_JsonNodeGetFieldByIndex(obj, 100));
        ASSERT_EQ(nullptr, OCI_JsonNodeGetFieldName(obj, 100));

        OCI_JsonNodeFree(number);
        OCI_JsonNodeFree(child);
        OCI_JsonNodeFree(arr);
        OCI_JsonNodeFree(obj);
        OCI_JsonNodeFree(scalar);

        ASSERT_TRUE(OCI_JsonFree(json));
        ASSERT_TRUE(OCI_ConnectionFree(conn));
    }






    TEST(TestJsonNodeArray, ArrayIndexOperations_UseZeroBasedPositions)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        const auto env = GetEnvironment(nullptr);
        const auto conn = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        const auto json = OCI_JsonCreate(conn);
        ASSERT_NE(nullptr, json);
        ASSERT_TRUE(OCI_JsonSetMutable(json, TRUE));
        ASSERT_TRUE(OCI_JsonLoadText(json, OCI_TEXT("null"), 0, OCI_JTV_ALLOW_ALL, OCI_JTE_DETECT));

        OCI_JsonNode* arr = OCI_JsonNodeCreateArray(json);
        ASSERT_NE(nullptr, arr);

        OCI_JsonNode* zero = OCI_JsonNodeCreateString(json, OCI_TEXT("zero"), 0);
        OCI_JsonNode* one = OCI_JsonNodeCreateString(json, OCI_TEXT("one"), 0);
        OCI_JsonNode* two = OCI_JsonNodeCreateString(json, OCI_TEXT("two"), 0);
        ASSERT_TRUE(OCI_JsonNodeAppendItem(arr, zero));
        ASSERT_TRUE(OCI_JsonNodeAppendItem(arr, one));
        ASSERT_TRUE(OCI_JsonNodeAppendItem(arr, two));

        OCI_JsonNode* three = OCI_JsonNodeCreateString(json, OCI_TEXT("three"), 0);
        ASSERT_TRUE(OCI_JsonNodeInsertItem(arr, 3, three));
        ASSERT_EQ(4u, OCI_JsonNodeGetItemCount(arr));

        OCI_JsonNode* first = OCI_JsonNodeCreateString(json, OCI_TEXT("first"), 0);
        ASSERT_TRUE(OCI_JsonNodeInsertItem(arr, 0, first));
        ASSERT_EQ(5u, OCI_JsonNodeGetItemCount(arr));

        OCI_JsonNode* item = OCI_JsonNodeGetItem(arr, 0);
        ASSERT_NE(nullptr, item);
        ASSERT_EQ(String(OCI_TEXT("first")), String(OCI_JsonNodeGetString(item, nullptr)));
        OCI_JsonNodeFree(item);

        OCI_JsonNode* replacement = OCI_JsonNodeCreateString(json, OCI_TEXT("replacement"), 0);
        ASSERT_TRUE(OCI_JsonNodeSetItem(arr, 1, replacement));
        ASSERT_EQ(5u, OCI_JsonNodeGetItemCount(arr));

        item = OCI_JsonNodeGetItem(arr, 1);
        ASSERT_NE(nullptr, item);
        ASSERT_EQ(String(OCI_TEXT("replacement")), String(OCI_JsonNodeGetString(item, nullptr)));
        OCI_JsonNodeFree(item);

        item = OCI_JsonNodeGetItem(arr, 2);
        ASSERT_NE(nullptr, item);
        ASSERT_EQ(String(OCI_TEXT("one")), String(OCI_JsonNodeGetString(item, nullptr)));
        OCI_JsonNodeFree(item);

        ASSERT_TRUE(OCI_JsonNodeRemoveItem(arr, 4));
        ASSERT_EQ(4u, OCI_JsonNodeGetItemCount(arr));
        ASSERT_FALSE(OCI_JsonNodeRemoveItem(arr, 4));

        OCI_JsonNode* invalid = OCI_JsonNodeCreateString(json, OCI_TEXT("invalid"), 0);
        ASSERT_FALSE(OCI_JsonNodeInsertItem(arr, 5, invalid));
        OCI_JsonNodeFree(invalid);

        ASSERT_EQ(2u, OCI_JsonNodeRemoveItems(arr, 0, 2));
        ASSERT_EQ(2u, OCI_JsonNodeGetItemCount(arr));

        item = OCI_JsonNodeGetItem(arr, 0);
        ASSERT_NE(nullptr, item);
        ASSERT_EQ(String(OCI_TEXT("one")), String(OCI_JsonNodeGetString(item, nullptr)));
        OCI_JsonNodeFree(item);

        item = OCI_JsonNodeGetItem(arr, 1);
        ASSERT_NE(nullptr, item);
        ASSERT_EQ(String(OCI_TEXT("two")), String(OCI_JsonNodeGetString(item, nullptr)));
        OCI_JsonNodeFree(item);

        OCI_JsonNodeFree(zero);
        OCI_JsonNodeFree(one);
        OCI_JsonNodeFree(two);
        OCI_JsonNodeFree(three);
        OCI_JsonNodeFree(first);
        OCI_JsonNodeFree(replacement);
        OCI_JsonNodeFree(arr);

        ASSERT_TRUE(OCI_JsonFree(json));
        ASSERT_TRUE(OCI_ConnectionFree(conn));
    }

    TEST(TestJsonNodeArray, GetItem_OutOfRangeIndex_ReturnsNull)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        const auto env = GetEnvironment(nullptr);
        const auto conn = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        const auto json = OCI_JsonCreate(conn);
        ASSERT_NE(nullptr, json);
        ASSERT_TRUE(OCI_JsonLoadText(json, OCI_TEXT("[1,2,3]"), 7, OCI_JTV_ALLOW_NONE, OCI_JTE_DETECT));
        const auto root = OCI_JsonGetRoot(json);
        ASSERT_NE(nullptr, root);

        ASSERT_EQ(nullptr, OCI_JsonNodeGetItem(root, 99));
        ASSERT_EQ(3u, OCI_JsonNodeGetItemCount(root));

        OCI_JsonNodeFree(root);
        OCI_JsonFree(json);
        ASSERT_TRUE(OCI_ConnectionFree(conn));
    }

    class TestJsonNodeArrayNullArgs : public ::testing::TestWithParam<NullArgCase> {};

    TEST_P(TestJsonNodeArrayNullArgs, CalledWithNullHandle_ReturnsFailure)
    {
        RunNullArgCase(GetParam());
    }

    INSTANTIATE_TEST_CASE_P(NullArgs, TestJsonNodeArrayNullArgs,
        ::testing::ValuesIn(NullArgCases
        {
            { "JsonNodeAppendItem", [] { return !OCI_JsonNodeAppendItem(nullptr, nullptr); } },
            { "JsonNodeGetItem", [] { return nullptr == OCI_JsonNodeGetItem(nullptr, 1); } },
            { "JsonNodeGetItemCount", [] { return 0 == OCI_JsonNodeGetItemCount(nullptr); } },
            { "JsonNodeInsertItem", [] { return !OCI_JsonNodeInsertItem(nullptr, 1, nullptr); } },
            { "JsonNodeRemoveItem", [] { return !OCI_JsonNodeRemoveItem(nullptr, 1); } },
            { "JsonNodeRemoveItems", [] { return 0 == OCI_JsonNodeRemoveItems(nullptr, 1, 1); } },
            { "JsonNodeSetItem", [] { return !OCI_JsonNodeSetItem(nullptr, 1, nullptr); } },
        }));

}
