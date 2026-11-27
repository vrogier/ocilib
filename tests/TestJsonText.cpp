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

    String GetJsonText(OCI_Json* json)
    {
        OCI_UInt32 len = 0;
        if (!OCI_JsonToText(json, nullptr, &len, 0))
        {
            ADD_FAILURE() << "OCI_JsonToText size query failed";
            return String();
        }

        OCI_Char* buffer = new OCI_Char[len + 1];
        OCI_UInt32 len2 = len + 1;
        if (!OCI_JsonToText(json, buffer, &len2, 0))
        {
            delete[] buffer;
            ADD_FAILURE() << "OCI_JsonToText failed";
            return String();
        }
        buffer[len2] = 0;

        String result(buffer);
        delete[] buffer;
        return result;
    }
}

namespace TestCApi
{
    TEST(TestJsonText, LoadJsonTextThenToText_RoundTripsText)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        auto env = GetEnvironment(nullptr);
        const auto conn = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, conn);

        const auto json = JsonFromText(conn, OCI_TEXT("{\"name\":\"test\",\"value\":42}"));
        ASSERT_NE(nullptr, json);

        String text = GetJsonText(json);
        ASSERT_NE(String::npos, text.find(OCI_TEXT("name")));
        ASSERT_NE(String::npos, text.find(OCI_TEXT("test")));
        ASSERT_NE(String::npos, text.find(OCI_TEXT("value")));
        ASSERT_NE(String::npos, text.find(OCI_TEXT("42")));

        OCI_UInt32 prettyLen = 0;
        ASSERT_TRUE(OCI_JsonToText(json, nullptr, &prettyLen, OCI_JTP_PRETTY));
        ASSERT_GT(prettyLen, 0u);

        ASSERT_TRUE(OCI_JsonFree(json));
        ASSERT_TRUE(OCI_ConnectionFree(conn));
    }
    TEST(TestJsonText, SaveAndLoadBinary_RoundTripsJson)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        auto env = GetEnvironment(nullptr);
        const auto conn = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, conn);

        const auto json1 = JsonFromText(conn, OCI_TEXT("[1,2,3]"));
        ASSERT_NE(nullptr, json1);

        OCI_UInt32 binLen = 0;
        ASSERT_TRUE(OCI_JsonToBinary(json1, nullptr, &binLen));
        ASSERT_GT(binLen, 0u);

        unsigned char* buffer = new unsigned char[binLen];
        OCI_UInt32 binLen2 = binLen;
        ASSERT_TRUE(OCI_JsonToBinary(json1, buffer, &binLen2));

        const auto json2 = OCI_JsonCreate(conn);
        ASSERT_NE(nullptr, json2);
        ASSERT_TRUE(OCI_JsonLoadBinary(json2, buffer, binLen2));

        String text1 = GetJsonText(json1);
        String text2 = GetJsonText(json2);
        ASSERT_EQ(text1, text2);

        delete[] buffer;
        ASSERT_TRUE(OCI_JsonFree(json2));
        ASSERT_TRUE(OCI_JsonFree(json1));
        ASSERT_TRUE(OCI_ConnectionFree(conn));
    }
    TEST(TestJsonText, CloneOnJson_DuplicatesContent)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        auto env = GetEnvironment(nullptr);
        const auto conn = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, conn);

        const auto src = JsonFromText(conn, OCI_TEXT("{\"clone\":true}"));
        ASSERT_NE(nullptr, src);

        const auto dest = OCI_JsonCreate(conn);
        ASSERT_NE(nullptr, dest);
        ASSERT_TRUE(OCI_JsonCopy(dest, src));

        ASSERT_EQ(GetJsonText(src), GetJsonText(dest));
        ASSERT_NE(String::npos, GetJsonText(dest).find(OCI_TEXT("clone")));

        ASSERT_TRUE(OCI_JsonFree(dest));
        ASSERT_TRUE(OCI_JsonFree(src));
        ASSERT_TRUE(OCI_ConnectionFree(conn));
    }






    TEST(TestJsonText, LoadText_MalformedJson_ReturnsFalse)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        const auto env = GetEnvironment(nullptr);
        const auto conn = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        const auto json = OCI_JsonCreate(conn);
        ASSERT_NE(nullptr, json);

        ASSERT_FALSE(OCI_JsonLoadText(json, OCI_TEXT("{unclosed"), 9, OCI_JTV_ALLOW_NONE, OCI_JTE_DETECT));
        ASSERT_NE(nullptr, OCI_GetLastError());

        OCI_JsonFree(json);
        ASSERT_TRUE(OCI_ConnectionFree(conn));
    }

    class TestJsonTextNullArgs : public ::testing::TestWithParam<NullArgCase> {};

    TEST_P(TestJsonTextNullArgs, CalledWithNullHandle_ReturnsFailure)
    {
        RunNullArgCase(GetParam());
    }

    INSTANTIATE_TEST_CASE_P(NullArgs, TestJsonTextNullArgs,
        ::testing::ValuesIn(NullArgCases
        {
            { "JsonLoadBinary", [] { return !OCI_JsonLoadBinary(nullptr, NullArgBuffer(), 1); } },
            { "JsonLoadText", [] { return !OCI_JsonLoadText(nullptr, OCI_TEXT("x"), 1, 1, 1); } },
            { "JsonToBinary", [] { return !OCI_JsonToBinary(nullptr, NullArgBuffer(), NullArgOut<OCI_UInt32>()); } },
            { "JsonToText", [] { return !OCI_JsonToText(nullptr, NullArgText(), NullArgOut<OCI_UInt32>(), 1); } },
            { "JsonValidate", [] { return !OCI_JsonValidate(nullptr, nullptr, nullptr); } },
        }));

}
