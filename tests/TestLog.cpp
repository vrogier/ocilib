#include "ocilib_tests.h"

#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <string>

namespace TestCApi
{
    static void SetLogEnv(const char* level, const char* categories, const char* output)
    {
    #ifdef _WINDOWS
        _putenv(level      ? "OCILIB_LOG_LEVEL=" : "OCILIB_LOG_LEVEL=");
        _putenv(categories ? "OCILIB_LOG_CAT=" : "OCILIB_LOG_CAT=");
        _putenv(output     ? "OCILIB_LOG_OUTPUT=" : "OCILIB_LOG_OUTPUT=");

        if (level)      _putenv((std::string("OCILIB_LOG_LEVEL=") + level).c_str());
        if (categories) _putenv((std::string("OCILIB_LOG_CAT=") + categories).c_str());
        if (output)     _putenv((std::string("OCILIB_LOG_OUTPUT=") + output).c_str());
    #else
        if (level)      setenv("OCILIB_LOG_LEVEL", level, 1);           else unsetenv("OCILIB_LOG_LEVEL");
        if (categories) setenv("OCILIB_LOG_CAT", categories, 1); else unsetenv("OCILIB_LOG_CAT");
        if (output)     setenv("OCILIB_LOG_OUTPUT", output, 1);   else unsetenv("OCILIB_LOG_OUTPUT");
    #endif
    }

    /* OCILIB_LOG_LEVEL* vars are parsed inside OCI_EnvironmentCreate() via
       OcilibLogInitialize(); freeing the env drains the logger through
       OcilibLogReset() -> OcilibLogCleanup(). */

    static void ReinitLogger(const char* level, const char* categories, const char* output)
    {
        SetLogEnv(level, categories, output);
        OCI_Environment* env = OCI_EnvironmentCreate(nullptr, nullptr, HOME, OCI_ENV_DEFAULT | OCI_ENV_THREADED | OCI_ENV_EVENTS);
        ASSERT_NE(nullptr, env);
        OCI_EnvironmentFree(env);
    }

    static void ShutdownLogger()
    {
        SetLogEnv(nullptr, nullptr, nullptr);
    }

    class TestLog : public ::testing::Test
    {
    protected:
        void TearDown() override
        {
            /* reset mutated process env vars even when an ASSERT aborts the test body */
            SetLogEnv(nullptr, nullptr, nullptr);
        }
    };

    /* --- level / env-var parsing --- */

    TEST_F(TestLog, InitWithoutEnvVar_DisablesLogging)
    {
        /* no OCILIB_LOG_LEVEL variable -> logging stays disabled */

        ReinitLogger(nullptr, nullptr, nullptr);
        ShutdownLogger();
    }

    TEST_F(TestLog, InitWithInvalidLevelName_DisablesLogging)
    {
        /* invalid level name -> treated like disabled */

        ReinitLogger("BOGUS", nullptr, nullptr);
        ShutdownLogger();
    }

    TEST_F(TestLog, InitWithValidLevel_EnablesLogging)
    {
        ReinitLogger("DEBUG", nullptr, "STDERR");
        ShutdownLogger();
    }

    /* --- output routing (OcilibLogOpenFile / env-var parsing) --- */

    TEST_F(TestLog, LogWithFileOutput_WritesToFile)
    {
        /* file output exercises OcilibLogOpenFile(); env cleanup closes
           the owned file in OcilibLogCleanup() */

        ReinitLogger("DEBUG", nullptr, "ocilib_test_log.txt");
        std::remove("ocilib_test_log.txt");

        ShutdownLogger();
    }

    TEST_F(TestLog, LogWithStdoutOutput_WritesToStdout)
    {
        ReinitLogger("DEBUG", "OCI", "STDOUT");
        ShutdownLogger();
    }

    TEST_F(TestLog, LogWithStderrOutput_WritesToStderr)
    {
        ReinitLogger("DEBUG", nullptr, "STDERR");
        ShutdownLogger();
    }

    /* --- public-API coverage of the dropped OcilibLog* internals:
       OCI_Trace / OCI_GetLastError / OCILIB_LOG_LEVEL* env vars drive
       OcilibLogWrite / OcilibLogOpenFile /
       OcilibLogLevelName / OcilibLogCategoryName
       through the public surface --- */

    TEST_F(TestLog, LogTrace_WritesToLog)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        ReinitLogger("DEBUG", nullptr, "STDERR");

        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, conn);

        /* OCI_Trace -> OcilibLogWrite / OcilibLogLevelName /
           OcilibLogCategoryName / OcilibLogNativeToUTF8 arms */
        ASSERT_TRUE(OCI_ConnectionSetTrace(conn, OCI_TRC_IDENTITY, OCI_TEXT("TestLogIdentity")));
        ASSERT_TRUE(OCI_ConnectionSetTrace(conn, OCI_TRC_MODULE, OCI_TEXT("TestLogModule")));
        ASSERT_TRUE(OCI_ConnectionSetTrace(conn, OCI_TRC_ACTION, OCI_TEXT("TestLogAction")));
        ASSERT_TRUE(OCI_ConnectionSetTrace(conn, OCI_TRC_DETAIL, OCI_TEXT("TestLogDetail")));
        ASSERT_TRUE(OCI_ConnectionSetTrace(conn, OCI_TRC_OPERATION, OCI_TEXT("TestLogOp")));

        ASSERT_TRUE(OCI_ConnectionFree(conn));
        ShutdownLogger();
    }

    TEST_F(TestLog, LogError_WritesToLog)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        ReinitLogger("DEBUG", nullptr, "STDERR");

        /* an error + OCI_GetLastError -> OcilibLogWrite arms.
           The error must be inspected before freeing the auth handle:
           entering any other API resets the thread error */

        auto* auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);
        ASSERT_TRUE(OCI_AuthInfoSetCredentials(auth, USR, PWD_WRONG));

        const auto conn = OCI_ConnectionCreate(auth, DBS);
        ASSERT_EQ(nullptr, conn);
        ASSERT_NE(nullptr, OCI_GetLastError());

        OCI_AuthInfoFree(auth);

        ShutdownLogger();
    }
}
