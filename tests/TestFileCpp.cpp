#include "ocilib_tests.h"

namespace TestCppApi
{
    using namespace ocilib;

    TEST(TestFileCpp, FileGettersAndSetters_RoundTripValues)
    {
        Environment& env = GetEnvironmentCpp();
        auto conn = Connection(AuthInfo(env, USR, PWD), DBS);

        auto file = File(conn);
        ASSERT_FALSE(file.IsOpened());
        ASSERT_EQ(0u, file.GetOffset());

        file.SetInfos(OCI_TEXT("TEST_DIR"), OCI_TEXT("test.txt"));
        ASSERT_EQ(String(OCI_TEXT("TEST_DIR")), file.GetDirectory());
        ASSERT_EQ(String(OCI_TEXT("test.txt")), file.GetName());

        auto file2 = File(conn, OCI_TEXT("TEST_DIR"), OCI_TEXT("test.txt"));
        ASSERT_TRUE(file == file2);
        ASSERT_FALSE(file != file2);

        File file3;
        file3.Assign(file2);
        ASSERT_TRUE(file3 == file2);
        ASSERT_EQ(String(OCI_TEXT("test.txt")), file3.GetName());
    }
}
