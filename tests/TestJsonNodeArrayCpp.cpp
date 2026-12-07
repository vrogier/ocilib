#include "ocilib_tests.h"
#include "TestFeatures.h"

#include <cstring>

using namespace ocilib;

namespace TestCppApi
{

    TEST(TestJsonNodeArrayCpp, ArrayItemAccess_ReturnsElements)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        SKIP_IF_FEATURE_UNAVAILABLE(env, &con, OCI_FEATURE_JSON);

        auto json = Json(con);
        json.SetMutable(true);
        json.FromString(OCI_TEXT("null"));

        auto arr = json.CreateArray();

        auto item1 = json.CreateString(OCI_TEXT("first"));
        auto item2 = json.CreateString(OCI_TEXT("second"));

        arr.AppendItem(item1);
        arr.AppendItem(item2);

        ASSERT_EQ(2u, arr.GetItemCount());

        auto i1 = arr.GetItem(0);
        ASSERT_EQ(Json::NodeString, i1.GetType());
        ASSERT_EQ(String(OCI_TEXT("first")), i1.GetString());

        auto i2 = arr.GetItem(1);
        ASSERT_EQ(Json::NodeString, i2.GetType());
        ASSERT_EQ(String(OCI_TEXT("second")), i2.GetString());

        auto v1 = arr.GetItem(0);
        ASSERT_EQ(Json::NodeString, v1.GetType());
        ASSERT_EQ(String(OCI_TEXT("first")), v1.GetString());

        json.SetRoot(arr);

        auto verify = json.GetRoot();
        ASSERT_EQ(2u, verify.GetItemCount());
    }
    TEST(TestJsonNodeArrayCpp, GetItemsWithBadPaths_ReturnNull)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        SKIP_IF_FEATURE_UNAVAILABLE(env, &con, OCI_FEATURE_JSON);

        auto json = Json(con);
        json.SetMutable(true);
        json.FromString(OCI_TEXT("null"));

        auto scalar = json.CreateString(OCI_TEXT("hello"));
        auto obj = json.CreateObject();
        auto arr = json.CreateArray();
        auto child = json.CreateString(OCI_TEXT("child"));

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

        auto number = json.CreateNumber(Number(env, 1.0));
        ASSERT_THROW((void)(number.GetString()), Exception);
        ASSERT_THROW((void)(scalar.GetNumeric<Number>()), Exception);
        ASSERT_THROW((void)(number.GetBoolean()), Exception);
        ASSERT_THROW((void)(number.GetBinary()), Exception);
        ASSERT_THROW((void)(number.GetDate()), Exception);
        ASSERT_THROW((void)(number.GetTimestamp()), Exception);
        ASSERT_THROW((void)(number.GetInterval()), Exception);
        ASSERT_THROW((void)(number.SetString(OCI_TEXT("x"))), Exception);

        auto arr2 = json.CreateArray();
        auto one = json.CreateString(OCI_TEXT("only"));
        arr2.AppendItem(one);

        ASSERT_THROW((void)(arr2.GetItem(99)), Exception);
        ASSERT_THROW((void)(arr2.SetItem(100, child)), Exception);

        auto obj2 = json.CreateObject();
        obj2.SetField(OCI_TEXT("f"), child);

        ASSERT_THROW((void)(obj2.GetFieldByIndex(99)), Exception);
        ASSERT_THROW((void)(obj2.GetFieldName(100)), Exception);
    }

    TEST(TestJsonNodeArrayCpp, ArrayIndexOperations_UseZeroBasedPositions)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        SKIP_IF_FEATURE_UNAVAILABLE(env, &con, OCI_FEATURE_JSON);

        auto json = Json(con);
        json.SetMutable(true);
        json.FromString(OCI_TEXT("null"));

        auto arr = json.CreateArray();

        auto zero = json.CreateString(OCI_TEXT("zero"));
        auto one = json.CreateString(OCI_TEXT("one"));
        auto two = json.CreateString(OCI_TEXT("two"));
        arr.AppendItem(zero);
        arr.AppendItem(one);
        arr.AppendItem(two);

        auto three = json.CreateString(OCI_TEXT("three"));
        arr.InsertItem(3, three);
        ASSERT_EQ(4u, arr.GetItemCount());

        auto first = json.CreateString(OCI_TEXT("first"));
        arr.InsertItem(0, first);
        ASSERT_EQ(5u, arr.GetItemCount());
        ASSERT_EQ(String(OCI_TEXT("first")), arr.GetItem(0).GetString());

        auto replacement = json.CreateString(OCI_TEXT("replacement"));
        arr.SetItem(1, replacement);
        ASSERT_EQ(5u, arr.GetItemCount());
        ASSERT_EQ(String(OCI_TEXT("replacement")), arr.GetItem(1).GetString());
        ASSERT_EQ(String(OCI_TEXT("one")), arr.GetItem(2).GetString());

        arr.RemoveItem(4);
        ASSERT_EQ(4u, arr.GetItemCount());
        ASSERT_THROW((void)(arr.RemoveItem(4)), Exception);

        auto invalid = json.CreateString(OCI_TEXT("invalid"));
        ASSERT_THROW((void)(arr.InsertItem(5, invalid)), Exception);

        ASSERT_EQ(2u, arr.RemoveItems(0, 2));
        ASSERT_EQ(2u, arr.GetItemCount());
        ASSERT_EQ(String(OCI_TEXT("one")), arr.GetItem(0).GetString());
        ASSERT_EQ(String(OCI_TEXT("two")), arr.GetItem(1).GetString());
    }

    TEST(TestJsonNodeArrayCpp, RemoveItemsOnArray_ShrinksArray)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        SKIP_IF_FEATURE_UNAVAILABLE(env, &con, OCI_FEATURE_JSON);

        auto json = Json(con);
        json.SetMutable(true);
        json.FromString(OCI_TEXT("null"));

        auto arr = json.CreateArray();

        arr.AppendItem(json.CreateString(OCI_TEXT("a")));
        arr.AppendItem(json.CreateString(OCI_TEXT("b")));
        arr.AppendItem(json.CreateString(OCI_TEXT("c")));
        arr.AppendItem(json.CreateString(OCI_TEXT("d")));
        ASSERT_EQ(4u, arr.GetItemCount());

        UInt32 removed = arr.RemoveItems(1, 2);
        ASSERT_EQ(2u, removed);
        ASSERT_EQ(2u, arr.GetItemCount());
        ASSERT_EQ(String(OCI_TEXT("a")), arr.GetItem(0).GetString());
        ASSERT_EQ(String(OCI_TEXT("d")), arr.GetItem(1).GetString());
    }

    TEST(TestJsonNodeArrayCpp, RemoveItemsWithOutOfRangeRange_Throws)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        SKIP_IF_FEATURE_UNAVAILABLE(env, &con, OCI_FEATURE_JSON);

        auto json = Json(con);
        json.SetMutable(true);
        json.FromString(OCI_TEXT("null"));

        auto arr = json.CreateArray();

        arr.AppendItem(json.CreateString(OCI_TEXT("a")));
        arr.AppendItem(json.CreateString(OCI_TEXT("b")));
        arr.AppendItem(json.CreateString(OCI_TEXT("c")));

        /* start past the end */
        ASSERT_THROW((void)(arr.RemoveItems(3, 1)), Exception);

        /* count overruns the end */
        ASSERT_THROW((void)(arr.RemoveItems(1, 3)), Exception);

        /* zero count */
        ASSERT_THROW((void)(arr.RemoveItems(1, 0)), Exception);

        /* the array is unchanged after the failures */
        ASSERT_EQ(3u, arr.GetItemCount());
    }
}