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

    TEST(TestJsonTextCpp, FromStringThenToString_RoundTripsText)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        SKIP_IF_FEATURE_UNAVAILABLE(env, &con, OCI_FEATURE_JSON);

        auto json = MakeJson(con, OCI_TEXT("{\"name\":\"test\",\"value\":42}"));
        auto text = json.ToString();
        ASSERT_NE(String::npos, text.find(OCI_TEXT("name")));
        ASSERT_NE(String::npos, text.find(OCI_TEXT("test")));
        ASSERT_NE(String::npos, text.find(OCI_TEXT("value")));
        ASSERT_NE(String::npos, text.find(OCI_TEXT("42")));

        ASSERT_EQ(json.ToString(), json.ToString());

        auto json2 = Json(con);
        json2.FromString(OCI_TEXT("{\"pointer\":true}"), 0);
        ASSERT_NE(String::npos, json2.ToString().find(OCI_TEXT("pointer")));

        auto json3 = Json(con);
        json3.FromString(OCI_TEXT("[1,2,3]"));
        ASSERT_NE(String::npos, json3.ToString().find(OCI_TEXT("1")));
    }
    TEST(TestJsonTextCpp, ToBinaryAndFromBinary_RoundTripsJson)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        SKIP_IF_FEATURE_UNAVAILABLE(env, &con, OCI_FEATURE_JSON);

        auto src = MakeJson(con, OCI_TEXT("[1,2,3]"));
        Raw bin = src.ToBinary();
        ASSERT_FALSE(bin.empty());

        auto dest = Json(con);
        dest.FromBinary(bin);
        ASSERT_EQ(src.ToString(), dest.ToString());
    }
    TEST(TestJsonTextCpp, CloneOnJson_DuplicatesContent)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        SKIP_IF_FEATURE_UNAVAILABLE(env, &con, OCI_FEATURE_JSON);

        auto src = MakeJson(con, OCI_TEXT("{\"clone\":true}"));
        const auto dest = src.Clone();
        ASSERT_FALSE(dest.IsNull());
        ASSERT_EQ(src.ToString(), dest.ToString());
        ASSERT_NE(String::npos, dest.ToString().find(OCI_TEXT("clone")));
    }
}
