#include "ocilib_tests.h"

using namespace ocilib;

namespace TestCppApi
{
    static String EchoArg(StringArg arg)
    {
        return arg.ToString();
    }

    TEST(TestStringArg, FromLiteral_ReferencesCharacters)
    {
        const OCI_Char* literal = OCI_TEXT("select 1 from dual");

        StringArg arg(literal);

        ASSERT_EQ(literal, arg.c_str());
        ASSERT_EQ(ostrlen(literal), arg.size());
        ASSERT_FALSE(arg.empty());
    }

    TEST(TestStringArg, FromString_ReferencesStringBuffer)
    {
        const String str(OCI_TEXT("abc"));

        StringArg arg(str);

        ASSERT_EQ(str.c_str(), arg.c_str());
        ASSERT_EQ(3u, arg.size());
        ASSERT_EQ(str, arg.ToString());
    }

    TEST(TestStringArg, FromNullPointer_IsEmpty)
    {
        StringArg arg(static_cast<const OCI_Char*>(nullptr));

        ASSERT_NE(nullptr, arg.c_str());
        ASSERT_TRUE(arg.empty());
        ASSERT_EQ(0u, arg.size());
    }

    TEST(TestStringArg, ToStringView_KeepsContent)
    {
        StringArg arg(OCI_TEXT("hello"));

        StringView view = arg;

        ASSERT_EQ(5u, view.size());
        ASSERT_EQ(String(OCI_TEXT("hello")), String(view));
    }

    TEST(TestStringArg, ImplicitConversions_AcceptLiteralStringAndTemporary)
    {
        const String str(OCI_TEXT("value"));

        ASSERT_EQ(String(OCI_TEXT("lit")), EchoArg(OCI_TEXT("lit")));
        ASSERT_EQ(str, EchoArg(str));
        ASSERT_EQ(String(OCI_TEXT("value!")), EchoArg(str + OCI_TEXT("!")));
    }

    TEST(TestStringArg, StatementExecute_AcceptsLiteralWithoutString)
    {
        auto& env = GetEnvironmentCpp();

        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto st = Statement(con);

        auto rs = st.ExecuteAndGetResultset(OCI_TEXT("select 42 as answer from dual"));
        ASSERT_TRUE(rs.Next());
        ASSERT_EQ(42, rs.Get<int>(OCI_TEXT("ANSWER")));
    }
}
