#include "ocilib_tests.h"
#include "NullArgs.h"
#include <cstdlib>
#include <filesystem>
#include <string>

namespace TestCApi
{
    TEST(TestError, ErrorGettersOnRaisedError_ReturnDetails)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        /* the error must be inspected before freeing the auth handle:
           entering any other API resets the thread error */

        auto* auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);
        ASSERT_TRUE(OCI_AuthInfoSetCredentials(auth, USR, PWD_WRONG));

        const auto con = OCI_ConnectionCreate(auth, DBS);
        ASSERT_EQ(nullptr, con);

        auto err = OCI_GetLastError();
        ASSERT_NE(nullptr, err);

        ASSERT_EQ(OCI_ERR_CAT_OCI, OCI_ErrorGetCategory(err));
        ASSERT_EQ(1017, OCI_ErrorGetCode(err));
        ASSERT_NE(nullptr, OCI_ErrorGetString(err));
        ASSERT_NE(nullptr, OCI_ErrorGetLocation(err));
        ASSERT_EQ(nullptr, OCI_ErrorGetConnection(err));
        ASSERT_EQ(nullptr, OCI_ErrorGetStatement(err));
        ASSERT_EQ(-1, OCI_ErrorGetRow(err));

        OCI_AuthInfoFree(auth);

    }

    TEST(TestError, ExecuteInvalidSql_ReportsOciError)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto con = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, con);

        const auto stmt = OCI_StatementCreate(con);
        ASSERT_NE(nullptr, stmt);

        ASSERT_FALSE(OCI_StatementExecute(stmt, OCI_TEXT("select * from nonexistent_table_xyz")));

        auto err = OCI_GetLastError();
        ASSERT_NE(nullptr, err);

        ASSERT_EQ(OCI_ERR_CAT_OCI, OCI_ErrorGetCategory(err));
        ASSERT_NE(nullptr, OCI_ErrorGetString(err));
        ASSERT_EQ(con, OCI_ErrorGetConnection(err));
        ASSERT_EQ(stmt, OCI_ErrorGetStatement(err));

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(con));

    }

    TEST(TestError, InsertTooLongValue_ReportsOraError)
    {
        ExecDML(OCI_TEXT("drop table TestErrorData"));
        ExecDML(OCI_TEXT("create table TestErrorData (value varchar2(5))"));

        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto con = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, con);

        const auto stmt = OCI_StatementCreate(con);
        ASSERT_NE(nullptr, stmt);

        ASSERT_FALSE(OCI_StatementExecute(stmt, OCI_TEXT("insert into TestErrorData values ('too long')")));

        auto err = OCI_GetLastError();
        ASSERT_NE(nullptr, err);

        ASSERT_EQ(OCI_ERR_CAT_OCI, OCI_ErrorGetCategory(err));
        ASSERT_NE(nullptr, OCI_ErrorGetString(err));
        ASSERT_EQ(con, OCI_ErrorGetConnection(err));
        ASSERT_EQ(stmt, OCI_ErrorGetStatement(err));
        ASSERT_EQ(-1, OCI_ErrorGetRow(err)); 
        
        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(con));

        ExecDML(OCI_TEXT("drop table TestErrorData"));
    }

    TEST(TestError, PoolCreateWithBadCredentials_ReportsError)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        auto* auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);
        ASSERT_TRUE(OCI_AuthInfoSetCredentials(auth, USR, PWD_WRONG));

        const auto pool = OCI_PoolCreate(auth, DBS, OCI_POOL_SESSION, 0, 1, 1);
        ASSERT_NE(nullptr, pool);

        OCI_AuthInfoFree(auth);

        const auto con = OCI_PoolGetConnection(pool, nullptr, nullptr);
        ASSERT_EQ(nullptr, con);

        auto err = OCI_GetLastError();
        ASSERT_NE(nullptr, err);

        ASSERT_EQ(OCI_ERR_CAT_OCI, OCI_ErrorGetCategory(err));
        ASSERT_EQ(1017, OCI_ErrorGetCode(err));
        ASSERT_NE(nullptr, OCI_ErrorGetString(err));
        ASSERT_EQ(nullptr, OCI_ErrorGetConnection(err));
        ASSERT_EQ(nullptr, OCI_ErrorGetStatement(err));
        (void) OCI_HandleGetEnvironment(err);

        ASSERT_TRUE(OCI_PoolFree(pool));

    }

    TEST(TestError, InternalApiFailure_ReportsLibError)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto con = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, con);

        const auto stmt = OCI_StatementCreate(con);
        ASSERT_NE(nullptr, stmt);

        ASSERT_FALSE(OCI_StatementSetFetchMode(stmt, 9999));

        auto err = OCI_GetLastError();
        ASSERT_NE(nullptr, err);

        ASSERT_EQ(OCI_ERR_CAT_LIB, OCI_ErrorGetCategory(err));
        ASSERT_EQ(OCI_ERR_ARG_INVALID_VALUE, OCI_ErrorGetCode(err));
        ASSERT_NE(nullptr, OCI_ErrorGetString(err));
        ASSERT_EQ(stmt, OCI_ErrorGetStatement(err));

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(con));

    }

    TEST(TestError, LibErrorMessage_HasPrefixedSourceAndComposedString)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        ASSERT_FALSE(OCI_StatementFree(nullptr));

        auto err = OCI_GetLastError();
        ASSERT_NE(nullptr, err);
        ASSERT_EQ(OCI_ERR_CAT_LIB, OCI_ErrorGetCategory(err));
        ASSERT_EQ(OCI_ERR_NULL_POINTER, OCI_ErrorGetCode(err));

        const auto* sourceText = OCI_ErrorGetMessage(err);
        ASSERT_NE(nullptr, sourceText);
        const String source(sourceText);

        OCI_Char prefixBuffer[32];
        osprintf(prefixBuffer, OCI_TEXT("LIB-%05u: "), static_cast<unsigned int>(OCI_ERR_NULL_POINTER));
        const String prefix(prefixBuffer);

        ASSERT_EQ(OCI_TEXT("LIB-00007: "), prefix);
        ASSERT_EQ(prefix, source.substr(0, prefix.size()));
        ASSERT_GT(source.size(), prefix.size());

        const auto* composedText = OCI_ErrorGetString(err);
        ASSERT_NE(nullptr, composedText);
        const String composed(composedText);

        ASSERT_EQ(0u, composed.find(OCI_TEXT("Error occurred at ")));
        ASSERT_TRUE(composed.size() >= source.size());
        ASSERT_EQ(source, composed.substr(composed.size() - source.size()));
    }

    TEST(TestError, OracleErrorMessage_PassesThroughSourceAndComposedString)
    {
        const auto con = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, con);

        const auto stmt = OCI_StatementCreate(con);
        ASSERT_NE(nullptr, stmt);

        ASSERT_FALSE(OCI_StatementExecute(stmt, OCI_TEXT("select * from nonexistent_table_xyz")));

        auto err = OCI_GetLastError();
        ASSERT_NE(nullptr, err);
        ASSERT_EQ(OCI_ERR_CAT_OCI, OCI_ErrorGetCategory(err));

        const auto* sourceText = OCI_ErrorGetMessage(err);
        ASSERT_NE(nullptr, sourceText);
        const String source(sourceText);
        ASSERT_EQ(0u, source.find(OCI_TEXT("ORA-")));

        const auto* composedText = OCI_ErrorGetString(err);
        ASSERT_NE(nullptr, composedText);
        const String composed(composedText);

        ASSERT_EQ(0u, composed.find(OCI_TEXT("Error occurred at ")));
        ASSERT_TRUE(composed.size() >= source.size());
        ASSERT_EQ(source, composed.substr(composed.size() - source.size()));

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(con));
    }

    TEST(TestError, ErrorGetMessageWithoutError_ReturnsEmptyString)
    {
        const auto* sourceText = OCI_ErrorGetMessage(nullptr);
        ASSERT_NE(nullptr, sourceText);
        ASSERT_EQ(String(), String(sourceText));
    }

    TEST(TestError, ErrorFromDateTimestampIntervalApi_ReportsSource)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto con = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, con);

        const auto date = OCI_DateCreate(env);
        const auto ts = OCI_TimestampCreate(env, OCI_TIMESTAMP);
        const auto iv = OCI_IntervalCreate(env, OCI_INTERVAL_DS);
        ASSERT_NE(nullptr, date);
        ASSERT_NE(nullptr, ts);
        ASSERT_NE(nullptr, iv);

        OCI_Char buf[64];

        ASSERT_FALSE(OCI_DateToText(date, OCI_TEXT("BAD_FMT"), buf, TextCapacity(64)));
        auto err = OCI_GetLastError();
        if (err != nullptr)
        {
            ASSERT_EQ(nullptr, OCI_ErrorGetConnection(err));
        }

        ASSERT_FALSE(OCI_TimestampToText(ts, OCI_TEXT("BAD_FMT"), 3, buf, TextCapacity(64)));
        err = OCI_GetLastError();
        if (err != nullptr)
        {
            ASSERT_EQ(nullptr, OCI_ErrorGetConnection(err));
        }

        ASSERT_FALSE(OCI_IntervalToText(iv, 2, 3, buf, TextCapacity(1)));
        err = OCI_GetLastError();
        if (err != nullptr)
        {
            ASSERT_EQ(nullptr, OCI_ErrorGetConnection(err));
        }

        ASSERT_TRUE(OCI_DateFree(date));
        ASSERT_TRUE(OCI_TimestampFree(ts));
        ASSERT_TRUE(OCI_IntervalFree(iv));
        ASSERT_TRUE(OCI_ConnectionFree(con));

    }

    TEST(TestError, FetchOnFailedStatement_ReportsError)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto con = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, con);

        const auto stmt = OCI_StatementCreate(con);
        ASSERT_NE(nullptr, stmt);

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("select 1 from dual")));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);

        ASSERT_FALSE(OCI_ResultsetFetchPrev(rs));

        auto err = OCI_GetLastError();
        ASSERT_NE(nullptr, err);

        ASSERT_EQ(stmt, OCI_ErrorGetStatement(err));
        ASSERT_EQ(con, OCI_ErrorGetConnection(err));

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(con));

    }

    TEST(TestError, BindError_CarriesConnectionAndStatement)
    {
        const auto con = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, con);
        const auto stmt = OCI_StatementCreate(con);
        ASSERT_NE(nullptr, stmt);
        ASSERT_TRUE(OCI_StatementPrepare(stmt, OCI_TEXT("select :i from dual")));
        OCI_Int32 i = 1;
        ASSERT_NE(nullptr, OCI_StatementBindInt32(stmt, OCI_TEXT(":i"), &i, OCI_BDM_IN));
        const auto bnd = OCI_StatementGetBindByName(stmt, OCI_TEXT(":i"));
        ASSERT_NE(nullptr, bnd);

        ASSERT_EQ(0u, OCI_BindGetDataSizeAtPos(bnd, 2));

        auto err = OCI_GetLastError();
        ASSERT_NE(nullptr, err);
        EXPECT_EQ(con, OCI_ErrorGetConnection(err));
        EXPECT_EQ(stmt, OCI_ErrorGetStatement(err));

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(con));
    }

    TEST(TestError, NumberConversionError_CarriesNoConnection)
    {
        const auto con = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, con);
        const auto num = OCI_NumberCreate(GetEnvironment(nullptr));
        ASSERT_NE(nullptr, num);

        ASSERT_FALSE(OCI_NumberFromText(num, OCI_TEXT("abc"), OCI_TEXT("FM999")));

        auto err = OCI_GetLastError();
        ASSERT_NE(nullptr, err);
        EXPECT_EQ(nullptr, OCI_ErrorGetConnection(err));

        ASSERT_TRUE(OCI_NumberFree(num));
        ASSERT_TRUE(OCI_ConnectionFree(con));
    }

    TEST(TestError, LobError_CarriesConnection)
    {
        const auto con = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, con);
        const auto lob = OCI_LobCreate(con, OCI_CLOB);
        ASSERT_NE(nullptr, lob);

        ASSERT_EQ(0u, OCI_LobErase(lob, 1, 0));

        auto err = OCI_GetLastError();
        ASSERT_NE(nullptr, err);
        EXPECT_EQ(con, OCI_ErrorGetConnection(err));

        ASSERT_TRUE(OCI_LobFree(lob));
        ASSERT_TRUE(OCI_ConnectionFree(con));
    }

    /* internal logger hooks (src/log.h) — the logger reads OCILIB_LOG* env
       vars only when its global ref_count reaches 0, so a test must drain the
       refcount first to re-trigger initialization for a single env */

    extern "C" OCI_SYM_LOCAL OCI_Boolean OcilibLogInitialize(void);
    extern "C" OCI_SYM_LOCAL OCI_Boolean OcilibLogCleanup(void);
    extern "C" OCI_SYM_LOCAL void OcilibLogWrite(OCI_LogCategory category, OCI_LogLevel level,
                                               const char* step, const char* function,
                                               const OCI_Char* format, ...);

    /* drains OcilibLogger.ref_count — clamped at 0 internally, so over-calling
       is safe; afterwards OcilibLogInitialize() fully re-reads the env vars */
    static void DrainLogRefCount()
    {
        for (int i = 0; i < 128; i++) OcilibLogCleanup();
    }

    static void SetLogEnvVar(const char* name, const char* value)
    {
    #ifdef _WINDOWS
        _putenv((std::string(name) + "=" + (value ? value : "")).c_str());
    #else
        if (value) setenv(name, value, 1);
        else       unsetenv(name);
    #endif
    }

    static void LogCycle(const char* level, const char* categories, const char* output)
    {
        SetLogEnvVar("OCILIB_LOG", nullptr);
        SetLogEnvVar("OCILIB_LOG_CATEGORIES", nullptr);
        SetLogEnvVar("OCILIB_LOG_OUTPUT", nullptr);
        DrainLogRefCount();

        SetLogEnvVar("OCILIB_LOG", level);
        SetLogEnvVar("OCILIB_LOG_CATEGORIES", categories);
        SetLogEnvVar("OCILIB_LOG_OUTPUT", output);

        ASSERT_TRUE(OcilibLogInitialize());

        OcilibLogWrite(OCI_LOG_CAT_OCI, OCI_LOG_DEBUG, nullptr, __func__, OCI_TEXT("probe"));
        OcilibLogWrite(OCI_LOG_CAT_LIB, OCI_LOG_ERROR, "STP", __func__, OCI_TEXT("probe %d"), 42);
        OcilibLogWrite(OCI_LOG_CAT_MEM, OCI_LOG_INFO, "", __func__, OCI_TEXT("probe"));

        OcilibLogCleanup();   /* ref_count 0 + initialized → fclose + reset */

        SetLogEnvVar("OCILIB_LOG", nullptr);
        SetLogEnvVar("OCILIB_LOG_CATEGORIES", nullptr);
        SetLogEnvVar("OCILIB_LOG_OUTPUT", nullptr);
    }

    TEST(TestError, LogWrite_CoversWritePathAndCleanup)
    {
        /* covers OcilibLogWrite body (log.c 621+: timestamp, prefix, snprintf,
           lock/fputs) and the file-owned teardown arm of OcilibLogCleanup
           (fclose + reset), plus the STDOUT/STDERR/default sink arms and the
           step-prefix formatting that no library call site exercises */

        const std::string tmp = (std::filesystem::temp_directory_path() / "ocilib_test_log.txt").string();

        LogCycle("DEBUG", "LIB, MEM, OCI", tmp.c_str());
        ASSERT_TRUE(std::filesystem::file_size(tmp) > 0);

        LogCycle("DEBUG", "ALL", "STDOUT");
        LogCycle("WARN", "BOGUS_CAT,LIB", "");   /* empty output → stderr default + unknown token */
        LogCycle("NOTALEVEL", "ALL", tmp.c_str()); /* unknown level → early return */

        std::error_code ec;
        std::filesystem::remove(tmp, ec);
    }

    TEST(TestError, ElementError_CarriesConnection)
    {
        /* covers the OCI_IPC_ELEMENT arm of OcilibErrorGetConnection() */

        ExecDML(OCI_TEXT("create or replace type TestErrDateColl as table of date"));

        const auto env = GetEnvironment(nullptr);
        const auto con = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, con);

        const auto typinf = OCI_TypeInfoGet(con, OCI_TEXT("TestErrDateColl"), OCI_TIF_TYPE);
        ASSERT_NE(nullptr, typinf);
        const auto coll = OCI_CollectionCreate(typinf);
        const auto elem = OCI_ElementCreate(typinf);
        const auto date = OCI_DateCreate(env);
        ASSERT_NE(nullptr, coll);
        ASSERT_NE(nullptr, elem);
        ASSERT_NE(nullptr, date);
        ASSERT_TRUE(OCI_ElementSetDate(elem, date));
        ASSERT_TRUE(OCI_CollectionAppend(coll, elem));
        ASSERT_TRUE(OCI_ElementFree(elem));   /* append copies — caller keeps ownership */

        const auto got = OCI_CollectionGetElementByIndex(coll, 0);
        ASSERT_NE(nullptr, got);

        /* DATE element read as int -> OcilibExceptionTypeNotCompatible, source = element */

        ASSERT_EQ(0, OCI_ElementGetInt32(got));

        const auto err = OCI_GetLastError();
        ASSERT_NE(nullptr, err);
        EXPECT_EQ(con, OCI_ErrorGetConnection(err));

        ASSERT_TRUE(OCI_DateFree(date));
        ASSERT_TRUE(OCI_CollectionFree(coll));
        ASSERT_TRUE(OCI_ConnectionFree(con));

        ExecDML(OCI_TEXT("drop type TestErrDateColl"));
    }

    TEST(TestError, LongError_CarriesConnection)
    {
        /* covers the OCI_IPC_LONG arm of OcilibErrorGetConnection() :
           OCI_LongWrite() with a NULL buffer throws with the long as the
           error source */

        const auto env = GetEnvironment(nullptr);
        const auto con = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, con);
        const auto stmt = OCI_StatementCreate(con);
        ASSERT_NE(nullptr, stmt);

        const auto lg = OCI_LongCreate(stmt, OCI_CLONG);
        ASSERT_NE(nullptr, lg);

        ASSERT_EQ(0u, OCI_LongWrite(lg, nullptr, 0));

        const auto err = OCI_GetLastError();
        ASSERT_NE(nullptr, err);
        EXPECT_EQ(con, OCI_ErrorGetConnection(err));

        ASSERT_TRUE(OCI_LongFree(lg));
        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(con));
    }

    static int warning_handler_calls = 0;
    static OCI_ErrorType warning_handler_type = OCI_UNKNOWN;
    static OCI_ErrorCategory warning_handler_category = OCI_UNKNOWN;
    static OCI_ErrorCode warning_handler_code = 0;

    static void warning_handler(void *ctx, OCI_Error* err)
    {
        ++warning_handler_calls;
        warning_handler_type     = OCI_ErrorGetType(err);
        warning_handler_category = OCI_ErrorGetCategory(err);
        warning_handler_code     = OCI_ErrorGetCode(err);
    }

    TEST(TestError, WarningEmission_RespectsEnvironmentSetting)
    {
        ExecDML(OCI_TEXT("drop user TestWarnUser"));
        ExecDML(OCI_TEXT("drop profile TestWarnProfile"));
        ExecDML(OCI_TEXT("create profile TestWarnProfile limit password_life_time 0.00001158 password_grace_time 1"));
        ExecDML(OCI_TEXT("create user TestWarnUser identified by TestWarnUser"));
        ExecDML(OCI_TEXT("grant create session to TestWarnUser"));
        ExecDML(OCI_TEXT("alter user TestWarnUser profile TestWarnProfile"));

        Sleep(2000);

        const auto env = OCI_EnvironmentCreate(warning_handler, nullptr, nullptr, OCI_ENV_DEFAULT);
        ASSERT_NE(nullptr, env);

        auto* auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);
        ASSERT_TRUE(OCI_AuthInfoSetCredentials(auth, OCI_TEXT("TestWarnUser"), OCI_TEXT("TestWarnUser")));

        warning_handler_calls = 0;

        const auto con = OCI_ConnectionCreate(auth, DBS);
        ASSERT_NE(nullptr, con);
        ASSERT_EQ(0, warning_handler_calls);
        ASSERT_EQ(nullptr, OCI_GetLastError());
        ASSERT_TRUE(OCI_ConnectionFree(con));

        ASSERT_TRUE(OCI_EnvironmentEnableWarnings(env, TRUE));

        warning_handler_calls    = 0;
        warning_handler_type     = OCI_UNKNOWN;
        warning_handler_category = OCI_UNKNOWN;
        warning_handler_code     = 0;

        const auto warned_con = OCI_ConnectionCreate(auth, DBS);
        ASSERT_EQ(nullptr, warned_con);
        ASSERT_EQ(1, warning_handler_calls);
        ASSERT_EQ(OCI_ERR_TYPE_WARNING, warning_handler_type);
        ASSERT_EQ(OCI_ERR_CAT_OCI, warning_handler_category);
        ASSERT_TRUE(28098 == warning_handler_code || 28002 == warning_handler_code);

        const auto err = OCI_GetLastError();
        ASSERT_NE(nullptr, err);
        ASSERT_EQ(OCI_ERR_TYPE_WARNING, OCI_ErrorGetType(err));
        ASSERT_EQ(OCI_ERR_CAT_OCI, OCI_ErrorGetCategory(err));
        ASSERT_TRUE(28098 == OCI_ErrorGetCode(err) || 28002 == OCI_ErrorGetCode(err));

        const auto* warningMessage = OCI_ErrorGetMessage(err);
        ASSERT_NE(nullptr, warningMessage);
        ASSERT_EQ(0u, String(warningMessage).find(OCI_TEXT("ORA-")));

        ASSERT_TRUE(OCI_AuthInfoFree(auth));
        ASSERT_TRUE(OCI_EnvironmentFree(env));

        ExecDML(OCI_TEXT("drop user TestWarnUser"));
        ExecDML(OCI_TEXT("drop profile TestWarnProfile"));
    }

    static int handler_calls = 0;
    static void error_handler(void *ctx, OCI_Error*) { ++handler_calls; }

    TEST(TestError, Handler_InvokedOnError)
    {
        /* covers OcilibExceptionCallHandler - the app error-handler arm */

        const auto env = OCI_EnvironmentCreate(nullptr, nullptr, nullptr, OCI_ENV_DEFAULT);
        ASSERT_NE(nullptr, env);
        ASSERT_TRUE(OCI_EnvironmentSetErrorHandler(env, error_handler, nullptr));
        auto* auth = CreateAuthInfo(env);
        ASSERT_NE(nullptr, auth);
        const auto conn = OCI_ConnectionCreate(auth, DBS);
        ASSERT_NE(nullptr, conn);
        ASSERT_TRUE(OCI_AuthInfoFree(auth));
        const auto stmt = OCI_StatementCreate(conn);
        handler_calls = 0;

        OCI_StatementExecute(stmt, OCI_TEXT("select * from table_that_does_not_exist_xyz"));

        ASSERT_GT(handler_calls, 0);

        OCI_StatementFree(stmt);
        ASSERT_TRUE(OCI_ConnectionFree(conn));
        ASSERT_TRUE(OCI_EnvironmentFree(env));
    }

    struct HandlerContext
    {
        int calls = 0;
        OCI_Error* last = nullptr;
    };

    static void context_error_handler(void* ctx, OCI_Error* err)
    {
        auto* hc = static_cast<HandlerContext*>(ctx);
        ++hc->calls;
        hc->last = err;
    }

    static void RaiseStatementError(OCI_Environment* env)
    {
        auto* auth = CreateAuthInfo(env);
        ASSERT_NE(nullptr, auth);
        const auto conn = OCI_ConnectionCreate(auth, DBS);
        ASSERT_NE(nullptr, conn);
        ASSERT_TRUE(OCI_AuthInfoFree(auth));
        const auto stmt = OCI_StatementCreate(conn);
        ASSERT_NE(nullptr, stmt);

        OCI_StatementExecute(stmt, OCI_TEXT("select * from table_that_does_not_exist_xyz"));

        OCI_StatementFree(stmt);
        ASSERT_TRUE(OCI_ConnectionFree(conn));
    }

    TEST(TestError, Handler_ReceivesContextFromEnvironmentCreate)
    {
        HandlerContext hc;

        const auto env = OCI_EnvironmentCreate(context_error_handler, &hc, nullptr, OCI_ENV_DEFAULT);
        ASSERT_NE(nullptr, env);

        RaiseStatementError(env);

        ASSERT_GT(hc.calls, 0);
        ASSERT_NE(nullptr, hc.last);
        ASSERT_TRUE(OCI_EnvironmentFree(env));
    }

    TEST(TestError, Handler_ReceivesContextFromSetErrorHandler)
    {
        HandlerContext first;
        HandlerContext second;

        const auto env = OCI_EnvironmentCreate(context_error_handler, &first, nullptr, OCI_ENV_DEFAULT);
        ASSERT_NE(nullptr, env);
        ASSERT_TRUE(OCI_EnvironmentSetErrorHandler(env, context_error_handler, &second));

        RaiseStatementError(env);

        ASSERT_EQ(0, first.calls);
        ASSERT_GT(second.calls, 0);
        ASSERT_TRUE(OCI_EnvironmentFree(env));
    }


    class TestErrorNullArgs : public ::testing::TestWithParam<NullArgCase> {};

    TEST_P(TestErrorNullArgs, CalledWithNullHandle_ReturnsFailure)
    {
        RunNullArgCase(GetParam());
    }

    INSTANTIATE_TEST_CASE_P(NullArgs, TestErrorNullArgs,
        ::testing::ValuesIn(NullArgCases
        {
            { "ErrorGetCategory", [] { return OCI_UNKNOWN == OCI_ErrorGetCategory(nullptr); }, NoNullPointerError }, // error.c
            { "ErrorGetCode", [] { return 0 == OCI_ErrorGetCode(nullptr); }, NoNullPointerError }, // error.c
            { "ErrorGetConnection", [] { return nullptr == OCI_ErrorGetConnection(nullptr); }, NoNullPointerError }, // error.c
            { "ErrorGetLocation", [] { return nullptr == OCI_ErrorGetLocation(nullptr); }, NoNullPointerError }, // error.c
            { "ErrorGetRow", [] { return -1 == OCI_ErrorGetRow(nullptr); }, NoNullPointerError }, // error.c
            { "ErrorGetStatement", [] { return nullptr == OCI_ErrorGetStatement(nullptr); }, NoNullPointerError }, // error.c
            { "ErrorGetString", [] { return nullptr == OCI_ErrorGetString(nullptr); }, NoNullPointerError }, // error.c
            { "ErrorGetType", [] { return OCI_UNKNOWN == OCI_ErrorGetType(nullptr); }, NoNullPointerError }, // error.c
        }));

}
