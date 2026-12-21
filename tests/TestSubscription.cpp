#include "ocilib_tests.h"
#include "TestFeatures.h"
#include "NullArgs.h"

namespace TestCApi
{
    static void OnSubscriptionEvent(void *ctx, OCI_Event* event)
    {
        (void) event;
    }

#ifdef OCI_CHARSET_MBCS

    TEST(TestSubscription, RegisterSubscriptionInSecureMode_Subscribes)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_SECURE_NOTIFICATION);
        ExecDML(OCI_TEXT("drop table TestRegisterSecureMode"));
        ExecDML(OCI_TEXT("create table TestRegisterSecureMode(id number)"));

        /* dedicated env: OCI_SECURE_NOTIFICATION registrations reject the
           callback address/port attrs that the shared env sets from
           OCILIB_TEST_SUBSCR_ADDR (ORA-24912) */
        const auto env = GetSpecificEnvironment(nullptr, OCI_UNKNOWN, OCI_ENV_DEFAULT | OCI_ENV_THREADED | OCI_ENV_EVENTS);
        ASSERT_NE(nullptr, env);

        auto* auth = CreateAuthInfo(env);
        ASSERT_NE(nullptr, auth);
        const auto conn = OCI_ConnectionCreate(auth, DBS);
        ASSERT_NE(nullptr, conn);
        ASSERT_TRUE(OCI_AuthInfoFree(auth));

        const auto stmt = OCI_StatementCreate(conn);
        ASSERT_NE(nullptr, stmt);

        const auto sub = OCI_SubscriptionCreate(conn, OCI_TEXT("TestRegisterSecureModeId"), OCI_CNT_ALL, OnSubscriptionEvent, nullptr, OCI_SRM_SECURE_NOTIFICATION, 120);
        ASSERT_NE(nullptr, sub);
    
        ASSERT_EQ(String(OCI_TEXT("TestRegisterSecureModeId")), String(OCI_SubscriptionGetName(sub)));
        ASSERT_EQ(conn, OCI_SubscriptionGetConnection(sub));
        ASSERT_EQ(120u, OCI_SubscriptionGetTimeout(sub));

        ASSERT_TRUE(OCI_StatementPrepare(stmt, OCI_TEXT("select * from TestRegisterSecureMode")));
        ASSERT_TRUE(OCI_SubscriptionAddStatement(sub, stmt));

        ASSERT_TRUE(OCI_SubscriptionFree(sub));
        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(conn));
        ASSERT_TRUE(OCI_EnvironmentFree(env));

        ExecDML(OCI_TEXT("drop table TestRegisterSecureMode"));
    }

#endif

    class TestSubscriptionNullArgs : public ::testing::TestWithParam<NullArgCase> {};

    TEST_P(TestSubscriptionNullArgs, CalledWithNullHandle_ReturnsFailure)
    {
        RunNullArgCase(GetParam());
    }

    INSTANTIATE_TEST_CASE_P(NullArgs, TestSubscriptionNullArgs,
        ::testing::ValuesIn(NullArgCases
        {
            { "SubscriptionAddStatement", [] { return !OCI_SubscriptionAddStatement(nullptr, nullptr); } },
            { "SubscriptionGetConnection", [] { return nullptr == OCI_SubscriptionGetConnection(nullptr); } },
            { "SubscriptionGetName", [] { return nullptr == OCI_SubscriptionGetName(nullptr); } },
            { "SubscriptionGetTimeout", [] { return 0 == OCI_SubscriptionGetTimeout(nullptr); } },
            { "SubscriptionCreate", [] { return nullptr == OCI_SubscriptionCreate(nullptr, OCI_TEXT("x"), 1, nullptr, nullptr, 1, 1); } },
            { "SubscriptionFree", [] { return !OCI_SubscriptionFree(nullptr); } },
        }));

    /* OCI_SRM_SECURE_NOTIFICATION requires client and server >= 19.4 —
       verify the OCI_ERR_NOT_AVAILABLE contract on unsupported versions
       (runs on both charsets: the gate fires before any OCI call) */

    TEST(TestSubscription, RegisterSecureMode_EmulatedClient_NotAvailable)
    {
        const auto env = GetSpecificEnvironment(nullptr, OCI_12_1,
            OCI_ENV_DEFAULT | OCI_ENV_THREADED | OCI_ENV_EVENTS);
        ASSERT_NE(nullptr, env);
        auto* auth = CreateAuthInfo(env);
        ASSERT_NE(nullptr, auth);
        const auto conn = OCI_ConnectionCreate(auth, DBS);
        ASSERT_NE(nullptr, conn);
        ASSERT_TRUE(OCI_AuthInfoFree(auth));

        ASSERT_EQ(nullptr, OCI_SubscriptionCreate(conn, OCI_TEXT("TestSecureSubNotAvail"),
            OCI_CNT_ALL, OnSubscriptionEvent, nullptr, OCI_SRM_SECURE_NOTIFICATION, 0));

        const auto err = OCI_GetLastError();
        ASSERT_NE(nullptr, err);
        EXPECT_EQ(OCI_ERR_NOT_AVAILABLE, OCI_ErrorGetCode(err));

        ASSERT_TRUE(OCI_ConnectionFree(conn));
        ASSERT_TRUE(OCI_EnvironmentFree(env));
    }

    TEST(TestSubscription, RegisterSecureMode_RealServer_NotAvailable)
    {
        SKIP_IF_FEATURE_SUPPORTED(OCI_FEATURE_SECURE_NOTIFICATION);

        const auto env = GetSpecificEnvironment(nullptr, OCI_UNKNOWN,
            OCI_ENV_DEFAULT | OCI_ENV_THREADED | OCI_ENV_EVENTS);
        ASSERT_NE(nullptr, env);
        auto* auth = CreateAuthInfo(env);
        ASSERT_NE(nullptr, auth);
        const auto conn = OCI_ConnectionCreate(auth, DBS);
        ASSERT_NE(nullptr, conn);
        ASSERT_TRUE(OCI_AuthInfoFree(auth));

        ASSERT_EQ(nullptr, OCI_SubscriptionCreate(conn, OCI_TEXT("TestSecureSubNotAvail"),
            OCI_CNT_ALL, OnSubscriptionEvent, nullptr, OCI_SRM_SECURE_NOTIFICATION, 0));

        const auto err = OCI_GetLastError();
        ASSERT_NE(nullptr, err);
        EXPECT_EQ(OCI_ERR_NOT_AVAILABLE, OCI_ErrorGetCode(err));

        ASSERT_TRUE(OCI_ConnectionFree(conn));
        ASSERT_TRUE(OCI_EnvironmentFree(env));
    }

}

