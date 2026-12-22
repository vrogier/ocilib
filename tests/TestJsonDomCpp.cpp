#include "ocilib_tests.h"
#include "TestFeatures.h"

#include <cstring>

using namespace ocilib;

namespace TestCppApi
{

    static Json MakeJson(const Connection& con, const String& text)
    {
        auto json = Json(con);
        json.FromString(text);
        return json;
    }

    TEST(TestJsonDomCpp, MutableFlagAndRootNode_ReflectState)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        SKIP_IF_FEATURE_UNAVAILABLE(env, &con, OCI_FEATURE_JSON);

        auto json = Json(con);
        json.SetMutable(true);
        ASSERT_TRUE(json.IsMutable());

        json.FromString(OCI_TEXT("null"));
        auto oldRoot = json.GetRoot();
        ASSERT_EQ(Json::NodeNull, oldRoot.GetType());
        ASSERT_TRUE(oldRoot.IsNullValue());

        auto root = json.CreateObject();
        auto name = json.CreateString(OCI_TEXT("test"));
        root.SetField(OCI_TEXT("name"), name);
        json.SetRoot(root);

        auto verify = json.GetRoot();
        ASSERT_EQ(Json::NodeObject, verify.GetType());
        ASSERT_EQ(1u, verify.GetFieldCount());
        ASSERT_EQ(String(OCI_TEXT("name")), verify.GetFieldName(0));

        auto nameField = verify.GetFieldByName(OCI_TEXT("name"));
        ASSERT_EQ(Json::NodeString, nameField.GetType());
        ASSERT_EQ(String(OCI_TEXT("test")), nameField.GetString());

