#include "ocilib_tests.h"
#include "TestFeatures.h"

#include <cstring>

using namespace ocilib;

namespace TestCppApi
{

    TEST(TestJsonNodeArrayCpp, ArrayItemAccess_ReturnsElements)
    {
        Environment& env = GetEnvironmentCpp();
        Connection con(env, DBS, USR, PWD);
        SKIP_IF_FEATURE_UNAVAILABLE(env, &con, OCI_FEATURE_JSON);

        Json json(con);
        json.SetMutable(true);
        json.LoadText(OCI_TEXT("null"));

        JsonNode arr = json.CreateArray();

        JsonNode item1 = json.CreateString(OCI_TEXT("first"));
        JsonNode item2 = json.CreateString(OCI_TEXT("second"));

        arr.AppendItem(item1);
        arr.AppendItem(item2);

        ASSERT_EQ(2u, arr.GetItemCount());

        JsonNode i1 = arr.GetItem(0);
        ASSERT_EQ(Json::NodeString, i1.GetType());
        ASSERT_EQ(String(OCI_TEXT("first")), i1.GetString());

        JsonNode i2 = arr.GetItem(1);
        ASSERT_EQ(Json::NodeString, i2.GetType());
        ASSERT_EQ(String(OCI_TEXT("second")), i2.GetString());

        JsonNode v1 = arr.GetItem(0);
        ASSERT_EQ(Json::NodeString, v1.GetType());
        ASSERT_EQ(String(OCI_TEXT("first")), v1.GetString());

        json.SetRoot(arr);

        JsonNode verify = json.GetRoot();
        ASSERT_EQ(2u, verify.GetItemCount());
    }
    TEST(TestJsonNodeArrayCpp, GetItemsWithBadPaths_ReturnNull)
    {
        Environment& env = GetEnvironmentCpp();
        Connection con(env, DBS, USR, PWD);
        SKIP_IF_FEATURE_UNAVAILABLE(env, &con, OCI_FEATURE_JSON);

        Json json(con);
        json.SetMutable(true);
        json.LoadText(OCI_TEXT("null"));

        JsonNode scalar = json.CreateString(OCI_TEXT("hello"));
        JsonNode obj = json.CreateObject();
        JsonNode arr = json.CreateArray();
        JsonNode child = json.CreateString(OCI_TEXT("child"));

        ASSERT_THROW((void)(scalar.GetFieldByName(OCI_TEXT("x"))), Exception);
        ASSERT_THROW((void)(scalar.GetFieldByIndex(0)), Exception);
        ASSERT_THROW((void)(scalar.GetFieldName(1)), Exception);
        ASSERT_THROW((void)(scalar.SetField(OCI_TEXT("x"), child)), Exception);

        ASSERT_THROW((void)(obj.GetItem(0)), Exception);
        ASSERT_THROW((void)(obj.AppendItem(child)), Exception);
        ASSERT_THROW((void)(obj.SetItem(1, child)), Exception);

        ASSERT_THROW((void)(arr.SetField(OCI_TEXT("x"), child)), Exception);
        ASSERT_THROW((void)(arr.GetFieldByName(OCI_TEXT("x"))), Exception);
        ASSERT_THROW((void)(arr.GetFieldByIndex(0)), Exception);

        JsonNode number = json.CreateNumber(Number(env, 1.0));
        ASSERT_THROW((void)(number.GetString()), Exception);
        ASSERT_THROW((void)(scalar.GetNumeric<Number>()), Exception);
        ASSERT_THROW((void)(number.GetBoolean()), Exception);
        ASSERT_THROW((void)(number.GetBinary()), Exception);
        ASSERT_THROW((void)(number.GetDate()), Exception);
        ASSERT_THROW((void)(number.GetTimestamp()), Exception);
        ASSERT_THROW((void)(number.GetInterval()), Exception);
        ASSERT_THROW((void)(number.SetString(OCI_TEXT("x"))), Exception);

        JsonNode arr2 = json.CreateArray();
        JsonNode one = json.CreateString(OCI_TEXT("only"));
        arr2.AppendItem(one);

        ASSERT_THROW((void)(arr2.GetItem(99)), Exception);
        ASSERT_THROW((void)(arr2.SetItem(100, child)), Exception);

        JsonNode obj2 = json.CreateObject();
        obj2.SetField(OCI_TEXT("f"), child);

        ASSERT_THROW((void)(obj2.GetFieldByIndex(99)), Exception);
        ASSERT_THROW((void)(obj2.GetFieldName(100)), Exception);
    }

    TEST(TestJsonNodeArrayCpp, RemoveItemsOnArray_ShrinksArray)
    {
        Environment& env = GetEnvironmentCpp();
        Connection con(env, DBS, USR, PWD);
        SKIP_IF_FEATURE_UNAVAILABLE(env, &con, OCI_FEATURE_JSON);

        Json json(con);
        json.SetMutable(true);
        json.LoadText(OCI_TEXT("null"));

        JsonNode arr = json.CreateArray();

        arr.AppendItem(json.CreateString(OCI_TEXT("a")));
        arr.AppendItem(json.CreateString(OCI_TEXT("b")));
        arr.AppendItem(json.CreateString(OCI_TEXT("c")));
        arr.AppendItem(json.CreateString(OCI_TEXT("d")));
        ASSERT_EQ(4u, arr.GetItemCount());

        UInt32 removed = arr.RemoveItems(2, 2);
        ASSERT_EQ(2u, removed);
        ASSERT_EQ(2u, arr.GetItemCount());
        ASSERT_EQ(String(OCI_TEXT("a")), arr.GetItem(0).GetString());
        ASSERT_EQ(String(OCI_TEXT("d")), arr.GetItem(1).GetString());
    }

    TEST(TestJsonNodeArrayCpp, RemoveItemsWithOutOfRangeRange_Throws)
    {
        Environment& env = GetEnvironmentCpp();
        Connection con(env, DBS, USR, PWD);
        SKIP_IF_FEATURE_UNAVAILABLE(env, &con, OCI_FEATURE_JSON);

        Json json(con);
        json.SetMutable(true);
        json.LoadText(OCI_TEXT("null"));

        JsonNode arr = json.CreateArray();

        arr.AppendItem(json.CreateString(OCI_TEXT("a")));
        arr.AppendItem(json.CreateString(OCI_TEXT("b")));
        arr.AppendItem(json.CreateString(OCI_TEXT("c")));

        /* start past the end */
        ASSERT_THROW((void)(arr.RemoveItems(4, 1)), Exception);

        /* count overruns the end */
        ASSERT_THROW((void)(arr.RemoveItems(2, 3)), Exception);

        /* zero start / zero count */
        ASSERT_THROW((void)(arr.RemoveItems(0, 1)), Exception);
        ASSERT_THROW((void)(arr.RemoveItems(1, 0)), Exception);

        /* the array is unchanged after the failures */
        ASSERT_EQ(3u, arr.GetItemCount());
    }
}