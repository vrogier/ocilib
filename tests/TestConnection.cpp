#include "ocilib_tests.h"
#include <thread>

#include "NullArgs.h"

namespace TestCApi
{

    static Context context;

    static inline void AddError(void *ctx, OCI_Error* err)
    {
        context.Errs.emplace_back(Error{ OCI_ErrorGetCode(err), OCI_ErrorGetCategory(err) });
    }

    TEST(TestConnection, CreateWithValidCredentials_ReturnsConnection)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);

        ASSERT_NE(nullptr, conn);

        ASSERT_TRUE(OCI_ConnectionFree(conn));

    }

    TEST(TestConnection, CreateWithInvalidUser_FailsWithOra1017)
    {
        Guard guard(context.Lock);
        context.Errs.clear();

        auto env = GetEnvironment(AddError);

        ASSERT_NE(nullptr, env);

        auto* auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);
        ASSERT_TRUE(OCI_AuthInfoSetCredentials(auth, OCI_TEXT("no_such_user_42"), PWD));

        const auto conn = OCI_ConnectionCreate(auth, DBS);

        ASSERT_EQ(nullptr, conn);

        ASSERT_EQ(1, context.Errs.size());
         ASSERT_EQ(1017, context.Errs[0].Code);
        ASSERT_EQ(OCI_ERR_CAT_OCI, context.Errs[0].Category);

        ASSERT_FALSE(OCI_ConnectionFree(conn));

        OCI_AuthInfoFree(auth);

    }

    TEST(TestConnection, CreateWithInvalidPassword_FailsWithOra1017)
    {
        Guard guard(context.Lock);
        context.Errs.clear();

        auto env = GetEnvironment(AddError);

        ASSERT_NE(nullptr, env);

        auto* auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);
        ASSERT_TRUE(OCI_AuthInfoSetCredentials(auth, USR, PWD_WRONG));

        const auto conn = OCI_ConnectionCreate(auth, DBS);
        ASSERT_EQ(nullptr, conn);

        ASSERT_EQ(1, context.Errs.size());
        ASSERT_EQ(1017, context.Errs[0].Code);
        ASSERT_EQ(OCI_ERR_CAT_OCI, context.Errs[0].Category);

        ASSERT_FALSE(OCI_ConnectionFree(conn));

        OCI_AuthInfoFree(auth);

    }

    TEST(TestConnection, BreakDuringLongStatement_AbortsWithOra1013)
    {
        Guard guard(context.Lock);
        context.Errs.clear();

        auto env = GetEnvironment(AddError);

        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, conn);

        const auto stmt = OCI_StatementCreate(conn);
        ASSERT_NE(nullptr, stmt);

        bool threadResult = true;

        std::thread thrd([&threadResult, stmt]()
            {
                threadResult = OCI_StatementExecute(stmt, OCI_TEXT("begin dbms_lock.sleep(10); end;"));
            });

        Sleep(1000);
        ASSERT_TRUE(OCI_ConnectionBreak(conn));

        thrd.join();

        ASSERT_FALSE(threadResult);

        ASSERT_EQ(1, context.Errs.size());
        ASSERT_EQ(1013, context.Errs[0].Code);
        ASSERT_EQ(OCI_ERR_CAT_OCI, context.Errs[0].Category);

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

    }

    TEST(TestConnection, SetThenGetTraceModule_RoundTripsValue)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto con = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, con);

        const OCI_Char* module = OCI_TEXT("CApiCovModule");
        ASSERT_TRUE(OCI_ConnectionSetTrace(con, OCI_TRC_MODULE, module));
        const OCI_Char* value = OCI_ConnectionGetTrace(con, OCI_TRC_MODULE);
        ASSERT_NE(nullptr, value);
        ASSERT_EQ(String(module), String(value));

        ASSERT_TRUE(OCI_ConnectionFree(con));

    }

    TEST(TestConnection, ConnectionGettersAndSetters_ReturnConfiguredValues)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto con = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, con);

        ASSERT_EQ(env, OCI_HandleGetEnvironment(con));

        ASSERT_TRUE(OCI_ConnectionIsAlive(con));
        ASSERT_NE(nullptr, OCI_ConnectionGetConnectionString(con));
        ASSERT_NE(nullptr, OCI_ConnectionGetUserName(con));
        ASSERT_EQ(OCI_SESSION_DEFAULT, OCI_ConnectionGetSessionMode(con));
        ASSERT_NE(nullptr, OCI_ConnectionGetDatabaseName(con));
        ASSERT_NE(nullptr, OCI_ConnectionGetInstanceName(con));
        ASSERT_NE(nullptr, OCI_ConnectionGetServiceName(con));
        ASSERT_NE(nullptr, OCI_ConnectionGetServerName(con));
        (void) OCI_ConnectionGetDomainName(con);

        /* server-handle attributes are returned as MBCS buffers even in wide
           mode (Oracle client defect, verified live on client 23.x): misdecoded
           content would surface as non-ASCII garbage — every character of these
           values must be printable ASCII */

        for (const OCI_Char* v : { OCI_ConnectionGetDatabaseName(con), OCI_ConnectionGetInstanceName(con),
                                   OCI_ConnectionGetServiceName(con), OCI_ConnectionGetServerName(con) })
        {
            for (; *v; v++)
            {
                ASSERT_TRUE(*v >= 32 && *v < 127);
            }
        }

        ASSERT_TRUE(OCI_ConnectionSetAutoCommit(con, FALSE));
        ASSERT_FALSE(OCI_ConnectionGetAutoCommit(con));

        ASSERT_TRUE(OCI_ConnectionSetStatementCacheSize(con, 42));
        ASSERT_EQ(42u, OCI_ConnectionGetStatementCacheSize(con));

        ASSERT_TRUE(OCI_ConnectionSetDefaultLobPrefetchSize(con, 4096));
        ASSERT_EQ(4096u, OCI_ConnectionGetDefaultLobPrefetchSize(con));

        ASSERT_GE(OCI_ConnectionGetMaxCursors(con), 0u);

        ASSERT_TRUE(OCI_ConnectionFree(con));

    }

    TEST(TestConnection, CommitAndRollbackAroundDml_Succeed)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto con = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, con);

        ASSERT_TRUE(OCI_ConnectionImmediate(con, OCI_TEXT("create table TestConnT (id int)")));
        ASSERT_TRUE(OCI_ConnectionImmediate(con, OCI_TEXT("insert into TestConnT values (1)")));
        ASSERT_TRUE(OCI_ConnectionRollback(con));
        ASSERT_TRUE(OCI_ConnectionCommit(con));
        ASSERT_TRUE(OCI_ConnectionImmediate(con, OCI_TEXT("drop table TestConnT")));

        ASSERT_TRUE(OCI_ConnectionFree(con));

    }

    TEST(TestConnection, ServerVersionGetters_ReturnValidValues)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto con = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, con);

        const auto major = OCI_ConnectionGetServerMajorVersion(con);
        ASSERT_GT(major, 0u);
        const auto minor = OCI_ConnectionGetServerMinorVersion(con);
        ASSERT_GE(minor, 0u);
        const auto rev = OCI_ConnectionGetServerRevisionVersion(con);
        ASSERT_GE(rev, 0u);

        ASSERT_NE(nullptr, OCI_ConnectionGetServerVersionString(con));
        ASSERT_NE(OCI_UNKNOWN, OCI_ConnectionGetVersion(con));
        ASSERT_NE(nullptr, OCI_ConnectionGetServerName(con));

        ASSERT_TRUE(OCI_ConnectionFree(con));

    }

    TEST(TestConnection, EnableServerOutputThenPutLine_CapturesOutput)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto con = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, con);

        ASSERT_TRUE(OCI_ConnectionEnableServerOutput(con, 32000, 5, 255));
        ASSERT_TRUE(OCI_ConnectionImmediate(con, OCI_TEXT("begin dbms_output.put_line('hello'); end;")));
        ASSERT_NE(nullptr, OCI_ConnectionGetServerOutput(con));
        ASSERT_TRUE(OCI_ConnectionDisableServerOutput(con));

        ASSERT_TRUE(OCI_ConnectionFree(con));

    }

    TEST(TestConnection, PingOnLiveConnection_ReturnsTrue)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto con = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, con);

        ASSERT_TRUE(OCI_ConnectionPing(con));

        ASSERT_TRUE(OCI_ConnectionFree(con));

    }

    TEST(TestConnection, SetThenGetSendTimeout_RoundTripsValue)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto con = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, con);

        ASSERT_TRUE(OCI_ConnectionSetTimeout(con, OCI_NTO_SEND, 60));
        ASSERT_EQ(60u, OCI_ConnectionGetTimeout(con, OCI_NTO_SEND));

        ASSERT_TRUE(OCI_ConnectionFree(con));

    }

    static void TestConnSubHandler(void *ctx, OCI_Event* event)
    {
        (void) event;
    }

    static OCI_FailoverCode TestConnTAFHandler(void *ctx, OCI_Connection* con, OCI_FailoverType type, OCI_FailoverEvent event)
    {
        (void) con; (void) type; (void) event;
        return OCI_FOC_OK;
    }

    struct TraceCase
    {
        OCI_TraceType type;
        const OCI_Char*  value;
    };

    class TestConnectionTrace : public ::testing::TestWithParam<TraceCase>
    {
    protected:

        void SetUp() override
        {
            const auto env = GetEnvironment(nullptr);
            ASSERT_NE(nullptr, env);

            con = OCI_ConnectionCreate(GetAuthInfo(), DBS);
            ASSERT_NE(nullptr, con);
        }

        void TearDown() override
        {
            OCI_ConnectionFree(con);
        }

        OCI_Connection* con{ nullptr };
    };

    TEST_P(TestConnectionTrace, SetThenGetTraceForEachType_RoundTripsValue)
    {
        ASSERT_TRUE(OCI_ConnectionSetTrace(con, GetParam().type, GetParam().value));
        ASSERT_EQ(String(GetParam().value), String(OCI_ConnectionGetTrace(con, GetParam().type)));
    }

    INSTANTIATE_TEST_CASE_P(TraceTypes, TestConnectionTrace,
        ::testing::Values(
            TraceCase{ OCI_TRC_IDENTITY,  OCI_TEXT("identifier") },
            TraceCase{ OCI_TRC_MODULE,    OCI_TEXT("module") },
            TraceCase{ OCI_TRC_ACTION,    OCI_TEXT("action") },
            TraceCase{ OCI_TRC_DETAIL,    OCI_TEXT("info") },
            TraceCase{ OCI_TRC_OPERATION, OCI_TEXT("operation") }));

    TEST(TestConnection, DatabaseChangePassword_ChangesThenRestoresPassword)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);
        ASSERT_TRUE(OCI_AuthInfoSetCredentials(auth, USR, PWD));

        /* OcilibDatabaseChangePassword() performs an OCI_AUTH logon that
           changes the password (OCIPasswordChange) instead of OCISessionBegin */
        ASSERT_TRUE(OCI_DatabaseChangePassword(auth, DBS, OCI_TEXT("OcilibCovPwd1")));

        /* restore the original password, logging on with the new one */
        ASSERT_TRUE(OCI_AuthInfoSetCredentials(auth, USR, OCI_TEXT("OcilibCovPwd1")));
        ASSERT_TRUE(OCI_DatabaseChangePassword(auth, DBS, PWD));

        ASSERT_TRUE(OCI_AuthInfoFree(auth));
    }

    TEST(TestConnection, DatabaseChangePassword_WithoutCredentials_Fails)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);

        ASSERT_FALSE(OCI_DatabaseChangePassword(auth, DBS, OCI_TEXT("x")));

        auto err = OCI_GetLastError();
        ASSERT_NE(nullptr, err);
        ASSERT_EQ(OCI_ERR_NULL_POINTER, OCI_ErrorGetCode(err));

        ASSERT_TRUE(OCI_AuthInfoFree(auth));
    }

    TEST(TestConnection, SetPasswordWhileLogged_ChangesThenRestoresPassword)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto con = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, con);

        /* logged connection -> plain OCIPasswordChange */
        ASSERT_TRUE(OCI_ConnectionChangePassword(con, OCI_TEXT("OcilibCovPwd2")));
        ASSERT_TRUE(OCI_ConnectionChangePassword(con, PWD));

        ASSERT_TRUE(OCI_ConnectionFree(con));
    }


    TEST(TestConnection, EnableServerOutputWithExtremeSizes_CapturesOutput)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto con = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, con);

        /* bufsize = 0 binds a NULL (unlimited buffer) and lnsize above the
           maximum gets clamped */
        ASSERT_TRUE(OCI_ConnectionEnableServerOutput(con, 0, 5, 40000));
        ASSERT_TRUE(OCI_ConnectionImmediate(con, OCI_TEXT("begin dbms_output.put_line('hello'); end;")));
        ASSERT_NE(nullptr, OCI_ConnectionGetServerOutput(con));
        ASSERT_TRUE(OCI_ConnectionDisableServerOutput(con));

        ASSERT_TRUE(OCI_ConnectionFree(con));
    }

    TEST(TestConnection, CreateWithNullCredentials_DoesNotCrash)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        /* empty auth selects OCI_CRED_EXT (OS authentication). It fails
           on databases without an OPS$ account, which still exercises the path */
        auto* auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);

        const auto con = OCI_ConnectionCreate(auth, DBS);
        if (con)
        {
            ASSERT_TRUE(OCI_ConnectionFree(con));
        }

        ASSERT_TRUE(OCI_AuthInfoFree(auth));
    }


    TEST(TestConnection, FreeConnectionWithSubscription_DetachesSubscription)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto con = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, con);

        const auto sub = OCI_SubscriptionCreate(con, OCI_TEXT("TestConnSub"), OCI_CNT_ALL, TestConnSubHandler, nullptr, OCI_SRM_DEFAULT, 0);
        ASSERT_NE(nullptr, sub);

        /* freeing the connection first detaches the subscription, which keeps
           the connection credentials needed by OCI_SubscriptionFree() */
        ASSERT_TRUE(OCI_ConnectionFree(con));

        ASSERT_TRUE(OCI_SubscriptionFree(sub));
    }

    TEST(TestConnection, SetTAFHandlerOnNonTafService_MatchesCapability)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto con = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, con);

        const auto capable = OCI_ConnectionIsTAFCapable(con);

        /* on a non TAF-enabled service the call is rejected */
        ASSERT_EQ(capable, OCI_ConnectionSetTAFHandler(con, TestConnTAFHandler, nullptr));

        ASSERT_TRUE(OCI_ConnectionFree(con));
    }

    TEST(TestConnection, PoolGetConnectionWithMatchingTag_ReusesTaggedSession)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto pool = OCI_PoolCreate(GetAuthInfo(), DBS, OCI_POOL_SESSION, 0, 3, 1);
        ASSERT_NE(nullptr, pool);

        /* tag a pooled session so the next get with the same tag finds it */
        const auto con1 = OCI_PoolGetConnection(pool, OCI_TEXT("covtag"), nullptr);
        ASSERT_NE(nullptr, con1);
        ASSERT_TRUE(OCI_ConnectionSetSessionTag(con1, OCI_TEXT("covtag")));
        ASSERT_TRUE(OCI_ConnectionSetAutoCommit(con1, TRUE));
        ASSERT_TRUE(OCI_ConnectionFree(con1));

        /* session returned with a matching tag -> OcilibConnectionSetSessionTag */
        const auto con2 = OCI_PoolGetConnection(pool, OCI_TEXT("covtag"), nullptr);
        ASSERT_NE(nullptr, con2);
        ASSERT_TRUE(OCI_ConnectionFree(con2));

        ASSERT_TRUE(OCI_PoolFree(pool));
    }

    /* --- public-API coverage of the dropped OcilibCon* / OcilibParseVersionString
       internals: OCI_ConnectionGetServerMajorVersion / Minor / Revision and
       OCI_ConnectionChangePassword exercise the version-string parse + password-change
       arms the dropped tests used --- */

    TEST(TestConnection, GetServerVersionComponents_ReturnsPlausibleValues)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, conn);

        /* OcilibCon* version internals via public getters
           (OcilibConnectionGetServer* + OcilibParseVersionString arms) */
        const auto major = OCI_ConnectionGetServerMajorVersion(conn);
        const auto minor = OCI_ConnectionGetServerMinorVersion(conn);
        const auto rev   = OCI_ConnectionGetServerRevisionVersion(conn);

        ASSERT_GE(major, 8u);
        ASSERT_LE(major, 99u);
        ASSERT_GE(minor, 0u);
        ASSERT_LE(minor, 99u);
        ASSERT_GE(rev, 0u);
        ASSERT_LE(rev, 99u);

        ASSERT_TRUE(OCI_ConnectionFree(conn));
    }

    TEST(TestConnection, SetPasswordToCurrentValue_Succeeds)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, conn);

        /* OcilibConnectionChangePassword / OcilibPasswordChange arms via public
           password API on a logged connection. Setting the password to its
           current value exercises the OCI call without mutating server state
           (a real change would break every other test's connect) */
        ASSERT_TRUE(OCI_ConnectionChangePassword(conn, PWD));

        ASSERT_TRUE(OCI_ConnectionFree(conn));
    }







    TEST(TestConnection, Connect_InvalidCredentials_ReturnsNullAndRaisesError)
    {
        const auto env = GetEnvironment(nullptr);

        auto auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);
        ASSERT_TRUE(OCI_AuthInfoSetCredentials(auth, USR, PWD_WRONG));

        ASSERT_EQ(nullptr, OCI_ConnectionCreate(auth, DBS));

        const auto err = OCI_GetLastError();
        ASSERT_NE(nullptr, err);
        ASSERT_NE(0, OCI_ErrorGetCode(err));

        OCI_AuthInfoFree(auth);
    }

    TEST(TestConnection, Lifetime_TransientChildCycles_StatsBounded)
    {
        /* C1-class guard: repeated create->use->destroy of transient children
           on one long-lived Connection must not grow env handle/object stats.
           20 warm-up cycles (caches may legitimately retain), then measured. */

        const auto env = GetEnvironment(nullptr);
        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, conn);

        auto cycle = [&]
        {
            const auto stmt = OCI_StatementCreate(conn);
            EXPECT_NE(nullptr, stmt);
            EXPECT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("select 1 as v, 'x' as s from dual")));
            const auto rs = OCI_StatementGetResultset(stmt);
            EXPECT_NE(nullptr, rs);
            EXPECT_TRUE(OCI_ResultsetFetchNext(rs));
            EXPECT_TRUE(OCI_StatementFree(stmt));
        };

        for (int i = 0; i < 20; i++) cycle();

        const auto bytes   = OCI_EnvironmentGetStats(env, OCI_UST_BYTES);
        const auto handles = OCI_EnvironmentGetStats(env, OCI_UST_HANDLES);
        const auto objs    = OCI_EnvironmentGetStats(env, OCI_UST_OBJECTS);

        for (int i = 0; i < 50; i++) cycle();

        ASSERT_EQ(handles, OCI_EnvironmentGetStats(env, OCI_UST_HANDLES));
        ASSERT_EQ(objs,    OCI_EnvironmentGetStats(env, OCI_UST_OBJECTS));
        /* bytes may legitimately grow a little via caching but must be bounded */
        ASSERT_LE(OCI_EnvironmentGetStats(env, OCI_UST_BYTES), bytes + 64 * 1024);

        ASSERT_TRUE(OCI_ConnectionFree(conn));
    }


    TEST(TestConnection, Ping_PreClient10_2_NoOpSuccess)
    {
        /* OCIPing needs a 10.2+ client; below that OcilibConnectionPing is a
           silent no-op returning TRUE (does not actually probe the server) */

        const auto env = GetSpecificEnvironment(nullptr, OCI_10_1);
        ASSERT_NE(nullptr, env);
        auto* auth = CreateAuthInfo(env);
        ASSERT_NE(nullptr, auth);
        const auto conn = OCI_ConnectionCreate(auth, DBS);
        ASSERT_NE(nullptr, conn);
        ASSERT_TRUE(OCI_AuthInfoFree(auth));

        ASSERT_EQ(TRUE, OCI_ConnectionPing(conn));

        ASSERT_TRUE(OCI_ConnectionFree(conn));
        ASSERT_TRUE(OCI_EnvironmentFree(env));
    }


    TEST(TestConnection, GetServerVersion_PreClient18_1_UsesFallback)
    {
        /* <18.1 clients lack OCIServerRelease2 -> OCIServerVersion fallback */

        const auto env = GetSpecificEnvironment(nullptr, OCI_12_1);
        ASSERT_NE(nullptr, env);
        auto* auth = CreateAuthInfo(env);
        ASSERT_NE(nullptr, auth);
        const auto conn = OCI_ConnectionCreate(auth, DBS);
        ASSERT_NE(nullptr, conn);
        ASSERT_TRUE(OCI_AuthInfoFree(auth));

        ASSERT_NE(nullptr, OCI_ConnectionGetServerVersionString(conn));
        ASSERT_NE(0u, OCI_ConnectionGetVersion(conn));

        ASSERT_TRUE(OCI_ConnectionFree(conn));
        ASSERT_TRUE(OCI_EnvironmentFree(env));
    }

    TEST(TestConnection, IsTAFCapable_PreClient10_2_ReturnsFalse)
    {
        /* OCI_ATTR_TAF_ENABLED needs a 10.2+ client -> silently FALSE below */

        const auto env = GetSpecificEnvironment(nullptr, OCI_10_1);
        ASSERT_NE(nullptr, env);
        auto* auth = CreateAuthInfo(env);
        ASSERT_NE(nullptr, auth);
        const auto conn = OCI_ConnectionCreate(auth, DBS);
        ASSERT_NE(nullptr, conn);
        ASSERT_TRUE(OCI_AuthInfoFree(auth));

        ASSERT_EQ(FALSE, OCI_ConnectionIsTAFCapable(conn));

        ASSERT_TRUE(OCI_ConnectionFree(conn));
        ASSERT_TRUE(OCI_EnvironmentFree(env));
    }


    class TestConnectionNullArgs : public ::testing::TestWithParam<NullArgCase> {};

    TEST_P(TestConnectionNullArgs, CalledWithNullHandle_ReturnsFailure)
    {
        RunNullArgCase(GetParam());
    }

    INSTANTIATE_TEST_CASE_P(NullArgs, TestConnectionNullArgs,
        ::testing::ValuesIn(NullArgCases
        {
            { "ConnectionBreak", [] { return !OCI_ConnectionBreak(nullptr); } },
            { "ConnectionCommit", [] { return !OCI_ConnectionCommit(nullptr); } },
            { "ConnectionFree", [] { return !OCI_ConnectionFree(nullptr); } },
            { "ConnectionGetAutoCommit", [] { return !OCI_ConnectionGetAutoCommit(nullptr); } },
            { "ConnectionGetDatabaseName", [] { return nullptr == OCI_ConnectionGetDatabaseName(nullptr); } },
            { "ConnectionGetConnectionString", [] { return nullptr == OCI_ConnectionGetConnectionString(nullptr); } },
            { "ConnectionGetDefaultLobPrefetchSize", [] { return 0 == OCI_ConnectionGetDefaultLobPrefetchSize(nullptr); } },
            { "ConnectionGetDomainName", [] { return nullptr == OCI_ConnectionGetDomainName(nullptr); } },
            { "ConnectionGetInstanceName", [] { return nullptr == OCI_ConnectionGetInstanceName(nullptr); } },
            { "ConnectionGetInstanceStartTime", [] { return nullptr == OCI_ConnectionGetInstanceStartTime(nullptr); } },
            { "ConnectionGetMaxCursors", [] { return 0 == OCI_ConnectionGetMaxCursors(nullptr); } },
            { "ConnectionGetServerMajorVersion", [] { return OCI_UNKNOWN == OCI_ConnectionGetServerMajorVersion(nullptr); } },
            { "ConnectionGetServerMinorVersion", [] { return OCI_UNKNOWN == OCI_ConnectionGetServerMinorVersion(nullptr); } },
            { "ConnectionGetServerName", [] { return nullptr == OCI_ConnectionGetServerName(nullptr); } },
            { "ConnectionGetServerRevisionVersion", [] { return OCI_UNKNOWN == OCI_ConnectionGetServerRevisionVersion(nullptr); } },
            { "ConnectionGetServiceName", [] { return nullptr == OCI_ConnectionGetServiceName(nullptr); } },
            { "ConnectionGetSessionMode", [] { return OCI_UNKNOWN == OCI_ConnectionGetSessionMode(nullptr); } },
            { "ConnectionGetSessionTag", [] { return nullptr == OCI_ConnectionGetSessionTag(nullptr); } },
            { "ConnectionGetStatementCacheSize", [] { return 0 == OCI_ConnectionGetStatementCacheSize(nullptr); } },
            { "ConnectionGetTimeout", [] { return 0 == OCI_ConnectionGetTimeout(nullptr, 1); } },
            { "ConnectionGetTrace", [] { return nullptr == OCI_ConnectionGetTrace(nullptr, 1); } },
            { "ConnectionGetTransaction", [] { return nullptr == OCI_ConnectionGetTransaction(nullptr); } },
            { "ConnectionGetUserName", [] { return nullptr == OCI_ConnectionGetUserName(nullptr); } },
            { "ConnectionGetVersion", [] { return OCI_UNKNOWN == OCI_ConnectionGetVersion(nullptr); } },
            { "ConnectionGetServerVersionString", [] { return nullptr == OCI_ConnectionGetServerVersionString(nullptr); } },
            { "ConnectionIsAlive", [] { return !OCI_ConnectionIsAlive(nullptr); } },
            { "ConnectionIsTAFCapable", [] { return !OCI_ConnectionIsTAFCapable(nullptr); } },
            { "ConnectionPing", [] { return !OCI_ConnectionPing(nullptr); } },
            { "ConnectionRollback", [] { return !OCI_ConnectionRollback(nullptr); } },
            { "ConnectionDisableServerOutput", [] { return !OCI_ConnectionDisableServerOutput(nullptr); } },
            { "ConnectionEnableServerOutput", [] { return !OCI_ConnectionEnableServerOutput(nullptr, 1, 1, 1); } },
            { "ConnectionGetServerOutput", [] { return nullptr == OCI_ConnectionGetServerOutput(nullptr); } },
            { "ConnectionSetAutoCommit", [] { return !OCI_ConnectionSetAutoCommit(nullptr, FALSE); } },
            { "ConnectionSetDefaultLobPrefetchSize", [] { return !OCI_ConnectionSetDefaultLobPrefetchSize(nullptr, 1); } },
            { "ConnectionChangePassword", [] { return !OCI_ConnectionChangePassword(nullptr, OCI_TEXT("x")); } },
            { "ConnectionSetSessionTag", [] { return !OCI_ConnectionSetSessionTag(nullptr, OCI_TEXT("x")); } },
            { "ConnectionSetStatementCacheSize", [] { return !OCI_ConnectionSetStatementCacheSize(nullptr, 1); } },
            { "ConnectionSetTAFHandler", [] { return !OCI_ConnectionSetTAFHandler(nullptr, nullptr, nullptr); } },
            { "ConnectionSetTimeout", [] { return !OCI_ConnectionSetTimeout(nullptr, 1, 1); } },
            { "ConnectionSetTrace", [] { return !OCI_ConnectionSetTrace(nullptr, 1, OCI_TEXT("x")); } },
            { "ConnectionSetTransaction", [] { return !OCI_ConnectionSetTransaction(nullptr, nullptr); } },
            { "StatementCreate", [] { return nullptr == OCI_StatementCreate(nullptr); } },
        }));

}
