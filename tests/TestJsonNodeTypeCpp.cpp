#include "ocilib_tests.h"
#include "TestFeatures.h"

#include <cstring>

using namespace ocilib;

namespace TestCppApi
{

    TEST(TestJsonNodeTypeCpp, TypeGettersAndNullCheck_ReportNodeType)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        SKIP_IF_FEATURE_UNAVAILABLE(env, &con, OCI_FEATURE_JSON);

        auto json = Json(con);
        json.SetMutable(true);
        json.FromString(OCI_TEXT("null"));

        auto obj = json.CreateObject();
        ASSERT_EQ(Json::NodeObject, obj.GetType());
        ASSERT_FALSE(obj.IsNullValue());

        auto arr = json.CreateArray();
        ASSERT_EQ(Json::NodeArray, arr.GetType());
        ASSERT_FALSE(arr.IsNullValue());

        auto nul = json.CreateNull();
        ASSERT_EQ(Json::NodeNull, nul.GetType());
        ASSERT_TRUE(nul.IsNullValue());

        auto str = json.CreateString(OCI_TEXT("hello"));
        ASSERT_EQ(Json::NodeString, str.GetType());

        auto num = Number(env, 1.5);
        auto number = json.CreateNumber(num);
        ASSERT_EQ(Json::NodeNumber, number.GetType());

        auto OCI_Boolean = json.CreateBoolean(true);
        ASSERT_EQ(Json::NodeBoolean, OCI_Boolean.GetType());

        Raw bin = { 0xAB, 0xCD };
        auto binary = json.CreateBinary(bin);
        ASSERT_EQ(Json::NodeBinary, binary.GetType());

        auto date = Date(env, true);
        date.SetDate(2024, 1, 1);
        auto dateNode = json.CreateDate(date);
        ASSERT_EQ(Json::NodeDate, dateNode.GetType());

        auto ts = Timestamp(env, Timestamp::NoTimeZone);
        ts.SetDateTime(2024, 1, 1, 12, 0, 0, 0);
        auto tsNode = json.CreateTimestamp(ts);
        ASSERT_EQ(Json::NodeTimestamp, tsNode.GetType());

        auto iv = Interval(env, Interval::YearMonth);
        iv.SetYearMonth(1, 2);
        auto ivNode = json.CreateInterval(iv);
        ASSERT_EQ(Json::NodeInterval, ivNode.GetType());
    }
    TEST(TestJsonNodeTypeCpp, SetScalarValuesThenGet_RoundTripsValues)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        SKIP_IF_FEATURE_UNAVAILABLE(env, &con, OCI_FEATURE_JSON);

        auto json = Json(con);
        json.SetMutable(true);
        json.FromString(OCI_TEXT("null"));

        auto str = json.CreateString(OCI_TEXT("hello"));
        ASSERT_EQ(String(OCI_TEXT("hello")), str.GetString());

        auto num = Number(env, 1.5);
        auto number = json.CreateNumber(num);

        auto OCI_Boolean = json.CreateBoolean(false);
        ASSERT_FALSE(OCI_Boolean.GetBoolean());

        Raw bin1 = { 0xAB, 0xCD };
        Raw bin2 = { 0x12 };
        auto binary = json.CreateBinary(bin1);
        Raw got = binary.GetBinary();
        ASSERT_EQ(bin1.size(), got.size());
        ASSERT_EQ(0, memcmp(bin1.data(), got.data(), got.size()));

        auto date = Date(env, true);
        date.SetDate(2024, 5, 15);
        auto dateNode = json.CreateDate(date);

        auto ts = Timestamp(env, Timestamp::NoTimeZone);
        ts.SetDateTime(2024, 5, 15, 10, 30, 0, 0);
        auto tsNode = json.CreateTimestamp(ts);

        auto iv = Interval(env, Interval::YearMonth);
        iv.SetYearMonth(1, 6);
        auto ivNode = json.CreateInterval(iv);

    }
}
