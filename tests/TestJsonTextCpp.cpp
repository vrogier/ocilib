#include "ocilib_tests.h"
#include "TestFeatures.h"

#include <cstring>

using namespace ocilib;

namespace TestCppApi
{

    static Json MakeJson(const Connection& con, const String& text)
    {
        Json json(con);
        json.LoadText(text);
        return json;
    }

    TEST(TestJsonTextCpp, LoadJsonTextThenToText_RoundTripsText)
    {
        Environment& env = GetEnvironmentCpp();
        Connection con(env, DBS, USR, PWD);
        SKIP_IF_FEATURE_UNAVAILABLE(env, &con, OCI_FEATURE_JSON);

        Json json = MakeJson(con, OCI_TEXT("{\"name\":\"test\",\"value\":42}"));
        String text = json.ToString();
        ASSERT_NE(String::npos, text.find(OCI_TEXT("name")));
        ASSERT_NE(String::npos, text.find(OCI_TEXT("test")));
        ASSERT_NE(String::npos, text.find(OCI_TEXT("value")));
        ASSERT_NE(String::npos, text.find(OCI_TEXT("42")));

        ASSERT_EQ(json.ToString(), json.ToString());

        Json json2(con);
        json2.LoadText(OCI_TEXT("{\"pointer\":true}"), 0);
        ASSERT_NE(String::npos, json2.ToString().find(OCI_TEXT("pointer")));

        Json json3(con);
        json3.LoadText(OCI_TEXT("[1,2,3]"));
        ASSERT_NE(String::npos, json3.ToString().find(OCI_TEXT("1")));
    }
    TEST(TestJsonTextCpp, SaveAndLoadBinary_RoundTripsJson)
    {
        Environment& env = GetEnvironmentCpp();
        Connection con(env, DBS, USR, PWD);
        SKIP_IF_FEATURE_UNAVAILABLE(env, &con, OCI_FEATURE_JSON);

        Json src = MakeJson(con, OCI_TEXT("[1,2,3]"));
        Raw bin = src.ToBinary();
        ASSERT_FALSE(bin.empty());

        Json dest(con);
        dest.LoadBinary(bin);
        ASSERT_EQ(src.ToString(), dest.ToString());
    }
    TEST(TestJsonTextCpp, CloneOnJson_DuplicatesContent)
    {
        Environment& env = GetEnvironmentCpp();
        Connection con(env, DBS, USR, PWD);
        SKIP_IF_FEATURE_UNAVAILABLE(env, &con, OCI_FEATURE_JSON);

        Json src = MakeJson(con, OCI_TEXT("{\"clone\":true}"));
        const Json dest = src.Clone();
        ASSERT_FALSE(dest.IsNull());
        ASSERT_EQ(src.ToString(), dest.ToString());
    }
}
