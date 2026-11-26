#include "ocilib_tests.h"

namespace TestCppApi
{
    using namespace ocilib;

    TEST(TestResultsetCpp, ReleaseResultsetsOnLiveChild_FreesChild)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(env, DBS, USR, PWD);
        auto stmt = Statement(con);

        stmt.Execute(OCI_TEXT("SELECT 1 FROM dual"));
        auto rs = stmt.GetResultset();
        ASSERT_TRUE(rs.Next());
        ASSERT_EQ(1, rs.Get<OCI_Int32>(0));

        stmt.Execute(OCI_TEXT("SELECT 2 FROM dual"));
        ASSERT_TRUE(rs.IsNull());
    }

    TEST(TestResultsetCpp, ReleaseResultsetsOnExpiredChild_ErasesIt)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(env, DBS, USR, PWD);
        auto stmt = Statement(con);

        stmt.Execute(OCI_TEXT("SELECT 1 FROM dual"));
        {
            auto rs = stmt.GetResultset();
            ASSERT_TRUE(rs.Next());
        }

        stmt.Execute(OCI_TEXT("SELECT 2 FROM dual"));
    }
}
