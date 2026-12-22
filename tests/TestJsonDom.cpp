#include "ocilib_tests.h"
#include "TestFeatures.h"
#include "NullArgs.h"

#include <cstring>

using namespace ocilib;

namespace
{
    OCI_Json* JsonFromText(OCI_Connection* conn, const OCI_Char* text)
    {
        OCI_Json* json = OCI_JsonCreate(conn);
        if (!json) return nullptr;
        if (!OCI_JsonLoadText(json, text, 0, OCI_JTV_ALLOW_ALL, OCI_JTE_DETECT))
        {
            OCI_JsonFree(json);
            return nullptr;
        }
        return json;
    }

}

namespace TestCApi
{
    TEST(TestJsonDom, MutableFlagAndRootNode_ReflectState)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        auto env = GetEnvironment(nullptr);
        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, conn);

        const auto json = OCI_JsonCreate(conn);
        ASSERT_NE(nullptr, json);
        ASSERT_TRUE(OCI_JsonSetMutable(json, TRUE));
        ASSERT_TRUE(OCI_JsonIsMutable(json));

        ASSERT_TRUE(OCI_JsonLoadText(json, OCI_TEXT("null"), 0, OCI_JTV_ALLOW_ALL, OCI_JTE_DETECT));

        OCI_JsonNode* oldRoot = OCI_JsonGetRoot(json);
        ASSERT_NE(nullptr, oldRoot);
        ASSERT_EQ(OCI_JNT_NULL, OCI_JsonNodeGetType(oldRoot));
        ASSERT_TRUE(OCI_JsonNodeIsNull(oldRoot));
        OCI_JsonNodeFree(oldRoot);

        OCI_JsonNode* root = OCI_JsonNodeCreateObject(json);
        ASSERT_NE(nullptr, root);

        OCI_JsonNode* name = OCI_JsonNodeCreateString(json, OCI_TEXT("test"), 0);
        ASSERT_NE(nullptr, name);
        ASSERT_TRUE(OCI_JsonNodeSetField(root, OCI_TEXT("name"), name));

        ASSERT_TRUE(OCI_JsonSetRoot(json, root));

        OCI_JsonNodeFree(name);
        OCI_JsonNodeFree(root);

        OCI_JsonNode* verify = OCI_JsonGetRoot(json);
        ASSERT_NE(nullptr, verify);
        ASSERT_EQ(OCI_JNT_OBJECT, OCI_JsonNodeGetType(verify));
        ASSERT_EQ(1u, OCI_JsonNodeGetFieldCount(verify));

        OCI_JsonNode* nameField = OCI_JsonNodeGetFieldByName(verify, OCI_TEXT("name"));
        ASSERT_NE(nullptr, nameField);
        ASSERT_EQ(OCI_JNT_STRING, OCI_JsonNodeGetType(nameField));
        ASSERT_EQ(String(OCI_TEXT("test")), String(OCI_JsonNodeGetString(nameField, nullptr)));

        OCI_JsonNodeFree(nameField);
        OCI_JsonNodeFree(verify);
        ASSERT_TRUE(OCI_JsonFree(json));
        ASSERT_TRUE(OCI_ConnectionFree(conn));
    }

    TEST(TestJsonDom, NavigateDomNodes_ReachesExpectedNodes)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        auto env = GetEnvironment(nullptr);
        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, conn);

        const auto json = JsonFromText(conn, OCI_TEXT("{\"name\":\"test\",\"items\":[1,2,3]}"));
        ASSERT_NE(nullptr, json);

        ASSERT_TRUE(OCI_JsonSetMutable(json, TRUE));

        OCI_JsonNode* root = OCI_JsonGetRoot(json);
        ASSERT_NE(nullptr, root);
        ASSERT_EQ(OCI_JNT_OBJECT, OCI_JsonNodeGetType(root));
        ASSERT_EQ(2u, OCI_JsonNodeGetFieldCount(root));

        const OCI_Char* fieldName = OCI_JsonNodeGetFieldName(root, 1);
        ASSERT_NE(nullptr, fieldName);
        ASSERT_FALSE(String(fieldName).empty());

        OCI_JsonNode* name = OCI_JsonNodeGetFieldByName(root, OCI_TEXT("name"));
        ASSERT_NE(nullptr, name);
        ASSERT_EQ(OCI_JNT_STRING, OCI_JsonNodeGetType(name));
        ASSERT_EQ(String(OCI_TEXT("test")), String(OCI_JsonNodeGetString(name, nullptr)));

        OCI_JsonNode* items = OCI_JsonNodeGetFieldByIndex(root, 1);
        ASSERT_NE(nullptr, items);
        ASSERT_EQ(OCI_JNT_ARRAY, OCI_JsonNodeGetType(items));
        ASSERT_EQ(3u, OCI_JsonNodeGetItemCount(items));

        OCI_JsonNode* item2 = OCI_JsonNodeGetItem(items, 1);
        ASSERT_NE(nullptr, item2);
        ASSERT_EQ(OCI_JNT_NUMBER, OCI_JsonNodeGetType(item2));

        OCI_Number* num = OCI_JsonNodeGetNumber(item2);
        ASSERT_NE(nullptr, num);
        OCI_Double val = 0.0;
        ASSERT_TRUE(OCI_NumberGetValue(num, OCI_NUM_DOUBLE, &val));
        ASSERT_DOUBLE_EQ(2.0, val);
        ASSERT_TRUE(OCI_NumberFree(num));

        OCI_JsonNodeFree(item2);
        OCI_JsonNodeFree(items);
        OCI_JsonNodeFree(name);
        OCI_JsonNodeFree(root);
        ASSERT_TRUE(OCI_JsonFree(json));
        ASSERT_TRUE(OCI_ConnectionFree(conn));
    }

    /* -------------------------------------------------------------------------
       Parameterized: create/get/set round-trip per JSON node type
       ------------------------------------------------------------------------- */

    struct JsonNodeTypeCase
    {
        const char* name;
        void (*run)(OCI_Environment*, OCI_Json*, OCI_JsonNode*);
    };

    void PrintTo(const JsonNodeTypeCase& c, std::ostream* os) { *os << c.name; }

    static void NodeString(OCI_Environment*, OCI_Json* json, OCI_JsonNode* root)
    {
        OCI_JsonNode* n = OCI_JsonNodeCreateString(json, OCI_TEXT("old"), 0);
        ASSERT_NE(nullptr, n);
        ASSERT_TRUE(OCI_JsonNodeSetString(n, OCI_TEXT("new"), 0));
        EXPECT_EQ(String(OCI_TEXT("new")), String(OCI_JsonNodeGetString(n, nullptr)));
        OCI_JsonNodeSetField(root, OCI_TEXT("str"), n);
        OCI_JsonNodeFree(n);
    }
    static void NodeNumber(OCI_Environment* env, OCI_Json* json, OCI_JsonNode* root)
    {
        OCI_Number* num = OCI_NumberCreate(env);
        ASSERT_NE(nullptr, num);
        OCI_Double v = 3.14;
        ASSERT_TRUE(OCI_NumberSetValue(num, OCI_NUM_DOUBLE, &v));
        OCI_JsonNode* n = OCI_JsonNodeCreateNumber(json, num);
        ASSERT_NE(nullptr, n);
        ASSERT_EQ(OCI_JNT_NUMBER, OCI_JsonNodeGetType(n));
        ASSERT_TRUE(OCI_NumberFree(num));
        OCI_Number* out = OCI_JsonNodeGetNumber(n);
        ASSERT_NE(nullptr, out);
        OCI_Double vOut = 0.0;
        ASSERT_TRUE(OCI_NumberGetValue(out, OCI_NUM_DOUBLE, &vOut));
        EXPECT_DOUBLE_EQ(3.14, vOut);
        ASSERT_TRUE(OCI_NumberFree(out));
        OCI_Number* num2 = OCI_NumberCreate(env);
        v = 2.718;
        ASSERT_TRUE(OCI_NumberSetValue(num2, OCI_NUM_DOUBLE, &v));
        ASSERT_TRUE(OCI_JsonNodeSetNumber(n, num2));
        ASSERT_TRUE(OCI_NumberFree(num2));
        out = OCI_JsonNodeGetNumber(n);
        ASSERT_TRUE(OCI_NumberGetValue(out, OCI_NUM_DOUBLE, &vOut));
        EXPECT_DOUBLE_EQ(2.718, vOut);
        ASSERT_TRUE(OCI_NumberFree(out));
        OCI_JsonNodeSetField(root, OCI_TEXT("num"), n);
        OCI_JsonNodeFree(n);
    }
    static void NodeBoolean(OCI_Environment*, OCI_Json* json, OCI_JsonNode* root)
    {
        OCI_JsonNode* n = OCI_JsonNodeCreateBoolean(json, TRUE);
        ASSERT_NE(nullptr, n);
        ASSERT_TRUE(OCI_JsonNodeGetBoolean(n));
        ASSERT_TRUE(OCI_JsonNodeSetBoolean(n, FALSE));
        EXPECT_FALSE(OCI_JsonNodeGetBoolean(n));
        OCI_JsonNodeSetField(root, OCI_TEXT("bool"), n);
        OCI_JsonNodeFree(n);
    }
    static void NodeNull(OCI_Environment*, OCI_Json* json, OCI_JsonNode* root)
    {
        OCI_JsonNode* n = OCI_JsonNodeCreateNull(json);
        ASSERT_NE(nullptr, n);
        ASSERT_TRUE(OCI_JsonNodeIsNull(n));
        ASSERT_TRUE(OCI_JsonNodeSetNull(n));
        EXPECT_TRUE(OCI_JsonNodeIsNull(n));
        OCI_JsonNodeSetField(root, OCI_TEXT("nil"), n);
        OCI_JsonNodeFree(n);
    }
    static void NodeBinary(OCI_Environment*, OCI_Json* json, OCI_JsonNode* root)
    {
        unsigned char d1[] = { 0xAB, 0xCD, 0xEF };
        unsigned char d2[] = { 0x12, 0x34 };
        OCI_JsonNode* n = OCI_JsonNodeCreateBinary(json, d1, 3);
        ASSERT_NE(nullptr, n);
        OCI_UInt32 len = 0;
        const void* val = OCI_JsonNodeGetBinary(n, &len);
        ASSERT_EQ(3u, len);
        ASSERT_EQ(0, memcmp(val, d1, 3));
        ASSERT_TRUE(OCI_JsonNodeSetBinary(n, d2, 2));
        val = OCI_JsonNodeGetBinary(n, &len);
        EXPECT_EQ(2u, len);
        EXPECT_EQ(0, memcmp(val, d2, 2));
        OCI_JsonNodeSetField(root, OCI_TEXT("bin"), n);
        OCI_JsonNodeFree(n);
    }
    static void NodeDate(OCI_Environment* env, OCI_Json* json, OCI_JsonNode* root)
    {
        OCI_Date* date = OCI_DateCreate(env);
        ASSERT_NE(nullptr, date);
        ASSERT_TRUE(OCI_DateSetDate(date, 2024, 5, 15));
        OCI_JsonNode* n = OCI_JsonNodeCreateDate(json, date);
        ASSERT_NE(nullptr, n);
        ASSERT_EQ(OCI_JNT_DATE, OCI_JsonNodeGetType(n));
        ASSERT_TRUE(OCI_DateFree(date));
        OCI_Date* out = OCI_JsonNodeGetDate(n);
        ASSERT_NE(nullptr, out);
        OCI_Int32 y = 0, m = 0, d = 0;
        ASSERT_TRUE(OCI_DateGetDate(out, &y, &m, &d));
        EXPECT_EQ(2024, y); EXPECT_EQ(5, m); EXPECT_EQ(15, d);
        ASSERT_TRUE(OCI_DateFree(out));
        OCI_Date* d2 = OCI_DateCreate(env);
        ASSERT_TRUE(OCI_DateSetDate(d2, 2025, 6, 20));
        ASSERT_TRUE(OCI_JsonNodeSetDate(n, d2));
        ASSERT_TRUE(OCI_DateFree(d2));
        out = OCI_JsonNodeGetDate(n);
        ASSERT_TRUE(OCI_DateGetDate(out, &y, &m, &d));
        EXPECT_EQ(2025, y); EXPECT_EQ(6, m); EXPECT_EQ(20, d);
        ASSERT_TRUE(OCI_DateFree(out));
        OCI_JsonNodeSetField(root, OCI_TEXT("date"), n);
        OCI_JsonNodeFree(n);
    }
    static void NodeTimestamp(OCI_Environment* env, OCI_Json* json, OCI_JsonNode* root)
    {
        OCI_Timestamp* ts = OCI_TimestampCreate(env, OCI_TIMESTAMP);
        ASSERT_NE(nullptr, ts);
        ASSERT_TRUE(OCI_TimestampConstruct(ts, 2024, 5, 15, 10, 30, 0, 0, nullptr));
        OCI_JsonNode* n = OCI_JsonNodeCreateTimestamp(json, ts);
        ASSERT_NE(nullptr, n);
        ASSERT_EQ(OCI_JNT_TIMESTAMP, OCI_JsonNodeGetType(n));
        ASSERT_TRUE(OCI_TimestampFree(ts));
        OCI_Timestamp* out = OCI_JsonNodeGetTimestamp(n);
        ASSERT_NE(nullptr, out);
        OCI_Int32 y = 0, m = 0, d = 0, h = 0, mn = 0, s = 0, f = 0;
        ASSERT_TRUE(OCI_TimestampGetDateTime(out, &y, &m, &d, &h, &mn, &s, &f));
        EXPECT_EQ(2024, y); EXPECT_EQ(5, m); EXPECT_EQ(15, d); EXPECT_EQ(10, h); EXPECT_EQ(30, mn);
        ASSERT_TRUE(OCI_TimestampFree(out));
        OCI_Timestamp* t2 = OCI_TimestampCreate(env, OCI_TIMESTAMP);
        ASSERT_TRUE(OCI_TimestampConstruct(t2, 2025, 6, 20, 14, 45, 0, 0, nullptr));
        ASSERT_TRUE(OCI_JsonNodeSetTimestamp(n, t2));
        ASSERT_TRUE(OCI_TimestampFree(t2));
        out = OCI_JsonNodeGetTimestamp(n);
        ASSERT_TRUE(OCI_TimestampGetDateTime(out, &y, &m, &d, &h, &mn, &s, &f));
        EXPECT_EQ(2025, y); EXPECT_EQ(6, m); EXPECT_EQ(20, d); EXPECT_EQ(14, h); EXPECT_EQ(45, mn);
        ASSERT_TRUE(OCI_TimestampFree(out));
        OCI_JsonNodeSetField(root, OCI_TEXT("ts"), n);
        OCI_JsonNodeFree(n);
    }
    static void NodeInterval(OCI_Environment* env, OCI_Json* json, OCI_JsonNode* root)
    {
        OCI_Interval* itv = OCI_IntervalCreate(env, OCI_INTERVAL_YM);
        ASSERT_NE(nullptr, itv);
        ASSERT_TRUE(OCI_IntervalSetYearMonth(itv, 1, 6));
        OCI_JsonNode* n = OCI_JsonNodeCreateInterval(json, itv);
        ASSERT_NE(nullptr, n);
        ASSERT_EQ(OCI_JNT_INTERVAL, OCI_JsonNodeGetType(n));
        ASSERT_TRUE(OCI_IntervalFree(itv));
        OCI_Interval* out = OCI_JsonNodeGetInterval(n);
        ASSERT_NE(nullptr, out);
        OCI_Int32 y = 0, m = 0;
        ASSERT_TRUE(OCI_IntervalGetYearMonth(out, &y, &m));
        EXPECT_EQ(1, y); EXPECT_EQ(6, m);
        ASSERT_TRUE(OCI_IntervalFree(out));
        OCI_Interval* i2 = OCI_IntervalCreate(env, OCI_INTERVAL_YM);
        ASSERT_TRUE(OCI_IntervalSetYearMonth(i2, 2, 3));
        ASSERT_TRUE(OCI_JsonNodeSetInterval(n, i2));
        ASSERT_TRUE(OCI_IntervalFree(i2));
        out = OCI_JsonNodeGetInterval(n);
        ASSERT_TRUE(OCI_IntervalGetYearMonth(out, &y, &m));
        EXPECT_EQ(2, y); EXPECT_EQ(3, m);
        ASSERT_TRUE(OCI_IntervalFree(out));
        OCI_JsonNodeSetField(root, OCI_TEXT("iv"), n);
        OCI_JsonNodeFree(n);
    }

    class TestJsonNodeCreate : public ::testing::TestWithParam<JsonNodeTypeCase>
    {
    protected:
        OCI_Environment* env = nullptr;
        OCI_Connection* conn = nullptr;
        OCI_Json* json = nullptr;
        OCI_JsonNode* root = nullptr;

        void SetUp() override
        {
        if (!FeatureAvailableCaps(OCI_FEATURE_JSON)) return;
            env = GetEnvironment(nullptr);
            ASSERT_NE(nullptr, env);
            conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
            ASSERT_NE(nullptr, conn);
            json = OCI_JsonCreate(conn);
            ASSERT_NE(nullptr, json);
            ASSERT_TRUE(OCI_JsonSetMutable(json, TRUE));
            ASSERT_TRUE(OCI_JsonLoadText(json, OCI_TEXT("null"), 0, OCI_JTV_ALLOW_ALL, OCI_JTE_DETECT));
            root = OCI_JsonNodeCreateObject(json);
            ASSERT_NE(nullptr, root);
        }

        void TearDown() override
        {
            if (root) OCI_JsonNodeFree(root);
            if (json) OCI_JsonFree(json);
            if (conn) OCI_ConnectionFree(conn);
        }
    };

    TEST_P(TestJsonNodeCreate, CreateSetGetAndAttach_RoundTripsValue)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        GetParam().run(env, json, root);

        EXPECT_EQ(1u, OCI_JsonNodeGetFieldCount(root));
    }

    INSTANTIATE_TEST_CASE_P(NodeType, TestJsonNodeCreate,
        ::testing::Values(
            JsonNodeTypeCase{ "String",    NodeString },
            JsonNodeTypeCase{ "Number",    NodeNumber },
            JsonNodeTypeCase{ "Boolean",   NodeBoolean },
            JsonNodeTypeCase{ "Null",      NodeNull },
            JsonNodeTypeCase{ "Binary",    NodeBinary },
            JsonNodeTypeCase{ "Date",      NodeDate },
            JsonNodeTypeCase{ "Timestamp", NodeTimestamp },
            JsonNodeTypeCase{ "Interval",  NodeInterval }));

    class TestJsonDomCreate : public ::testing::Test
    {
    protected:
        OCI_Environment* env = nullptr;
        OCI_Connection* conn = nullptr;
        OCI_Json* json = nullptr;
        OCI_JsonNode* root = nullptr;

        void SetUp() override
        {
        if (!FeatureAvailableCaps(OCI_FEATURE_JSON)) return;
            env = GetEnvironment(nullptr);
            ASSERT_NE(nullptr, env);
            conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
            ASSERT_NE(nullptr, conn);
            json = OCI_JsonCreate(conn);
            ASSERT_NE(nullptr, json);
            ASSERT_TRUE(OCI_JsonSetMutable(json, TRUE));
            ASSERT_TRUE(OCI_JsonLoadText(json, OCI_TEXT("null"), 0, OCI_JTV_ALLOW_ALL, OCI_JTE_DETECT));
            root = OCI_JsonNodeCreateObject(json);
            ASSERT_NE(nullptr, root);
        }

        void TearDown() override
        {
            if (root) OCI_JsonNodeFree(root);
            if (json) OCI_JsonFree(json);
            if (conn) OCI_ConnectionFree(conn);
        }
    };

    TEST_F(TestJsonDomCreate, CreateNodeWithStringType_ReturnsStringNode)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        OCI_JsonNode* generic = OCI_JsonNodeCreate(json, OCI_JNT_STRING);
        ASSERT_NE(nullptr, generic);
        EXPECT_EQ(OCI_JNT_STRING, OCI_JsonNodeGetType(generic));
        ASSERT_TRUE(OCI_JsonNodeSetString(generic, OCI_TEXT("generic"), 0));
        EXPECT_EQ(String(OCI_TEXT("generic")), String(OCI_JsonNodeGetString(generic, nullptr)));
        OCI_JsonNodeSetField(root, OCI_TEXT("generic"), generic);
        OCI_JsonNodeFree(generic);
    }

    TEST_F(TestJsonDomCreate, ArrayOpsOnCreatedArray_ManageItems)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        OCI_JsonNode* arr = OCI_JsonNodeCreateArray(json);
        ASSERT_NE(nullptr, arr);
        EXPECT_EQ(OCI_JNT_ARRAY, OCI_JsonNodeGetType(arr));

        OCI_Number* nA = OCI_NumberCreate(env);
        OCI_Number* nB = OCI_NumberCreate(env);
        OCI_Double v = 1.0;
        ASSERT_TRUE(OCI_NumberSetValue(nA, OCI_NUM_DOUBLE, &v));
        v = 2.0;
        ASSERT_TRUE(OCI_NumberSetValue(nB, OCI_NUM_DOUBLE, &v));
        OCI_JsonNode* item1 = OCI_JsonNodeCreateNumber(json, nA);
        OCI_JsonNode* item2 = OCI_JsonNodeCreateNumber(json, nB);
        ASSERT_TRUE(OCI_NumberFree(nA));
        ASSERT_TRUE(OCI_NumberFree(nB));
        OCI_JsonNode* item3 = OCI_JsonNodeCreateString(json, OCI_TEXT("three"), 0);

        ASSERT_TRUE(OCI_JsonNodeAppendItem(arr, item1));
        ASSERT_TRUE(OCI_JsonNodeAppendItem(arr, item2));
        ASSERT_TRUE(OCI_JsonNodeSetItem(arr, 1, item3));

        EXPECT_EQ(2u, OCI_JsonNodeGetItemCount(arr));
        OCI_JsonNode* chk = OCI_JsonNodeGetItem(arr, 1);
        ASSERT_NE(nullptr, chk);
        EXPECT_EQ(OCI_JNT_STRING, OCI_JsonNodeGetType(chk));
        EXPECT_EQ(String(OCI_TEXT("three")), String(OCI_JsonNodeGetString(chk, nullptr)));

        OCI_JsonNodeFree(chk);
        OCI_JsonNodeFree(item1);
        OCI_JsonNodeFree(item2);
        OCI_JsonNodeFree(item3);
        OCI_JsonNodeSetField(root, OCI_TEXT("arr"), arr);
        OCI_JsonNodeFree(arr);
    }

    TEST_F(TestJsonDomCreate, SetRootOnJson_AttachesObjectAsRoot)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        ASSERT_TRUE(OCI_JsonSetRoot(json, root));

        OCI_JsonNode* fetched = OCI_JsonGetRoot(json);
        EXPECT_NE(nullptr, fetched);
        OCI_JsonNodeFree(fetched);
    }

    /* -------------------------------------------------------------------------
       Shared DOM fixture: mutable {"name":"test","arr":["one","two"],"num":123}
       ------------------------------------------------------------------------- */

    class TestJsonDomOps : public ::testing::Test
    {
    protected:
        OCI_Environment* env = nullptr;
        OCI_Connection* conn = nullptr;
        OCI_Json* json = nullptr;
        OCI_JsonNode* obj = nullptr;

        void SetUp() override
        {
        if (!FeatureAvailableCaps(OCI_FEATURE_JSON)) return;
            env = GetEnvironment(nullptr);
            ASSERT_NE(nullptr, env);
            conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
            ASSERT_NE(nullptr, conn);
            json = OCI_JsonCreate(conn);
            ASSERT_NE(nullptr, json);
            ASSERT_TRUE(OCI_JsonSetMutable(json, TRUE));
            ASSERT_TRUE(OCI_JsonLoadText(json, OCI_TEXT("{\"name\":\"test\",\"arr\":[\"one\",\"two\"],\"num\":123}"),
                                         0, OCI_JTV_ALLOW_ALL, OCI_JTE_DETECT));
            obj = OCI_JsonGetRoot(json);
            ASSERT_NE(nullptr, obj);
        }

        void TearDown() override
        {
            if (obj) OCI_JsonNodeFree(obj);
            if (json) OCI_JsonFree(json);
            if (conn) OCI_ConnectionFree(conn);
        }

        OCI_JsonNode* GetArr()
        {
            return OCI_JsonNodeGetFieldByName(obj, OCI_TEXT("arr"));
        }
    };

    TEST_F(TestJsonDomOps, GetFieldByNameOnExistingField_ReturnsFieldValue)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        ASSERT_TRUE(OCI_JsonNodeHasField(obj, OCI_TEXT("name")));

        OCI_JsonNode* name = OCI_JsonNodeGetFieldByName(obj, OCI_TEXT("name"));

        ASSERT_NE(nullptr, name);
        EXPECT_EQ(String(OCI_TEXT("test")), String(OCI_JsonNodeGetString(name, nullptr)));

        OCI_JsonNodeFree(name);
    }

    TEST_F(TestJsonDomOps, HasFieldOnUnknownField_ReturnsFalse)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        EXPECT_FALSE(OCI_JsonNodeHasField(obj, OCI_TEXT("missing")));
    }

    TEST_F(TestJsonDomOps, RemoveFieldOnExistingField_RemovesIt)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        ASSERT_TRUE(OCI_JsonNodeRemoveField(obj, OCI_TEXT("name")));

        EXPECT_FALSE(OCI_JsonNodeHasField(obj, OCI_TEXT("name")));
    }

    TEST_F(TestJsonDomOps, GetByPathOnArrayItem_ReturnsItem)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        OCI_JsonNode* node = OCI_JsonNodeGetByPath(obj, OCI_TEXT("$.arr[0]"));

        ASSERT_NE(nullptr, node);
        EXPECT_EQ(String(OCI_TEXT("one")), String(OCI_JsonNodeGetString(node, nullptr)));

        OCI_JsonNodeFree(node);
    }

    TEST_F(TestJsonDomOps, GetByPathOnOutOfRangeIndex_ReturnsNull)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        EXPECT_EQ(nullptr, OCI_JsonNodeGetByPath(obj, OCI_TEXT("$.arr[5]")));
        EXPECT_EQ(nullptr, OCI_GetLastError());
    }

    TEST_F(TestJsonDomOps, GetByPathWithOverflowingIndex_ReturnsNull)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);

        /* 2^32+1 wraps to array index 1 when the decimal conversion overflows;
           the path must not match any node instead of returning the wrong one */

        EXPECT_EQ(nullptr, OCI_JsonNodeGetByPath(obj, OCI_TEXT("$.arr[4294967297]")));
        EXPECT_EQ(nullptr, OCI_JsonNodeGetByPath(obj, OCI_TEXT("$.arr[99999999999999999999]")));
    }

    TEST_F(TestJsonDomOps, FreeNodeOnOrphanedCreatedNode_DoesNotCorruptDocument)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);

        /* a created node never attached to the tree is an orphan owned by the
           document arena; freeing its wrapper must reclaim it without touching
           the document content */

        OCI_JsonNode* orphan = OCI_JsonNodeCreateString(json, OCI_TEXT("dangling"), 0);
        ASSERT_NE(nullptr, orphan);
        ASSERT_TRUE(OCI_JsonNodeFree(orphan));

        OCI_Char   buffer[512];
        OCI_Size length = (OCI_UInt32) sizeof(buffer) - 1;

        ASSERT_TRUE(OCI_JsonToText(json, 0, buffer, &length));
        EXPECT_NE(String::npos, String(buffer).find(OCI_TEXT("\"name\":\"test\"")));
    }

    TEST_F(TestJsonDomOps, FreeRootWrapperThenMutateAttachedField_Succeeds)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);

        /* regression: freeing the root wrapper must not release any DOM node;
           the field fetched beforehand must stay mutable afterwards */

        OCI_JsonNode* name = OCI_JsonNodeGetFieldByName(obj, OCI_TEXT("name"));
        ASSERT_NE(nullptr, name);

        ASSERT_TRUE(OCI_JsonNodeFree(obj));
        obj = nullptr;

        ASSERT_TRUE(OCI_JsonNodeSetString(name, OCI_TEXT("changed"), 0));

        OCI_Char   buffer[512];
        OCI_Size length = (OCI_UInt32) sizeof(buffer) - 1;

        ASSERT_TRUE(OCI_JsonToText(json, 0, buffer, &length));
        EXPECT_NE(String::npos, String(buffer).find(OCI_TEXT("\"name\":\"changed\"")));

        OCI_JsonNodeFree(name);
    }

    TEST_F(TestJsonDomOps, SetStringOnAttachedField_UpdatesDocument)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        OCI_JsonNode* name = OCI_JsonNodeGetFieldByName(obj, OCI_TEXT("name"));

        ASSERT_NE(nullptr, name);
        ASSERT_TRUE(OCI_JsonNodeSetString(name, OCI_TEXT("changed"), 0));

        OCI_Char      buffer[512];
        OCI_Size length = (OCI_UInt32) sizeof(buffer) - 1;

        ASSERT_TRUE(OCI_JsonToText(json, 0, buffer, &length));
        EXPECT_NE(String::npos, String(buffer).find(OCI_TEXT("\"name\":\"changed\"")));

        OCI_JsonNodeFree(name);
    }

    TEST_F(TestJsonDomOps, SetStringOnAttachedArrayItem_ReplacesElement)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        OCI_JsonNode* arr  = GetArr();
        OCI_JsonNode* item = OCI_JsonNodeGetItem(arr, 0);

        ASSERT_NE(nullptr, arr);
        ASSERT_NE(nullptr, item);
        ASSERT_TRUE(OCI_JsonNodeSetString(item, OCI_TEXT("REPL"), 0));

        OCI_Char      buffer[512];
        OCI_Size length = (OCI_UInt32) sizeof(buffer) - 1;

        ASSERT_TRUE(OCI_JsonToText(json, 0, buffer, &length));
        EXPECT_NE(String::npos, String(buffer).find(OCI_TEXT("\"arr\":[\"REPL\",\"two\"]")));

        OCI_JsonNodeFree(item);
        OCI_JsonNodeFree(arr);
    }

    TEST_F(TestJsonDomOps, SetStringOnNewlyAttachedNodes_UpdatesDocument)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);

        OCI_JsonNode* field = OCI_JsonNodeCreateString(json, OCI_TEXT("before"), 0);
        ASSERT_NE(nullptr, field);
        ASSERT_TRUE(OCI_JsonNodeSetField(obj, OCI_TEXT("added"), field));
        ASSERT_TRUE(OCI_JsonNodeSetString(field, OCI_TEXT("after"), 0));

        OCI_JsonNode* arr = GetArr();
        ASSERT_NE(nullptr, arr);

        OCI_JsonNode* item = OCI_JsonNodeCreateString(json, OCI_TEXT("before"), 0);
        ASSERT_NE(nullptr, item);
        ASSERT_TRUE(OCI_JsonNodeAppendItem(arr, item));
        ASSERT_TRUE(OCI_JsonNodeSetString(item, OCI_TEXT("replaced"), 0));

        OCI_Char   buffer[512];
        OCI_Size length = (OCI_UInt32) sizeof(buffer) - 1;

        ASSERT_TRUE(OCI_JsonToText(json, 0, buffer, &length));
        EXPECT_NE(String::npos, String(buffer).find(OCI_TEXT("\"added\":\"after\"")));
        EXPECT_NE(String::npos, String(buffer).find(OCI_TEXT("\"arr\":[\"one\",\"two\",\"replaced\"]")));

        OCI_JsonNodeFree(item);
        OCI_JsonNodeFree(arr);
        OCI_JsonNodeFree(field);
    }

    TEST_F(TestJsonDomOps, SetStringOnDetachedNode_StillWorks)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        OCI_JsonNode* node = OCI_JsonNodeCreateString(json, OCI_TEXT("before"), 0);

        ASSERT_NE(nullptr, node);
        ASSERT_TRUE(OCI_JsonNodeSetString(node, OCI_TEXT("after"), 0));

        OCI_UInt32 length = 0;
        const OCI_Char *str   = OCI_JsonNodeGetString(node, &length);

        ASSERT_NE(nullptr, str);
        EXPECT_EQ(5u, length);
        EXPECT_EQ(0, memcmp(str, OCI_TEXT("after"), 5 * sizeof(OCI_Char)));

        OCI_JsonNodeFree(node);
    }

    TEST_F(TestJsonDomOps, GetByPathOnUnknownField_ReturnsNull)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        EXPECT_EQ(nullptr, OCI_JsonNodeGetByPath(obj, OCI_TEXT("$.missing")));
        EXPECT_EQ(nullptr, OCI_GetLastError());
    }

    TEST_F(TestJsonDomOps, AppendItemOnArray_AddsItemAtEnd)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        OCI_JsonNode* arr = GetArr();
        ASSERT_NE(nullptr, arr);
        ASSERT_EQ(2u, OCI_JsonNodeGetItemCount(arr));
        OCI_JsonNode* s3 = OCI_JsonNodeCreateString(json, OCI_TEXT("three"), 0);
        ASSERT_NE(nullptr, s3);

        ASSERT_TRUE(OCI_JsonNodeAppendItem(arr, s3));

        EXPECT_EQ(3u, OCI_JsonNodeGetItemCount(arr));

        OCI_JsonNodeFree(s3);
        OCI_JsonNodeFree(arr);
    }

    TEST_F(TestJsonDomOps, InsertItemOnArray_InsertsItemAtIndex)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        OCI_JsonNode* arr = GetArr();
        ASSERT_NE(nullptr, arr);
        OCI_JsonNode* s2 = OCI_JsonNodeCreateString(json, OCI_TEXT("inserted"), 0);
        ASSERT_NE(nullptr, s2);

        ASSERT_TRUE(OCI_JsonNodeInsertItem(arr, 1, s2));

        EXPECT_EQ(3u, OCI_JsonNodeGetItemCount(arr));
        OCI_JsonNode* chk = OCI_JsonNodeGetItem(arr, 1);
        ASSERT_NE(nullptr, chk);
        EXPECT_EQ(String(OCI_TEXT("inserted")), String(OCI_JsonNodeGetString(chk, nullptr)));

        OCI_JsonNodeFree(chk);
        OCI_JsonNodeFree(s2);
        OCI_JsonNodeFree(arr);
    }

    TEST_F(TestJsonDomOps, RemoveItemOnArray_RemovesItemAtIndex)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        OCI_JsonNode* arr = GetArr();
        ASSERT_NE(nullptr, arr);
        ASSERT_EQ(2u, OCI_JsonNodeGetItemCount(arr));

        ASSERT_TRUE(OCI_JsonNodeRemoveItem(arr, 1));

        EXPECT_EQ(1u, OCI_JsonNodeGetItemCount(arr));

        OCI_JsonNodeFree(arr);
    }

    TEST_F(TestJsonDomOps, GetParentOnArrayItem_ReturnsArrayNode)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        OCI_JsonNode* arr = GetArr();
        ASSERT_NE(nullptr, arr);
        OCI_JsonNode* it = OCI_JsonNodeGetItem(arr, 0);
        ASSERT_NE(nullptr, it);

        OCI_JsonNode* par = OCI_JsonNodeGetParent(it);

        ASSERT_NE(nullptr, par);
        EXPECT_EQ(OCI_JNT_ARRAY, OCI_JsonNodeGetType(par));

        OCI_JsonNodeFree(par);
        OCI_JsonNodeFree(it);
        OCI_JsonNodeFree(arr);
    }

    TEST_F(TestJsonDomOps, GetParentOnRootNode_ReturnsNull)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        EXPECT_EQ(nullptr, OCI_JsonNodeGetParent(obj));
    }

    TEST_F(TestJsonDomOps, SetFieldOnObject_AddsNewField)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        OCI_JsonNode* s = OCI_JsonNodeCreateString(json, OCI_TEXT("v"), 0);
        ASSERT_NE(nullptr, s);

        ASSERT_TRUE(OCI_JsonNodeSetField(obj, OCI_TEXT("s"), s));

        EXPECT_TRUE(OCI_JsonNodeHasField(obj, OCI_TEXT("s")));

        OCI_JsonNodeFree(s);
    }

    TEST_F(TestJsonDomOps, ClearOnArray_RemovesAllItems)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        OCI_JsonNode* arr = GetArr();
        ASSERT_NE(nullptr, arr);

        ASSERT_TRUE(OCI_JsonNodeClear(arr));

        EXPECT_EQ(0u, OCI_JsonNodeGetItemCount(arr));

        OCI_JsonNodeFree(arr);
    }

    TEST_F(TestJsonDomOps, ClearOnObject_RemovesAllFields)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        ASSERT_TRUE(OCI_JsonNodeClear(obj));

        EXPECT_EQ(0u, OCI_JsonNodeGetFieldCount(obj));
    }

    /* -------------------------------------------------------------------------
       Parameterized: every numeric setter/getter pair round-trips its value
       ------------------------------------------------------------------------- */

    struct JsonNumCase
    {
        const char* name;
        void (*run)(OCI_JsonNode*);
    };

    void PrintTo(const JsonNumCase& c, std::ostream* os) { *os << c.name; }

    static void NumInt(OCI_JsonNode* n)
    {
        OCI_Int32 v = 0;
        ASSERT_TRUE(OCI_JsonNodeSetInt32(n, 456));
        ASSERT_TRUE(OCI_JsonNodeGetInt32(n, &v));
        EXPECT_EQ(456, v);
    }
    static void NumShort(OCI_JsonNode* n)
    {
        OCI_Int16 v = 0;
        ASSERT_TRUE(OCI_JsonNodeSetInt16(n, (OCI_Int16)-11));
        ASSERT_TRUE(OCI_JsonNodeGetInt16(n, &v));
        EXPECT_EQ((OCI_Int16)-11, v);
    }
    static void NumUShort(OCI_JsonNode* n)
    {
        OCI_UInt16 v = 0;
        ASSERT_TRUE(OCI_JsonNodeSetUInt16(n, (OCI_UInt16)12));
        ASSERT_TRUE(OCI_JsonNodeGetUInt16(n, &v));
        EXPECT_EQ((OCI_UInt16)12, v);
    }
    static void NumUInt(OCI_JsonNode* n)
    {
        OCI_UInt32 v = 0;
        ASSERT_TRUE(OCI_JsonNodeSetUInt32(n, 5678u));
        ASSERT_TRUE(OCI_JsonNodeGetUInt32(n, &v));
        EXPECT_EQ(5678u, v);
    }
    static void NumBigInt(OCI_JsonNode* n)
    {
        OCI_Int64 v = 0;
        ASSERT_TRUE(OCI_JsonNodeSetInt64(n, -123456789012345LL));
        ASSERT_TRUE(OCI_JsonNodeGetInt64(n, &v));
        EXPECT_EQ(-123456789012345LL, v);
    }
    static void NumBigUInt(OCI_JsonNode* n)
    {
        OCI_UInt64 v = 0;
        ASSERT_TRUE(OCI_JsonNodeSetUInt64(n, 123456789012345ULL));
        ASSERT_TRUE(OCI_JsonNodeGetUInt64(n, &v));
        EXPECT_EQ(123456789012345ULL, v);
    }
    static void NumFloat(OCI_JsonNode* n)
    {
        OCI_Float v = 0.f;
        ASSERT_TRUE(OCI_JsonNodeSetFloat(n, 1.5f));
        ASSERT_TRUE(OCI_JsonNodeGetFloat(n, &v));
        EXPECT_NEAR(1.5f, v, 0.001f);
    }
    static void NumDouble(OCI_JsonNode* n)
    {
        OCI_Double v = 0;
        ASSERT_TRUE(OCI_JsonNodeSetDouble(n, 2.5));
        ASSERT_TRUE(OCI_JsonNodeGetDouble(n, &v));
        EXPECT_EQ(2.5, v);
    }

    class TestJsonNumScalar : public ::testing::TestWithParam<JsonNumCase>
    {
    protected:
        OCI_Environment* env = nullptr;
        OCI_Connection* conn = nullptr;
        OCI_Json* json = nullptr;
        OCI_JsonNode* node = nullptr;

        void SetUp() override
        {
        if (!FeatureAvailableCaps(OCI_FEATURE_JSON)) return;
            env = GetEnvironment(nullptr);
            ASSERT_NE(nullptr, env);
            conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
            ASSERT_NE(nullptr, conn);
            json = OCI_JsonCreate(conn);
            ASSERT_NE(nullptr, json);
            ASSERT_TRUE(OCI_JsonSetMutable(json, TRUE));
            ASSERT_TRUE(OCI_JsonLoadText(json, OCI_TEXT("{\"num\":123}"), 0, OCI_JTV_ALLOW_ALL, OCI_JTE_DETECT));
            OCI_JsonNode* root = OCI_JsonGetRoot(json);
            ASSERT_NE(nullptr, root);
            node = OCI_JsonNodeGetFieldByName(root, OCI_TEXT("num"));
            ASSERT_NE(nullptr, node);
            OCI_JsonNodeFree(root);
        }

        void TearDown() override
        {
            if (node) OCI_JsonNodeFree(node);
            if (json) OCI_JsonFree(json);
            if (conn) OCI_ConnectionFree(conn);
        }
    };

    TEST_P(TestJsonNumScalar, SetThenGet_RoundTripsValue)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        GetParam().run(node);
    }

    INSTANTIATE_TEST_CASE_P(NumType, TestJsonNumScalar,
        ::testing::Values(
            JsonNumCase{ "Int",     NumInt },
            JsonNumCase{ "Short",   NumShort },
            JsonNumCase{ "UShort",  NumUShort },
            JsonNumCase{ "UInt",    NumUInt },
            JsonNumCase{ "BigInt",  NumBigInt },
            JsonNumCase{ "BigUInt", NumBigUInt },
            JsonNumCase{ "Float",   NumFloat },
            JsonNumCase{ "Double",  NumDouble }));

    TEST(TestJsonDom, ValidateDocumentAgainstSchema_EnforcesSchema)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);

        /* OCIJsonSchemaValidate is gated at 23.4 in the library, above the
           21.1 JSON baseline — check caps before creating handles (an
           early return here would leak them) */
        SKIP_UNLESS(GetTestCaps().client_ver >= OCI_VER_MAKE(23, 4, 0) &&
                    GetTestCaps().server_ver >= OCI_VER_MAKE(23, 4, 0),
                    "OCIJsonSchemaValidate requires client+server >= 23.4");

        auto env = GetEnvironment(nullptr);
        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);

        auto schema = JsonFromText(conn, OCI_TEXT("{\"type\":\"object\",\"properties\":{\"a\":{\"type\":\"number\"}},\"required\":[\"a\"]}"));
        ASSERT_TRUE(NULL != schema);

        auto ok = JsonFromText(conn, OCI_TEXT("{\"a\":1}"));
        ASSERT_TRUE(NULL != ok);

        OCI_Json* errors = NULL;

        EXPECT_TRUE(OCI_JsonValidate(ok, schema, NULL));
        EXPECT_TRUE(OCI_JsonValidate(ok, schema, &errors));

        OCI_JsonFree(errors);
        errors = NULL;

        auto bad = JsonFromText(conn, OCI_TEXT("{\"a\":\"notanum\"}"));
        ASSERT_TRUE(NULL != bad);

        EXPECT_FALSE(OCI_JsonValidate(bad, schema, NULL));

        EXPECT_FALSE(OCI_JsonValidate(bad, schema, &errors));
        ASSERT_TRUE(NULL != errors);
        {
            /* error doc is populated — verify via the DOM (portable: the
               server-generated error text may not be serializable to the
               client charset — JZN-00010 on localized messages) */

            OCI_JsonNode* errroot = OCI_JsonGetRoot(errors);

            ASSERT_TRUE(NULL != errroot);
            EXPECT_TRUE(OCI_JsonNodeGetFieldCount(errroot) > 0);

            OCI_JsonNodeFree(errroot);
        }
        OCI_JsonFree(errors);
        errors = NULL;

        /* invalid schema — parses as JSON but isn't a valid JSON Schema */
        auto badschema = JsonFromText(conn, OCI_TEXT("{\"type\":\"bogus\"}"));
        ASSERT_TRUE(NULL != badschema);

        EXPECT_FALSE(OCI_JsonValidate(ok, badschema, &errors));

        if (NULL != errors) { OCI_JsonFree(errors); errors = NULL; }
        OCI_JsonFree(badschema);

        if (NULL != errors) { OCI_JsonFree(errors); }
        if (NULL != bad)    { OCI_JsonFree(bad); }
        if (NULL != ok)     { OCI_JsonFree(ok); }
        OCI_JsonFree(schema);
        ASSERT_TRUE(OCI_ConnectionFree(conn));
    }

    TEST(TestJsonDom, NodeGetSetOps_RoundTripValues)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        auto env = GetEnvironment(nullptr);
        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);

        auto json = JsonFromText(conn, OCI_TEXT("{\"a\":1,\"b\":2,\"arr\":[10,20,30,40]}"));
        ASSERT_TRUE(NULL != json);
        ASSERT_TRUE(OCI_JsonSetMutable(json, TRUE));

        OCI_JsonNode* root = OCI_JsonGetRoot(json);
        ASSERT_TRUE(NULL != root);
        ASSERT_EQ(OCI_JsonNodeGetJson(root), json);

        ASSERT_TRUE(OCI_JsonNodeRenameField(root, OCI_TEXT("a"), OCI_TEXT("c")));
        ASSERT_TRUE(OCI_JsonNodeHasField(root, OCI_TEXT("c")));
        ASSERT_FALSE(OCI_JsonNodeHasField(root, OCI_TEXT("a")));

        OCI_JsonNode* copy = OCI_JsonNodeCreate(json, OCI_JNT_OBJECT);
        ASSERT_TRUE(NULL != copy);
        ASSERT_TRUE(OCI_JsonNodeCopy(copy, root));
        ASSERT_TRUE(OCI_JsonNodeEquals(copy, root));

        OCI_JsonNode* arr = OCI_JsonNodeGetFieldByName(root, OCI_TEXT("arr"));
        ASSERT_TRUE(NULL != arr);
        ASSERT_EQ(4u, OCI_JsonNodeGetItemCount(arr));
        ASSERT_EQ(2u, OCI_JsonNodeRemoveItems(arr, 2, 2));
        ASSERT_EQ(2u, OCI_JsonNodeGetItemCount(arr));

        OCI_JsonNodeFree(arr);
        OCI_JsonNodeFree(copy);
        OCI_JsonNodeFree(root);
        OCI_JsonFree(json);
        ASSERT_TRUE(OCI_ConnectionFree(conn));
    }

    TEST(TestJsonDom, RemoveNodeItemsWithOutOfRangeRange_Fails)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        auto env = GetEnvironment(nullptr);
        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);

        auto json = JsonFromText(conn, OCI_TEXT("[10,20,30]"));
        ASSERT_TRUE(NULL != json);
        ASSERT_TRUE(OCI_JsonSetMutable(json, TRUE));

        OCI_JsonNode* root = OCI_JsonGetRoot(json);
        ASSERT_TRUE(NULL != root);
        ASSERT_EQ(3u, OCI_JsonNodeGetItemCount(root));

        /* start past the end */
        ASSERT_EQ(0u, OCI_JsonNodeRemoveItems(root, 3, 1));

        /* count overruns the end */
        ASSERT_EQ(0u, OCI_JsonNodeRemoveItems(root, 1, 3));

        /* zero count */
        ASSERT_EQ(0u, OCI_JsonNodeRemoveItems(root, 1, 0));

        /* the array is unchanged after the failures */
        ASSERT_EQ(3u, OCI_JsonNodeGetItemCount(root));

        OCI_JsonNodeFree(root);
        OCI_JsonFree(json);
        ASSERT_TRUE(OCI_ConnectionFree(conn));
    }

    TEST(TestJsonDom, Lifetime_NodeCycles_StatsBounded)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        /* C1-class guard: repeated Json/node create->use->destroy must not grow env stats */

        const auto env = GetEnvironment(nullptr);
        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, conn);

        auto cycle = [&]
        {
            const auto json = OCI_JsonCreate(conn);
            EXPECT_NE(nullptr, json);
            EXPECT_TRUE(OCI_JsonLoadText(json, OCI_TEXT("{\"a\":1}"), 7, OCI_JTV_ALLOW_NONE, OCI_JTE_DETECT));
            const auto root = OCI_JsonGetRoot(json);
            EXPECT_NE(nullptr, root);
            OCI_JsonNodeFree(root);
            EXPECT_TRUE(OCI_JsonFree(json));
        };

        for (int i = 0; i < 20; i++) cycle();

        const auto handles = OCI_EnvironmentGetStats(env, OCI_UST_HANDLES);
        const auto objs    = OCI_EnvironmentGetStats(env, OCI_UST_OBJECTS);
        const auto bytes   = OCI_EnvironmentGetStats(env, OCI_UST_BYTES);

        for (int i = 0; i < 50; i++) cycle();

        ASSERT_EQ(handles, OCI_EnvironmentGetStats(env, OCI_UST_HANDLES));
        ASSERT_EQ(objs,    OCI_EnvironmentGetStats(env, OCI_UST_OBJECTS));
        ASSERT_LE(OCI_EnvironmentGetStats(env, OCI_UST_BYTES), bytes + 64 * 1024);

        ASSERT_TRUE(OCI_ConnectionFree(conn));
    }


    TEST(TestJsonDom, GetRoot_OnEmptyJson_ReturnsNullAndRaisesError)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        /* CHECK_JSON arm: DOM has no root -> OcilibExceptionJson */

        const auto env = GetEnvironment(nullptr);
        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, conn);
        const auto json = OCI_JsonCreate(conn);
        ASSERT_NE(nullptr, json);

        ASSERT_EQ(nullptr, OCI_JsonGetRoot(json));
        ASSERT_NE(nullptr, OCI_GetLastError());

        ASSERT_TRUE(OCI_JsonFree(json));
        ASSERT_TRUE(OCI_ConnectionFree(conn));
    }

    TEST(TestJsonDom, NodeGetFieldByName_MissingField_RaisesJznError)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        /* JsonDomGetFieldByName returns NULL for a missing field ->
           CHECK_JSON -> OcilibExceptionJson (OCI_ERR_CAT_JZN) */

        const auto env = GetEnvironment(nullptr);
        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, conn);
        const auto json = OCI_JsonCreate(conn);
        ASSERT_NE(nullptr, json);

        ASSERT_TRUE(OCI_JsonLoadText(json, OCI_TEXT("{\"a\":1}"), 0, OCI_JTV_ALLOW_ALL, OCI_JTE_DETECT));
        const auto root = OCI_JsonGetRoot(json);
        ASSERT_NE(nullptr, root);
        ASSERT_EQ(OCI_JNT_OBJECT, OCI_JsonNodeGetType(root));

        /* legit miss: NULL, no error, and the doc's stale JZN error is drained
           so the next mutating call is not poisoned */
        ASSERT_EQ(nullptr, OCI_JsonNodeGetFieldByName(root, OCI_TEXT("no_such_field_xyz")));
        ASSERT_EQ(nullptr, OCI_GetLastError());

        /* mutating the loaded (immutable) DOM fails at JZN level ->
           CHECK_JSON -> OcilibExceptionJson -> real JZN error */
        const auto val = OCI_JsonNodeCreateNull(json);
        ASSERT_NE(nullptr, val);
        ASSERT_FALSE(OCI_JsonNodeSetField(root, OCI_TEXT("b"), val));
        const auto err = OCI_GetLastError();
        ASSERT_NE(nullptr, err);
        ASSERT_EQ(OCI_ERR_CAT_JZN, OCI_ErrorGetCategory(err));

        ASSERT_TRUE(OCI_JsonNodeFree(val));
        ASSERT_TRUE(OCI_JsonNodeFree(root));
        ASSERT_TRUE(OCI_JsonFree(json));
        ASSERT_TRUE(OCI_ConnectionFree(conn));
    }


    TEST(TestJsonDom, CloneJson_DuplicatesContent)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        auto env = GetEnvironment(nullptr);
        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);

        auto json = JsonFromText(conn, OCI_TEXT("{\"a\":1,\"arr\":[10,20]}"));
        ASSERT_TRUE(NULL != json);

        const auto clone = OCI_JsonClone(json);
        ASSERT_NE(nullptr, clone);

        OCI_Size len = 0;
        ASSERT_TRUE(OCI_JsonToText(clone, 0, nullptr, &len));
        std::vector<OCI_Char> buffer(len + 1);
        OCI_Size len2 = len + 1;
        ASSERT_TRUE(OCI_JsonToText(clone, 0, buffer.data(), &len2));
        ASSERT_EQ(String(OCI_TEXT("{\"a\":1,\"arr\":[10,20]}")), String(buffer.data()));

        ASSERT_TRUE(OCI_JsonFree(clone));
        ASSERT_TRUE(OCI_JsonFree(json));
        ASSERT_TRUE(OCI_ConnectionFree(conn));
    }

    TEST(TestJsonDom, CloneJsonThenModifyOriginal_CloneKeepsContent)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        auto env = GetEnvironment(nullptr);
        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);

        auto json = JsonFromText(conn, OCI_TEXT("{\"a\":1}"));
        ASSERT_TRUE(NULL != json);
        ASSERT_TRUE(OCI_JsonSetMutable(json, TRUE));

        const auto clone = OCI_JsonClone(json);
        ASSERT_NE(nullptr, clone);

        OCI_JsonNode* root = OCI_JsonGetRoot(json);
        ASSERT_TRUE(NULL != root);
        ASSERT_TRUE(OCI_JsonNodeRemoveField(root, OCI_TEXT("a")));

        OCI_JsonNode* cloneRoot = OCI_JsonGetRoot(clone);
        ASSERT_TRUE(NULL != cloneRoot);
        EXPECT_TRUE(OCI_JsonNodeHasField(cloneRoot, OCI_TEXT("a")));

        ASSERT_TRUE(OCI_JsonNodeFree(cloneRoot));
        ASSERT_TRUE(OCI_JsonNodeFree(root));
        ASSERT_TRUE(OCI_JsonFree(clone));
        ASSERT_TRUE(OCI_JsonFree(json));
        ASSERT_TRUE(OCI_ConnectionFree(conn));
    }



    TEST(TestJsonDom, StaleAliasDestructionAfterMutation_IsSafe)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        /* destroying a stale alias must be safe: the free path never queries the DOM */

        const auto env = GetEnvironment(nullptr);
        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, conn);
        const auto json = JsonFromText(conn, OCI_TEXT("{\"a\":1,\"b\":2}"));
        ASSERT_NE(nullptr, json);
        ASSERT_TRUE(OCI_JsonSetMutable(json, TRUE));

        const auto root = OCI_JsonGetRoot(json);
        ASSERT_NE(nullptr, root);

        const auto alias = OCI_JsonNodeGetFieldByName(root, OCI_TEXT("a"));
        ASSERT_NE(nullptr, alias);

        /* replacing through the parent destroys the aliased DOM subtree */

        const auto repl = OCI_JsonNodeCreateString(json, OCI_TEXT("new"), 0);
        ASSERT_NE(nullptr, repl);
        ASSERT_TRUE(OCI_JsonNodeSetField(root, OCI_TEXT("a"), repl));
        ASSERT_TRUE(OCI_JsonNodeFree(repl));

        /* a crash here is the old query-based free path reading dead memory */

        ASSERT_TRUE(OCI_JsonNodeFree(alias));

        ASSERT_TRUE(OCI_JsonNodeFree(root));
        ASSERT_TRUE(OCI_JsonFree(json));
        ASSERT_TRUE(OCI_ConnectionFree(conn));
    }

    TEST(TestJsonDom, AttachNavigationAlias_RejectedNotOwned)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        /* only owned nodes can be attached */

        const auto env = GetEnvironment(nullptr);
        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, conn);
        const auto json = JsonFromText(conn, OCI_TEXT("{\"a\":{\"x\":1}}"));
        ASSERT_NE(nullptr, json);
        ASSERT_TRUE(OCI_JsonSetMutable(json, TRUE));

        const auto root = OCI_JsonGetRoot(json);
        ASSERT_NE(nullptr, root);
        const auto aObj = OCI_JsonNodeGetFieldByName(root, OCI_TEXT("a"));
        ASSERT_NE(nullptr, aObj);
        const auto x = OCI_JsonNodeGetFieldByName(aObj, OCI_TEXT("x"));
        ASSERT_NE(nullptr, x);

        const auto parent = OCI_JsonNodeGetParent(x);
        ASSERT_NE(nullptr, parent);

        const auto dest = OCI_JsonNodeCreateObject(json);
        ASSERT_NE(nullptr, dest);

        ASSERT_FALSE(OCI_JsonNodeSetField(dest, OCI_TEXT("k"), parent));
        const auto err = OCI_GetLastError();
        ASSERT_NE(nullptr, err);
        EXPECT_EQ(OCI_ERR_JSON_NODE_NOT_OWNED, OCI_ErrorGetCode(err));

        /* the root itself is a navigation alias: re-setting it is rejected */

        ASSERT_FALSE(OCI_JsonSetRoot(json, root));
        EXPECT_EQ(OCI_ERR_JSON_NODE_NOT_OWNED, OCI_ErrorGetCode(OCI_GetLastError()));

        /* a created node still attaches: ownership is what matters */

        ASSERT_TRUE(OCI_JsonNodeSetField(root, OCI_TEXT("copy"), dest));

        ASSERT_TRUE(OCI_JsonNodeFree(dest));
        ASSERT_TRUE(OCI_JsonNodeFree(parent));
        ASSERT_TRUE(OCI_JsonNodeFree(x));
        ASSERT_TRUE(OCI_JsonNodeFree(aObj));
        ASSERT_TRUE(OCI_JsonNodeFree(root));
        ASSERT_TRUE(OCI_JsonFree(json));
        ASSERT_TRUE(OCI_ConnectionFree(conn));
    }

    TEST(TestJsonDom, FailedAttachLeavesValueOwned)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        /* ownership transfers only after the mutation succeeds */

        const auto env = GetEnvironment(nullptr);
        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, conn);
        const auto json = JsonFromText(conn, OCI_TEXT("{\"a\":1}"));
        ASSERT_NE(nullptr, json);

        const auto root = OCI_JsonGetRoot(json);
        ASSERT_NE(nullptr, root);

        const auto val = OCI_JsonNodeCreateNull(json);
        ASSERT_NE(nullptr, val);

        /* immutable document: the mutation fails, ownership must not transfer */

        ASSERT_FALSE(OCI_JsonNodeSetField(root, OCI_TEXT("b"), val));
        ASSERT_EQ(OCI_ERR_CAT_JZN, OCI_ErrorGetCategory(OCI_GetLastError()));

        /* still owned: the retry must fail the same way - a transferred value
           would be rejected with NOT_OWNED before reaching the DOM */

        ASSERT_FALSE(OCI_JsonNodeSetField(root, OCI_TEXT("b"), val));
        ASSERT_EQ(OCI_ERR_CAT_JZN, OCI_ErrorGetCategory(OCI_GetLastError()));

        ASSERT_TRUE(OCI_JsonNodeFree(val));
        ASSERT_TRUE(OCI_JsonNodeFree(root));
        ASSERT_TRUE(OCI_JsonFree(json));
        ASSERT_TRUE(OCI_ConnectionFree(conn));
    }

    TEST(TestJsonDom, ScalarReplacementOnOwnedDetachedNode_ReclaimsCleanly)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        /* replacement rebinds the same wrapper: ownership must survive the swap
           so the final free reclaims exactly one node - validated under ASan */

        const auto env = GetEnvironment(nullptr);
        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, conn);
        const auto json = OCI_JsonCreate(conn);
        ASSERT_NE(nullptr, json);
        ASSERT_TRUE(OCI_JsonSetMutable(json, TRUE));
        ASSERT_TRUE(OCI_JsonLoadText(json, OCI_TEXT("null"), 0, OCI_JTV_ALLOW_ALL, OCI_JTE_DETECT));

        const auto val = OCI_JsonNodeCreateString(json, OCI_TEXT("one"), 0);
        ASSERT_NE(nullptr, val);
        ASSERT_TRUE(OCI_JsonNodeSetString(val, OCI_TEXT("two"), 0));
        ASSERT_TRUE(OCI_JsonNodeSetString(val, OCI_TEXT("three"), 0));
        ASSERT_TRUE(OCI_JsonNodeSetNull(val));
        ASSERT_TRUE(OCI_JsonNodeIsNull(val));

        ASSERT_TRUE(OCI_JsonNodeFree(val));
        ASSERT_TRUE(OCI_JsonFree(json));
        ASSERT_TRUE(OCI_ConnectionFree(conn));
    }

    TEST(TestJsonDom, ScalarMutationThroughDetachedSelfAlias_RejectedNotOwned)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        /* replacing a detached node destroys and rebinds it: through a non-owned
           alias the owner would be left pointing at freed memory */

        const auto env = GetEnvironment(nullptr);
        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, conn);
        const auto json = OCI_JsonCreate(conn);
        ASSERT_NE(nullptr, json);
        ASSERT_TRUE(OCI_JsonSetMutable(json, TRUE));
        ASSERT_TRUE(OCI_JsonLoadText(json, OCI_TEXT("null"), 0, OCI_JTV_ALLOW_ALL, OCI_JTE_DETECT));

        const auto val = OCI_JsonNodeCreateString(json, OCI_TEXT("one"), 0);
        ASSERT_NE(nullptr, val);

        /* "$" resolves to the node itself: a non-owned alias sharing the handle */

        const auto alias = OCI_JsonNodeGetByPath(val, OCI_TEXT("$"));
        ASSERT_NE(nullptr, alias);

        ASSERT_FALSE(OCI_JsonNodeSetString(alias, OCI_TEXT("two"), 0));
        const auto err = OCI_GetLastError();
        ASSERT_NE(nullptr, err);
        EXPECT_EQ(OCI_ERR_JSON_NODE_NOT_OWNED, OCI_ErrorGetCode(err));

        /* the owner still holds a valid node: mutation through it keeps working */

        ASSERT_TRUE(OCI_JsonNodeSetString(val, OCI_TEXT("two"), 0));

        ASSERT_TRUE(OCI_JsonNodeFree(alias));
        ASSERT_TRUE(OCI_JsonNodeFree(val));
        ASSERT_TRUE(OCI_JsonFree(json));
        ASSERT_TRUE(OCI_ConnectionFree(conn));
    }

    TEST(TestJsonDom, CopyThroughDetachedParentAlias_RejectedNotOwned)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        /* same defect through GetParent: the alias of a detached tree root must
           not be able to replace it */

        const auto env = GetEnvironment(nullptr);
        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, conn);
        const auto json = OCI_JsonCreate(conn);
        ASSERT_NE(nullptr, json);
        ASSERT_TRUE(OCI_JsonSetMutable(json, TRUE));
        ASSERT_TRUE(OCI_JsonLoadText(json, OCI_TEXT("null"), 0, OCI_JTV_ALLOW_ALL, OCI_JTE_DETECT));

        const auto obj = OCI_JsonNodeCreateObject(json);
        ASSERT_NE(nullptr, obj);
        const auto child = OCI_JsonNodeCreateString(json, OCI_TEXT("c"), 0);
        ASSERT_NE(nullptr, child);
        ASSERT_TRUE(OCI_JsonNodeSetField(obj, OCI_TEXT("a"), child));

        const auto child_alias = OCI_JsonNodeGetFieldByName(obj, OCI_TEXT("a"));
        ASSERT_NE(nullptr, child_alias);
        const auto parent_alias = OCI_JsonNodeGetParent(child_alias);
        ASSERT_NE(nullptr, parent_alias);

        const auto src = OCI_JsonNodeCreateString(json, OCI_TEXT("x"), 0);
        ASSERT_NE(nullptr, src);

        ASSERT_FALSE(OCI_JsonNodeCopy(parent_alias, src));
        const auto err = OCI_GetLastError();
        ASSERT_NE(nullptr, err);
        EXPECT_EQ(OCI_ERR_JSON_NODE_NOT_OWNED, OCI_ErrorGetCode(err));

        /* the tree is intact and the owner can still copy into it */

        ASSERT_TRUE(OCI_JsonNodeHasField(obj, OCI_TEXT("a")));

        ASSERT_TRUE(OCI_JsonNodeFree(child));
        ASSERT_TRUE(OCI_JsonNodeFree(src));
        ASSERT_TRUE(OCI_JsonNodeFree(parent_alias));
        ASSERT_TRUE(OCI_JsonNodeFree(child_alias));
        ASSERT_TRUE(OCI_JsonNodeFree(obj));
        ASSERT_TRUE(OCI_JsonFree(json));
        ASSERT_TRUE(OCI_ConnectionFree(conn));
    }

    TEST(TestJsonDom, ScalarMutationThroughAttachedAlias_StillAllowed)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        /* positive control: attached nodes mutate in place through aliases -
           only detached replacement requires ownership */

        const auto env = GetEnvironment(nullptr);
        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, conn);
        const auto json = OCI_JsonCreate(conn);
        ASSERT_NE(nullptr, json);
        ASSERT_TRUE(OCI_JsonSetMutable(json, TRUE));
        ASSERT_TRUE(OCI_JsonLoadText(json, OCI_TEXT("{ \"a\": \"one\" }"), 0, OCI_JTV_ALLOW_ALL, OCI_JTE_DETECT));

        const auto root = OCI_JsonGetRoot(json);
        ASSERT_NE(nullptr, root);
        const auto alias = OCI_JsonNodeGetFieldByName(root, OCI_TEXT("a"));
        ASSERT_NE(nullptr, alias);

        ASSERT_TRUE(OCI_JsonNodeSetString(alias, OCI_TEXT("two"), 0));

        ASSERT_TRUE(OCI_JsonNodeFree(alias));
        ASSERT_TRUE(OCI_JsonNodeFree(root));
        ASSERT_TRUE(OCI_JsonFree(json));
        ASSERT_TRUE(OCI_ConnectionFree(conn));
    }

    TEST(TestJsonDom, AttachIntoOwnSubtree_RejectedCycle)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        /* the owned root of a detached tree passes the ownership check:
           only the walk rejects the cycle */

        const auto env = GetEnvironment(nullptr);
        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, conn);
        const auto json = OCI_JsonCreate(conn);
        ASSERT_NE(nullptr, json);
        ASSERT_TRUE(OCI_JsonSetMutable(json, TRUE));
        ASSERT_TRUE(OCI_JsonLoadText(json, OCI_TEXT("null"), 0, OCI_JTV_ALLOW_ALL, OCI_JTE_DETECT));

        const auto obj = OCI_JsonNodeCreateObject(json);
        ASSERT_NE(nullptr, obj);
        const auto inner = OCI_JsonNodeCreateObject(json);
        ASSERT_NE(nullptr, inner);
        ASSERT_TRUE(OCI_JsonNodeSetField(obj, OCI_TEXT("a"), inner));

        /* obj is owned, yet inner sits inside its own subtree */

        ASSERT_FALSE(OCI_JsonNodeSetField(inner, OCI_TEXT("x"), obj));
        const auto err = OCI_GetLastError();
        ASSERT_NE(nullptr, err);
        EXPECT_EQ(OCI_ERR_JSON_NODE_CYCLE, OCI_ErrorGetCode(err));

        /* degenerate case: attaching a node into itself */

        ASSERT_FALSE(OCI_JsonNodeSetField(obj, OCI_TEXT("x"), obj));
        EXPECT_EQ(OCI_ERR_JSON_NODE_CYCLE, OCI_ErrorGetCode(OCI_GetLastError()));

        /* tree intact, obj still owned after the rejected attaches */

        ASSERT_TRUE(OCI_JsonNodeHasField(obj, OCI_TEXT("a")));
        ASSERT_TRUE(OCI_JsonNodeFree(inner));
        ASSERT_TRUE(OCI_JsonNodeFree(obj));
        ASSERT_TRUE(OCI_JsonFree(json));
        ASSERT_TRUE(OCI_ConnectionFree(conn));
    }

    TEST(TestJsonDom, CloneAliasCrossDocument_CopyAttachesAndIsIndependent)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        /* deep copy of any source wrapper into a new owned detached node */

        const auto env = GetEnvironment(nullptr);
        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, conn);

        const auto jsonA = JsonFromText(conn, OCI_TEXT("{\"x\":{\"n\":42}}"));
        ASSERT_NE(nullptr, jsonA);
        ASSERT_TRUE(OCI_JsonSetMutable(jsonA, TRUE));

        const auto jsonB = OCI_JsonCreate(conn);
        ASSERT_NE(nullptr, jsonB);
        ASSERT_TRUE(OCI_JsonSetMutable(jsonB, TRUE));
        ASSERT_TRUE(OCI_JsonLoadText(jsonB, OCI_TEXT("null"), 0, OCI_JTV_ALLOW_ALL, OCI_JTE_DETECT));

        const auto rootA = OCI_JsonGetRoot(jsonA);
        ASSERT_NE(nullptr, rootA);
        const auto xA = OCI_JsonNodeGetFieldByName(rootA, OCI_TEXT("x"));
        ASSERT_NE(nullptr, xA);

        /* source is an alias in another document: read-only, qualifies */

        const auto clone = OCI_JsonNodeClone(jsonB, xA);
        ASSERT_NE(nullptr, clone);

        /* owned: the attach succeeds */

        ASSERT_TRUE(OCI_JsonSetRoot(jsonB, clone));

        const auto rootB = OCI_JsonGetRoot(jsonB);
        ASSERT_NE(nullptr, rootB);
        EXPECT_TRUE(OCI_JsonNodeEquals(rootB, xA));

        /* independence: mutating the original leaves the clone unchanged */

        const auto added = OCI_JsonNodeCreateNull(jsonA);
        ASSERT_NE(nullptr, added);
        ASSERT_TRUE(OCI_JsonNodeSetField(xA, OCI_TEXT("added"), added));
        ASSERT_TRUE(OCI_JsonNodeFree(added));

        EXPECT_FALSE(OCI_JsonNodeHasField(rootB, OCI_TEXT("added")));
        EXPECT_TRUE(OCI_JsonNodeHasField(xA, OCI_TEXT("added")));

        ASSERT_TRUE(OCI_JsonNodeFree(clone));
        ASSERT_TRUE(OCI_JsonNodeFree(rootB));
        ASSERT_TRUE(OCI_JsonNodeFree(xA));
        ASSERT_TRUE(OCI_JsonNodeFree(rootA));
        ASSERT_TRUE(OCI_JsonFree(jsonB));
        ASSERT_TRUE(OCI_JsonFree(jsonA));
        ASSERT_TRUE(OCI_ConnectionFree(conn));
    }

    class TestJsonDomNullArgs : public ::testing::TestWithParam<NullArgCase> {};

    TEST_P(TestJsonDomNullArgs, CalledWithNullHandle_ReturnsFailure)
    {
        RunNullArgCase(GetParam());
    }

    INSTANTIATE_TEST_CASE_P(NullArgs, TestJsonDomNullArgs,
        ::testing::ValuesIn(NullArgCases
        {
            { "JsonNodeClear", [] { return !OCI_JsonNodeClear(nullptr); } },
            { "JsonNodeClone", [] { return nullptr == OCI_JsonNodeClone(nullptr, nullptr); } },
            { "JsonNodeFree", [] { return !OCI_JsonNodeFree(nullptr); } },
            { "JsonNodeGetByPath", [] { return nullptr == OCI_JsonNodeGetByPath(nullptr, OCI_TEXT("x")); } },
            { "JsonNodeGetParent", [] { return nullptr == OCI_JsonNodeGetParent(nullptr); } },
            { "JsonNodeGetType", [] { return OCI_JNT_NULL == OCI_JsonNodeGetType(nullptr); } },
            { "JsonNodeIsNull", [] { return !OCI_JsonNodeIsNull(nullptr); } },
        }));

}