namespace TestCppApi
{
    static std::atomic<OCI_Int32> TestSubscriptionCppEventCount{ 0 };

    static void OnSubscriptionEventCpp(ocilib::Event& event)
    {
        if (ocilib::Event::ObjectChanged == event.GetType())
        {
            TestSubscriptionCppEventCount++;
        }
    }

    TEST(TestSubscription, RegisteredSubscription_OutlivesConnection)
    {
#ifdef OCI_CHARSET_WIDE
        const OCI_Char* subscriptionName = OCI_TEXT("TestSubOutlivesConW");
#else
        const OCI_Char* subscriptionName = OCI_TEXT("TestSubOutlivesConM");
#endif

        auto& env = GetEnvironmentCpp();
        ocilib::Subscription sub;

        {
            ocilib::Connection con(ocilib::AuthInfo(env, USR, PWD), DBS);

            {
                ocilib::Subscription registered(con, subscriptionName, ocilib::Subscription::AllChanges, OnSubscriptionEventCpp);

                sub = registered;

                ASSERT_FALSE(sub.IsNull());
                ASSERT_NE(nullptr, sub.GetParent());
                ASSERT_EQ(nullptr, sub.GetParent()->GetParent());
                ASSERT_FALSE(sub.GetConnection().IsNull());
            }

            ASSERT_FALSE(sub.IsNull());
        }

        ASSERT_FALSE(sub.IsNull());
        ASSERT_TRUE(sub.GetConnection().IsNull());

        sub = ocilib::Subscription();

        ASSERT_TRUE(sub.IsNull());
    }

    TEST(TestSubscription, WatchRepeatedly_ReleasesStatements)
    {
        /* regression: Watch() must not retain its internal statement until disconnect -
           each call used to leak the statement into the connection for the whole
           session because the wrapper was acquired as borrowed instead of owned */

#ifdef OCI_CHARSET_WIDE
        const OCI_Char* subscriptionName = OCI_TEXT("TestSubWatchRelW");
#else
        const OCI_Char* subscriptionName = OCI_TEXT("TestSubWatchRelM");
#endif

        ExecDML(OCI_TEXT("drop table TestSubscriptionWatchRel"));
        ExecDML(OCI_TEXT("create table TestSubscriptionWatchRel(code number)"));

        auto& env = GetEnvironmentCpp();

        {
            ocilib::Connection con(ocilib::AuthInfo(env, USR, PWD), DBS);
            ocilib::Subscription sub(con, subscriptionName, ocilib::Subscription::RowChanges, OnSubscriptionEventCpp);
            ASSERT_FALSE(sub.IsNull());

            /* warmup: absorb one-time client notification infrastructure allocations */

            sub.Watch(OCI_TEXT("select * from TestSubscriptionWatchRel"));
            sub.Watch(OCI_TEXT("select * from TestSubscriptionWatchRel"));

            const auto before = env.GetStats(ocilib::Environment::StatBytes);

            sub.Watch(OCI_TEXT("select * from TestSubscriptionWatchRel"));
            sub.Watch(OCI_TEXT("select * from TestSubscriptionWatchRel"));
            sub.Watch(OCI_TEXT("select * from TestSubscriptionWatchRel"));

            const auto after = env.GetStats(ocilib::Environment::StatBytes);

            EXPECT_EQ(before, after);
        }

        ExecDML(OCI_TEXT("drop table TestSubscriptionWatchRel"));
    }

