#include "ocilib_tests.h"

namespace TestCppApi
{
    using namespace ocilib;

    TEST(TestFileCpp, FileGettersAndSetters_RoundTripValues)
    {
        Environment& env = GetEnvironmentCpp();
        Connection conn(env, DBS, USR, PWD);

        File file(conn);
        ASSERT_FALSE(file.IsOpened());
        ASSERT_EQ(0u, file.GetOffset());

        file.SetInfos(OCI_TEXT("TEST_DIR"), OCI_TEXT("test.txt"));
        ASSERT_EQ(String(OCI_TEXT("TEST_DIR")), file.GetDirectory());
        ASSERT_EQ(String(OCI_TEXT("test.txt")), file.GetName());

        File file2(conn, OCI_TEXT("TEST_DIR"), OCI_TEXT("test.txt"));
        ASSERT_TRUE(file == file2);
        ASSERT_FALSE(file != file2);

        File file3 = file2.Clone();
        ASSERT_TRUE(file3 == file2);
        ASSERT_EQ(String(OCI_TEXT("test.txt")), file3.GetName());
    }
}