        auto nameField2 = verify.GetField(OCI_TEXT("name"));
        ASSERT_EQ(String(OCI_TEXT("test")), nameField2.GetString());
    }
    TEST(TestJsonDomCpp, NavigateDomNodes_ReachesExpectedNodes)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        SKIP_IF_FEATURE_UNAVAILABLE(env, &con, OCI_FEATURE_JSON);

        auto json = MakeJson(con, OCI_TEXT("{\"name\":\"test\",\"items\":[1,2,3]}"));
        json.SetMutable(true);

        auto root = json.GetRoot();
        ASSERT_EQ(Json::NodeObject, root.GetType());
        ASSERT_EQ(2u, root.GetFieldCount());

        auto fieldName = root.GetFieldName(0);
        ASSERT_FALSE(fieldName.empty());

        auto name = root.GetFieldByName(OCI_TEXT("name"));
        ASSERT_EQ(Json::NodeString, name.GetType());
        ASSERT_EQ(String(OCI_TEXT("test")), name.GetString());

        auto name2 = root.GetField(OCI_TEXT("name"));
        ASSERT_EQ(String(OCI_TEXT("test")), name2.GetString());

        auto name3 = root[OCI_TEXT("name")];
        ASSERT_EQ(String(OCI_TEXT("test")), name3.GetString());

        auto items = root.GetFieldByIndex(1);
        ASSERT_EQ(Json::NodeArray, items.GetType());
        ASSERT_EQ(3u, items.GetItemCount());

        auto item2 = items.GetItem(1);
        ASSERT_EQ(Json::NodeNumber, item2.GetType());
        ASSERT_DOUBLE_EQ(2.0, static_cast<OCI_Double>(item2.GetNumeric<Number>()));

        auto item3 = items[2];
        ASSERT_EQ(Json::NodeNumber, item3.GetType());
    }
    TEST(TestJsonDomCpp, IterateJsonNodes_VisitsAllNodes)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        SKIP_IF_FEATURE_UNAVAILABLE(env, &con, OCI_FEATURE_JSON);

        auto json = MakeJson(con, OCI_TEXT("{\"name\":\"test\",\"items\":[1,2,3]}"));
        json.SetMutable(true);

        auto root = json.GetRoot();

        /* iterating an object node yields its fields in order */

        std::vector<String> fieldNames;
        OCI_UInt32 index = 0;
        for (const JsonNode& field : root)
        {
            fieldNames.push_back(root.GetFieldName(index++));
        }
        ASSERT_EQ(2u, fieldNames.size());
        ASSERT_EQ(String(OCI_TEXT("name")), fieldNames[0]);
        ASSERT_EQ(String(OCI_TEXT("items")), fieldNames[1]);

        /* iterating an array node yields its items in order */

        auto items = root.GetFieldByName(OCI_TEXT("items"));
        std::vector<Json::JsonType> itemTypes;
        for (const JsonNode& item : items)
        {
            itemTypes.push_back(item.GetType());
        }
        ASSERT_EQ(3u, itemTypes.size());
        ASSERT_TRUE(std::all_of(itemTypes.begin(), itemTypes.end(),
                                [](Json::JsonType t) { return t == Json::NodeNumber; }));

        /* scalar and null nodes produce an empty range */

        ASSERT_EQ(0u, std::distance(root.GetFieldByName(OCI_TEXT("name")).begin(),
                                    root.GetFieldByName(OCI_TEXT("name")).end()));
    }
    /* -------------------------------------------------------------------------
       Parameterized: typed node create + set/get round-trip per node type
       ------------------------------------------------------------------------- */

    struct JsonCppTypeCase
    {
        const char* name;
        void (*run)(Environment&, Json&, JsonNode&);
    };

    void PrintTo(const JsonCppTypeCase& c, std::ostream* os) { *os << c.name; }

    static void CppNodeString(Environment&, Json& json, JsonNode& root)
    {
        auto n = json.CreateString(OCI_TEXT("old"));
        n.SetString(OCI_TEXT("new"));
        EXPECT_EQ(String(OCI_TEXT("new")), n.GetString());
        root.SetField(OCI_TEXT("str"), n);
    }
    static void CppNodeNumber(Environment& env, Json& json, JsonNode& root)
    {
        auto num = Number(env, 3.14);
        auto n = json.CreateNumber(num);
        EXPECT_EQ(Json::NodeNumber, n.GetType());
        EXPECT_DOUBLE_EQ(3.14, static_cast<OCI_Double>(n.GetNumeric<Number>()));
        num = 2.718;
        n.SetNumeric(num);
        EXPECT_DOUBLE_EQ(2.718, static_cast<OCI_Double>(n.GetNumeric<Number>()));
        root.SetField(OCI_TEXT("num"), n);
    }
    static void CppNodeBoolean(Environment&, Json& json, JsonNode& root)
    {
        auto n = json.CreateBoolean(true);
        ASSERT_TRUE(n.GetBoolean());
        n.SetBoolean(false);
        EXPECT_FALSE(n.GetBoolean());
        root.SetField(OCI_TEXT("bool"), n);
    }
    static void CppNodeNull(Environment&, Json& json, JsonNode& root)
    {
        auto n = json.CreateNull();
        ASSERT_TRUE(n.IsNullValue());
        n.SetNull();
        EXPECT_TRUE(n.IsNullValue());
        root.SetField(OCI_TEXT("nil"), n);
    }
    static void CppNodeBinary(Environment&, Json& json, JsonNode& root)
    {
        Raw binData = { 0xAB, 0xCD, 0xEF };
        auto n = json.CreateBinary(binData);
        Raw binVal = n.GetBinary();
        ASSERT_EQ(binData.size(), binVal.size());
        for (OCI_Size i = 0; i < binData.size(); ++i) { EXPECT_EQ(binData[i], binVal[i]); }
        Raw binData2 = { 0x12, 0x34 };
        n.SetBinary(binData2);
        binVal = n.GetBinary();
        ASSERT_EQ(binData2.size(), binVal.size());
        for (OCI_Size i = 0; i < binData2.size(); ++i) { EXPECT_EQ(binData2[i], binVal[i]); }
        root.SetField(OCI_TEXT("bin"), n);
    }
    static void CppNodeDate(Environment& env, Json& json, JsonNode& root)
    {
        auto date = Date(env, true);
        date.SetDate(2024, 5, 15);
        auto n = json.CreateDate(date);
        EXPECT_EQ(Json::NodeDate, n.GetType());
        auto d2 = n.GetDate();
        OCI_Int32 y = 0, m = 0, d = 0;
        d2.GetDate(y, m, d);
        EXPECT_EQ(2024, y); EXPECT_EQ(5, m); EXPECT_EQ(15, d);
        auto date3 = Date(env, true);
        date3.SetDate(2025, 6, 20);
        n.SetDate(date3);
        d2 = n.GetDate();
        d2.GetDate(y, m, d);
        EXPECT_EQ(2025, y); EXPECT_EQ(6, m); EXPECT_EQ(20, d);
        root.SetField(OCI_TEXT("date"), n);
    }
    static void CppNodeTimestamp(Environment& env, Json& json, JsonNode& root)
    {
        auto ts = Timestamp(env, Timestamp::NoTimeZone);
        ts.SetDateTime(2024, 5, 15, 10, 30, 0, 0);
        auto n = json.CreateTimestamp(ts);
        EXPECT_EQ(Json::NodeTimestamp, n.GetType());
        auto ts2 = n.GetTimestamp();
        OCI_Int32 y = 0, m = 0, d = 0, h = 0, mn = 0, s = 0, f = 0;
        ts2.GetDateTime(y, m, d, h, mn, s, f);
        EXPECT_EQ(2024, y); EXPECT_EQ(5, m); EXPECT_EQ(15, d); EXPECT_EQ(10, h); EXPECT_EQ(30, mn);
        auto ts3 = Timestamp(env, Timestamp::NoTimeZone);
        ts3.SetDateTime(2025, 6, 20, 14, 45, 0, 0);
        n.SetTimestamp(ts3);
        ts2 = n.GetTimestamp();
        ts2.GetDateTime(y, m, d, h, mn, s, f);
        EXPECT_EQ(2025, y); EXPECT_EQ(6, m); EXPECT_EQ(20, d); EXPECT_EQ(14, h); EXPECT_EQ(45, mn);
        root.SetField(OCI_TEXT("ts"), n);
    }
    static void CppNodeInterval(Environment& env, Json& json, JsonNode& root)
    {
        auto iv = Interval(env, Interval::YearMonth);
        iv.SetYearMonth(1, 6);
        auto n = json.CreateInterval(iv);
        EXPECT_EQ(Json::NodeInterval, n.GetType());
        auto iv2 = n.GetInterval();
        OCI_Int32 y = 0, m = 0;
        iv2.GetYearMonth(y, m);
        EXPECT_EQ(1, y); EXPECT_EQ(6, m);
        auto iv3 = Interval(env, Interval::YearMonth);
        iv3.SetYearMonth(2, 3);
        n.SetInterval(iv3);
        iv2 = n.GetInterval();
        iv2.GetYearMonth(y, m);
        EXPECT_EQ(2, y); EXPECT_EQ(3, m);
        root.SetField(OCI_TEXT("iv"), n);
    }

    class TestJsonDomCppCreate : public ::testing::TestWithParam<JsonCppTypeCase>
    {
    protected:
        Connection con;
        Json json;
        JsonNode root;

        void SetUp() override
        {
        if (!FeatureAvailableCaps(OCI_FEATURE_JSON)) return;
            con = Connection(AuthInfo(GetEnvironmentCpp(), USR, PWD), DBS);
            json = Json(con);
            json.SetMutable(true);
            json.FromString(OCI_TEXT("null"));
            root = json.CreateObject();
        }
    };

    TEST_P(TestJsonDomCppCreate, CreateSetGetAndAttach_RoundTripsValue)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        GetParam().run(GetEnvironmentCpp(), json, root);

        EXPECT_EQ(1u, root.GetFieldCount());
    }

    INSTANTIATE_TEST_CASE_P(NodeKind, TestJsonDomCppCreate,
        ::testing::Values(
            JsonCppTypeCase{ "String",    CppNodeString },
            JsonCppTypeCase{ "Number",    CppNodeNumber },
            JsonCppTypeCase{ "Boolean",   CppNodeBoolean },
            JsonCppTypeCase{ "Null",      CppNodeNull },
            JsonCppTypeCase{ "Binary",    CppNodeBinary },
            JsonCppTypeCase{ "Date",      CppNodeDate },
            JsonCppTypeCase{ "Timestamp", CppNodeTimestamp },
            JsonCppTypeCase{ "Interval",  CppNodeInterval }));

    TEST_F(TestJsonDomCppCreate, CreateGenericNodeWithStringType_ReturnsStringNode)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        auto generic = json.CreateNode(Json::NodeString);

        EXPECT_EQ(Json::NodeString, generic.GetType());
        generic.SetString(OCI_TEXT("generic"));
        EXPECT_EQ(String(OCI_TEXT("generic")), generic.GetString());

        root.SetField(OCI_TEXT("generic"), generic);
    }

    TEST_F(TestJsonDomCppCreate, ArrayOpsOnCreatedArray_ManageItems)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        auto arr = json.CreateArray();
        EXPECT_EQ(Json::NodeArray, arr.GetType());
        auto n1 = Number(GetEnvironmentCpp(), 1.0);
        auto n2 = Number(GetEnvironmentCpp(), 2.0);
        auto item1 = json.CreateNumber(n1);
        auto item2 = json.CreateNumber(n2);
        auto item3 = json.CreateString(OCI_TEXT("three"));

        arr.AppendItem(item1);
        arr.AppendItem(item2);
        arr.SetItem(1, item3);

        EXPECT_EQ(2u, arr.GetItemCount());
        auto chk = arr.GetItem(1);
        EXPECT_EQ(Json::NodeString, chk.GetType());
        EXPECT_EQ(String(OCI_TEXT("three")), chk.GetString());

        root.SetField(OCI_TEXT("arr"), arr);
    }

    TEST_F(TestJsonDomCppCreate, SetRootThenGetRoot_ReturnsAttachedDoc)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        json.SetRoot(root);

        EXPECT_NE(JsonNode(), json.GetRoot());
    }

    /* -------------------------------------------------------------------------
       Shared fixture: mutable {} document for DOM mutation ops
       ------------------------------------------------------------------------- */

    class TestJsonDomCppOps : public ::testing::Test
    {
    protected:
        Connection con;
        Json json;

        void SetUp() override
        {
        if (!FeatureAvailableCaps(OCI_FEATURE_JSON)) return;
            con = Connection(AuthInfo(GetEnvironmentCpp(), USR, PWD), DBS);
            json = Json(con);
            json.SetMutable(true);
            json.FromString(OCI_TEXT("{}"));
        }
    };

    TEST_F(TestJsonDomCppOps, SetFieldOnObject_AddsFieldWithValue)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        auto obj = json.CreateObject();
        auto name = json.CreateString(OCI_TEXT("test"));

        obj.SetField(OCI_TEXT("name"), name);

        EXPECT_EQ(1u, obj.GetFieldCount());
        EXPECT_EQ(String(OCI_TEXT("test")), obj.GetField(OCI_TEXT("name")).GetString());
    }

    TEST_F(TestJsonDomCppOps, RemoveFieldOnObject_RemovesField)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        auto obj = json.CreateObject();
        obj.SetField(OCI_TEXT("name"), json.CreateString(OCI_TEXT("test")));

        obj.RemoveField(OCI_TEXT("name"));

        EXPECT_EQ(0u, obj.GetFieldCount());
    }

    TEST_F(TestJsonDomCppOps, SetStringOnNewlyAttachedNodes_UpdatesContainers)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);

        auto obj = json.CreateObject();
        auto field = json.CreateString(OCI_TEXT("before"));
        obj.SetField(OCI_TEXT("added"), field);
        field.SetString(OCI_TEXT("after"));
        EXPECT_EQ(String(OCI_TEXT("after")), obj.GetField(OCI_TEXT("added")).GetString());

        auto arr = json.CreateArray();
        auto item = json.CreateString(OCI_TEXT("before"));
        arr.AppendItem(item);
        item.SetString(OCI_TEXT("after"));
        EXPECT_EQ(String(OCI_TEXT("after")), arr.GetItem(0).GetString());
    }

    TEST_F(TestJsonDomCppOps, AppendItemOnArray_AddsItemAtEnd)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        auto arr = json.CreateArray();
        arr.AppendItem(json.CreateString(OCI_TEXT("one")));

        arr.AppendItem(json.CreateString(OCI_TEXT("three")));

        EXPECT_EQ(2u, arr.GetItemCount());
    }

    TEST_F(TestJsonDomCppOps, InsertItemOnArray_InsertsItemAtIndex)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        auto arr = json.CreateArray();
        arr.AppendItem(json.CreateString(OCI_TEXT("one")));
        arr.AppendItem(json.CreateString(OCI_TEXT("three")));

        arr.InsertItem(1, json.CreateString(OCI_TEXT("two")));

        EXPECT_EQ(3u, arr.GetItemCount());
        EXPECT_EQ(String(OCI_TEXT("two")), arr.GetItem(1).GetString());
    }

    TEST_F(TestJsonDomCppOps, RemoveItemOnArray_RemovesItemAtIndex)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        auto arr = json.CreateArray();
        arr.AppendItem(json.CreateString(OCI_TEXT("one")));
        arr.AppendItem(json.CreateString(OCI_TEXT("two")));
        arr.AppendItem(json.CreateString(OCI_TEXT("three")));

        arr.RemoveItem(0);

        EXPECT_EQ(2u, arr.GetItemCount());
        EXPECT_EQ(String(OCI_TEXT("two")), arr.GetItem(0).GetString());
    }

    TEST_F(TestJsonDomCppOps, SetNumericIntOnNumberNode_RoundTripsValue)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        auto num = json.CreateNode(Json::NodeNumber);

        num.SetNumeric(Int32(-7));

        EXPECT_EQ(-7, num.GetNumeric<Int32>());
    }

    TEST_F(TestJsonDomCppOps, SetNumericDoubleOnNumberNode_RoundTripsValue)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        auto num = json.CreateNode(Json::NodeNumber);

        num.SetNumeric(2.5);

        EXPECT_DOUBLE_EQ(2.5, num.GetNumeric<Double>());
    }

    TEST_F(TestJsonDomCppOps, ClearOnArray_RemovesAllItems)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        auto arr = json.CreateArray();
        arr.AppendItem(json.CreateString(OCI_TEXT("one")));

        arr.Clear();

        EXPECT_EQ(0u, arr.GetItemCount());
    }

    TEST_F(TestJsonDomCppOps, ClearOnObject_RemovesAllFields)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        auto obj = json.CreateObject();
        obj.SetField(OCI_TEXT("name"), json.CreateString(OCI_TEXT("test")));

        obj.Clear();

        EXPECT_EQ(0u, obj.GetFieldCount());
    }

    TEST(TestJsonDomCpp, ValidateDocumentAgainstSchema_EnforcesSchema)
    {
        /* OCIJsonSchemaValidate is gated at 23.4 in the library, above the
           21.1 JSON baseline */
        SKIP_UNLESS(GetTestCaps().client_ver >= OCI_VER_MAKE(23, 4, 0) &&
                    GetTestCaps().server_ver >= OCI_VER_MAKE(23, 4, 0),
                    "OCIJsonSchemaValidate requires client+server >= 23.4");

        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        SKIP_IF_FEATURE_UNAVAILABLE(env, &con, OCI_FEATURE_JSON);

        auto schema = Json(con);
        schema.FromString(OCI_TEXT("{\"type\":\"object\",\"properties\":{\"a\":{\"type\":\"number\"}},\"required\":[\"a\"]}"));

        auto ok = Json(con);
        ok.FromString(OCI_TEXT("{\"a\":1}"));

        ASSERT_TRUE(ok.Validate(schema));

        Json errors;
        ASSERT_TRUE(ok.Validate(schema, errors));

        auto bad = Json(con);
        bad.FromString(OCI_TEXT("{\"a\":\"notanum\"}"));

        ASSERT_FALSE(bad.Validate(schema));
        ASSERT_FALSE(bad.Validate(schema, errors));
        ASSERT_TRUE(errors.GetRoot().GetFieldCount() > 0);
    }
    TEST(TestJsonDomCpp, CopyConstructOnPopulatedJson_CopiesContent)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        SKIP_IF_FEATURE_UNAVAILABLE(env, &con, OCI_FEATURE_JSON);

        auto json = Json(con);
        json.FromString(OCI_TEXT("{\"a\":1}"));

        const auto before = json.ToString();

        auto copy = json;
        ASSERT_FALSE(copy.IsNull());
        EXPECT_EQ(before, copy.ToString());

        json.FromString(OCI_TEXT("{\"a\":2}"));
        EXPECT_EQ(before, copy.ToString());
    }

    TEST(TestJsonDomCpp, CopyAssignIntoNullTarget_CopiesContent)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        SKIP_IF_FEATURE_UNAVAILABLE(env, &con, OCI_FEATURE_JSON);

        auto json = Json(con);
        json.FromString(OCI_TEXT("{\"a\":1}"));

        const auto before = json.ToString();

        Json target;
        ASSERT_TRUE(target.IsNull());
        target = json;
        ASSERT_FALSE(target.IsNull());
        EXPECT_EQ(before, target.ToString());

        json.FromString(OCI_TEXT("{\"a\":2}"));
        EXPECT_EQ(before, target.ToString());
    }

    TEST(TestJsonDomCpp, CopyAssignIntoNonNullTarget_CopiesContent)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        SKIP_IF_FEATURE_UNAVAILABLE(env, &con, OCI_FEATURE_JSON);

        auto json = Json(con);
        json.FromString(OCI_TEXT("{\"a\":1}"));

        auto target = Json(con);
        target.FromString(OCI_TEXT("{\"b\":9}"));

        const auto before = json.ToString();

        target = json;
        EXPECT_EQ(before, target.ToString());

        json.FromString(OCI_TEXT("{\"a\":2}"));
        EXPECT_EQ(before, target.ToString());
    }


    TEST(TestJsonDomCpp, CloneOnEmptyDocument_ProducesValidClone)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        SKIP_IF_FEATURE_UNAVAILABLE(env, &con, OCI_FEATURE_JSON);

        auto json = Json(con);

        const auto clone = json.Clone();
        ASSERT_FALSE(clone.IsNull());
    }

    TEST(TestJsonDomCpp, CopyAssignEmptyDocumentIntoNullTarget_ProducesValidCopy)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        SKIP_IF_FEATURE_UNAVAILABLE(env, &con, OCI_FEATURE_JSON);

        auto json = Json(con);

        Json target;
        target = json;
        ASSERT_FALSE(target.IsNull());
    }


    TEST(TestJsonDomCpp, CopyAssignEmptyDocumentIntoPopulatedTarget_ResetsTargetToEmpty)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        SKIP_IF_FEATURE_UNAVAILABLE(env, &con, OCI_FEATURE_JSON);

        auto empty = Json(con);
        auto target = Json(con);
        target.FromString(OCI_TEXT("{\"a\":1}"));
        ASSERT_FALSE(target.ToBinary().empty());

        target = empty;

        EXPECT_TRUE(target.ToBinary().empty());

        target.FromString(OCI_TEXT("{\"a\":2}"));
        EXPECT_FALSE(target.ToBinary().empty());
    }

    TEST(TestJsonDomCpp, AliasOutlivingMutation_DestructorIsSafe)
    {
        /* the original crash scenario: a stale alias must be safely destructible -
           wrappers never query the DOM on destruction */

        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        SKIP_IF_FEATURE_UNAVAILABLE(env, &con, OCI_FEATURE_JSON);

        auto json = MakeJson(con, OCI_TEXT("{\"a\":1,\"b\":2}"));
        json.SetMutable(true);

        {
            auto root = json.GetRoot();
            auto alias = root.GetField(OCI_TEXT("a"));

            /* the replacement destroys the aliased DOM subtree; alias still in scope */

            root.SetField(OCI_TEXT("a"), json.CreateString(OCI_TEXT("new")));
        }

        /* both wrappers destructed here - nothing further to assert */

        auto verify = json.GetRoot();
        ASSERT_EQ(String(OCI_TEXT("new")), verify.GetField(OCI_TEXT("a")).GetString());
    }

    TEST(TestJsonDomCpp, AttachAlias_ThrowsAndCloneNodeAttaches)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        SKIP_IF_FEATURE_UNAVAILABLE(env, &con, OCI_FEATURE_JSON);

        auto jsonA = MakeJson(con, OCI_TEXT("{\"x\":{\"n\":42}}"));
        jsonA.SetMutable(true);

        auto jsonB = MakeJson(con, OCI_TEXT("null"));
        jsonB.SetMutable(true);

        auto rootA = jsonA.GetRoot();
        auto xA = rootA.GetField(OCI_TEXT("x"));

        /* same document, so ownership is what rejects the attach */

        auto dest = jsonA.CreateObject();
        ASSERT_THROW(dest.SetField(OCI_TEXT("k"), xA), Exception);

        /* the prescribed pattern: CloneNode + attach */

        auto clone = jsonB.CloneNode(xA);
        jsonB.SetRoot(clone);

        auto rootB = jsonB.GetRoot();
        ASSERT_TRUE(rootB.Equals(xA));

        /* independence: mutating the original leaves the clone unchanged */

        xA.SetField(OCI_TEXT("added"), jsonA.CreateNull());
        ASSERT_FALSE(rootB.HasField(OCI_TEXT("added")));
        ASSERT_TRUE(xA.HasField(OCI_TEXT("added")));
    }

}