    TEST(TestSubscription, ConstructorSharedOwnership_RaisesEvent)
    {
#ifdef OCI_CHARSET_WIDE
        const OCI_Char* subscriptionName = OCI_TEXT("TestSubCtorSharedW");
#else
        const OCI_Char* subscriptionName = OCI_TEXT("TestSubCtorSharedM");
#endif

        TestSubscriptionCppEventCount = 0;

        ExecDML(OCI_TEXT("drop table TestSubscriptionCppEvent"));
        ExecDML(OCI_TEXT("create table TestSubscriptionCppEvent(code number)"));

        auto& env = GetEnvironmentCpp();

        {
            ocilib::Connection con(ocilib::AuthInfo(env, USR, PWD), DBS);
            ocilib::Subscription sub;

            {
                ocilib::Subscription registered(con, subscriptionName, ocilib::Subscription::RowChanges, OnSubscriptionEventCpp);

                sub = registered;
            }

            ASSERT_FALSE(sub.IsNull());

            sub.Watch(OCI_TEXT("select * from TestSubscriptionCppEvent"));

            ocilib::Statement st(con);
            st.Execute(OCI_TEXT("insert into TestSubscriptionCppEvent(code) values (42)"));
            con.Commit();

            Sleep(1000);

            ASSERT_EQ(1, TestSubscriptionCppEventCount);
        }

        ExecDML(OCI_TEXT("drop table TestSubscriptionCppEvent"));
    }

#ifdef OCI_CHARSET_MBCS

    TEST(TestSubscription, RegisterWithSecureNotification_Subscribes)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_SECURE_NOTIFICATION);
        ExecDML(OCI_TEXT("drop table TestSubscriptionData"));
        ExecDML(OCI_TEXT("create table TestSubscriptionData (id number)"));

        /* dedicated env: OCI_SECURE_NOTIFICATION registrations reject the
           callback address/port attrs that the shared env sets from
           OCILIB_TEST_SUBSCR_ADDR (ORA-24912) */
        ocilib::Environment env(ocilib::Environment::Default | ocilib::Environment::Threaded | ocilib::Environment::Events, HOME ? HOME : OCI_TEXT(""));
        ocilib::Connection con(ocilib::AuthInfo(env, USR, PWD), DBS);
        ocilib::Statement stmt(con);

        ocilib::Subscription sub(con, OCI_TEXT("TestSubscriptionSecureSubCpp"), ocilib::Subscription::AllChanges,
            OnSubscriptionEventCpp, ocilib::Subscription::ModeSecureNotification);

        ASSERT_FALSE(sub.IsNull());
        ASSERT_TRUE(sub.GetName() == String(OCI_TEXT("TestSubscriptionSecureSubCpp")));

        ASSERT_TRUE(OCI_StatementPrepare(stmt, OCI_TEXT("select * from TestSubscriptionData")));
        ASSERT_TRUE(OCI_SubscriptionAddStatement(sub, stmt));

        sub = ocilib::Subscription();

        ExecDML(OCI_TEXT("drop table TestSubscriptionData"));
    }

#endif

    /* same contract through the real client+server versions — runs only
       when secure notification is unsupported (needs a dedicated env:
       OCI_SECURE_NOTIFICATION rejects SUBSCR_ADDR attrs, ORA-24912) */

    TEST(TestSubscription, RegisterSecureMode_NotAvailable)
    {
        ocilib::Environment env(ocilib::Environment::Default | ocilib::Environment::Threaded | ocilib::Environment::Events,
                                HOME ? HOME : OCI_TEXT(""));
        ocilib::Connection con(ocilib::AuthInfo(env, USR, PWD), DBS);

        SKIP_IF_FEATURE_AVAILABLE(env, &con, OCI_FEATURE_SECURE_NOTIFICATION);

        try
        {
            ocilib::Subscription sub(con, OCI_TEXT("TestSecureSubNotAvail"), ocilib::Subscription::AllChanges,
                         OnSubscriptionEventCpp, ocilib::Subscription::ModeSecureNotification);
            FAIL() << "expected ocilib::Exception";
        }
        catch (const ocilib::Exception& ex)
        {
            EXPECT_EQ(ocilib::Exception::OcilibError, ex.GetCategory());
            EXPECT_EQ(static_cast<ocilib::UInt32>(OCI_ERR_NOT_AVAILABLE), ex.GetCode());
        }
    }

    /* --- public-API error paths: NULL subscription handles hit the CHECK_PTR
       arms the dropped fault tests covered --- */


}
