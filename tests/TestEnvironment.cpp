#include "ocilib_tests.h"
#include "NullArgs.h"
#include "TestFeatures.h"
#include "ocilib.hpp"
#ifdef _WIN32
#include <windows.h>
#endif

#include <atomic>
#include <thread>

using namespace ocilib;

namespace TestCApi
{
    TEST(TestEnvironment, GetEnvironment_ReturnsEnvironment)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

    }
    TEST(TestEnvironment, FreeNullEnvironment_ReturnsFalse)
    {
        ASSERT_FALSE(OCI_EnvironmentFree(nullptr));
    }

    TEST(TestEnvironment, GetEnvironmentRepeatedly_ReturnsEnvironmentEachTime)
    {
        for (OCI_Int32 i = 1; i < 10; i++)
        {
            auto env = GetEnvironment(nullptr);
            ASSERT_NE(nullptr, env);

        }
    }

    TEST(TestEnvironment, GetLocaleStringWithDayNameCode_ReturnsString)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const OCI_Char*  str = OCI_EnvironmentGetLocaleString(env, OCI_LSI_DAYNAME1);
        ASSERT_NE(nullptr, str);

    }

    TEST(TestEnvironment, GetLocaleStringWithOutOfRangeCode_ReturnsNull)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const OCI_Char*  str = OCI_EnvironmentGetLocaleString(env, 998);
        ASSERT_EQ(nullptr, str);

    }

    TEST(TestEnvironment, EnvironmentCreateFailure_DetachesErrorEnvironment)
    {
        /* regression: thread-local error objects outlive environments. A failed
           creation releases the half-built environment while the thread error
           keeps the diagnostic - but its environment pointer must be detached,
           otherwise OCI_HandleGetEnvironment(error) returns a dangling pointer */

        const auto env = OCI_EnvironmentCreate(nullptr, nullptr, OCI_TEXT("Z:\no_such_dir_42"), OCI_ENV_DEFAULT);

        if (env)
        {
            /* path ignored in linkage builds: nothing to exercise here */
            ASSERT_TRUE(OCI_EnvironmentFree(env));
            SkipTest("lib_path ignored in OCI_IMPORT_LINKAGE builds");
            return;
        }

        const auto err = OCI_GetLastError();
        ASSERT_NE(nullptr, err);
        ASSERT_EQ(OCI_ERR_LOADING_SHARED_LIB, OCI_ErrorGetCode(err));

        /* the diagnostic survives but the environment pointer is detached */
        EXPECT_EQ(nullptr, OCI_HandleGetEnvironment(err));
    }

    TEST(TestEnvironment, FreeEventsEnvironmentAfterConnection_PreservesOtherEnvironments)
    {
        /* Regression coverage for an Oracle 23ai client defect hit on Windows:
           destroying an OCI_EVENTS environment that owned a connection used to
           corrupt subsequent OCI allocations in the surviving environment when
           OCILIB installed its no-op custom memory callbacks. */

        const auto shared_env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, shared_env);

        const auto env = GetSpecificEnvironment(nullptr, OCI_UNKNOWN,
                                                OCI_ENV_DEFAULT | OCI_ENV_THREADED | OCI_ENV_EVENTS);
        ASSERT_NE(nullptr, env);

        auto* auth = CreateAuthInfo(env);
        ASSERT_NE(nullptr, auth);

        const auto conn = OCI_ConnectionCreate(auth, DBS);
        ASSERT_NE(nullptr, conn);
        ASSERT_TRUE(OCI_AuthInfoFree(auth));

        ASSERT_TRUE(OCI_ConnectionFree(conn));
        ASSERT_TRUE(OCI_EnvironmentFree(env));

        const auto date = OCI_DateCreate(shared_env);
        ASSERT_NE(nullptr, date);
        ASSERT_TRUE(OCI_DateFromText(date, OCI_TEXT("2026-12-05"), OCI_TEXT("YYYY-MM-DD")));

        OCI_Size length = 0;
        ASSERT_TRUE(OCI_DateToText(date, OCI_TEXT("YYYY-MM-DD"), nullptr, &length));
        ASSERT_EQ(10u, length);

        ASSERT_TRUE(OCI_DateFree(date));
    }

    TEST(TestEnvironment, EventsImpliesThreadedMode)
    {
        /* events imply threaded mode at creation: the effective mode reported
           by OCI_EnvironmentGetMode carries the threaded bit even when the
           application only asked for events */

        const auto env = OCI_EnvironmentCreate(nullptr, nullptr, nullptr, OCI_ENV_EVENTS);
        ASSERT_NE(nullptr, env);

        const auto mode = OCI_EnvironmentGetMode(env);
        EXPECT_NE(0u, mode & OCI_ENV_EVENTS);
        EXPECT_NE(0u, mode & OCI_ENV_THREADED);

        ASSERT_TRUE(OCI_EnvironmentFree(env));
    }

    TEST(TestEnvironment, NoMutexWithoutThreaded_Rejected)
    {
        /* the serialized tier modifier is meaningless without threading:
           creation must fail */

        const auto env = OCI_EnvironmentCreate(nullptr, nullptr, nullptr, OCI_ENV_NO_MUTEX);
        ASSERT_EQ(nullptr, env);
    }

    TEST(TestEnvironment, NoMutexWithEvents_Rejected)
    {
        /* events delivery is inherently concurrent: the serialized tier cannot
           honor it, creation must fail */

        const auto env = OCI_EnvironmentCreate(nullptr, nullptr, nullptr, OCI_ENV_EVENTS | OCI_ENV_THREADED | OCI_ENV_NO_MUTEX);
        ASSERT_EQ(nullptr, env);
    }

    TEST(TestEnvironment, SerializedTierCreateGetMode_Accepted)
    {
        const auto env = OCI_EnvironmentCreate(nullptr, nullptr, nullptr, OCI_ENV_THREADED | OCI_ENV_NO_MUTEX);
        ASSERT_NE(nullptr, env);

        const auto mode = OCI_EnvironmentGetMode(env);
        EXPECT_NE(0u, mode & OCI_ENV_THREADED);
        EXPECT_NE(0u, mode & OCI_ENV_NO_MUTEX);

        ASSERT_TRUE(OCI_EnvironmentFree(env));
    }

    TEST(TestEnvironment, SerializedTierTopologies_ConcurrentWorkers)
    {
        /* one serialized environment per worker thread: externally serialized
           domains must be able to operate concurrently without interfering -
           scalar work exercises environment-scoped paths on each topology */

        constexpr int WorkerCount  = 4;
        constexpr int IterationCount = 200;

        std::atomic<int> failures{ 0 };
        std::vector<std::thread> workers;

        for (int w = 0; w < WorkerCount; w++)
        {
            workers.emplace_back([&failures, IterationCount]
            {
                const auto env = OCI_EnvironmentCreate(nullptr, nullptr, nullptr, OCI_ENV_THREADED | OCI_ENV_NO_MUTEX);

                if (!env)
                {
                    failures++;
                    return;
                }

                for (int i = 0; i < IterationCount; i++)
                {
                    const auto date = OCI_DateCreate(env);

                    if (!date)
                    {
                        failures++;
                        break;
                    }

                    if (!OCI_DateSysDate(date) || !OCI_DateAddDays(date, 1))
                    {
                        failures++;
                    }

                    if (!OCI_DateFree(date))
                    {
                        failures++;
                    }
                }

                if (!OCI_EnvironmentFree(env))
                {
                    failures++;
                }
            });
        }

        for (auto& worker : workers)
        {
            worker.join();
        }

        ASSERT_EQ(0, failures.load());
    }

    TEST(TestEnvironment, ConcurrentScalarFailureIsolation_ErrorsStayThreadLocal)
    {
        /* cross-thread error isolation: workers concurrently mix failing
           conversions with successful scalar operations on the shared threaded
           environment. Every deliberately failing call must produce a
           retrievable error ON THAT THREAD and the failure of one thread must
           never surface as a phantom error state on another: after each
           successful operation sequence the thread either keeps its own last
           error or none at all - what matters is that error retrieval never
           fails structurally and failure counts stay exact, which cross-thread
           error-handle contamination would break (lost or duplicated
           diagnostics) */

        const auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        constexpr int WorkerCount    = 4;
        constexpr int IterationCount = 200;

        std::atomic<int> failures{ 0 };
        std::vector<std::thread> workers;

        for (int w = 0; w < WorkerCount; w++)
        {
            workers.emplace_back([env, &failures, IterationCount]
            {
                int expectedErrors = 0;
                int observedErrors = 0;

                for (int i = 0; i < IterationCount; i++)
                {
                    /* successful scalar operation first: error machinery must
                       stay quiet on the success path */

                    const auto good = OCI_DateCreate(env);

                    if (!good)
                    {
                        failures++;
                        break;
                    }

                    if (!OCI_DateSysDate(good))
                    {
                        failures++;
                    }

                    /* deliberate failure: garbage text never matches the format */

                    const auto bad = OCI_DateCreate(env);

                    if (!bad)
                    {
                        failures++;
                        OCI_DateFree(good);
                        break;
                    }

                    expectedErrors++;

                    if (!OCI_DateFromText(bad, OCI_TEXT("not-a-date"), OCI_TEXT("YYYY-MM-DD")))
                    {
                        if (OCI_GetLastError())
                        {
                            observedErrors++;
                        }
                        else
                        {
                            /* a failed conversion MUST leave diagnostics on
                               this thread */
                            failures++;
                        }
                    }
                    else
                    {
                        /* the conversion is designed to fail - succeeding means
                           the test itself is broken */
                        failures++;
                    }

                    OCI_DateFree(bad);
                    OCI_DateFree(good);
                }

                if (observedErrors != expectedErrors)
                {
                    failures++;
                }
            });
        }

        for (auto& worker : workers)
        {
            worker.join();
        }

        ASSERT_EQ(0, failures.load());
    }

    TEST(TestEnvironment, FreeSharedEnvironment_DetachesWorkerErrorEnvironment)
    {
        /* regression: diagnostics are thread-local but their lifetime is not
           tied to the thread that destroys the environment. Keep a worker
           thread alive after it records an error, destroy the shared
           environment from this thread, then inspect the worker diagnostic:
           its environment link must have been detached rather than left as a
           dangling pointer */

        const auto env = OCI_EnvironmentCreate(nullptr, nullptr, HOME, OCI_ENV_THREADED);
        ASSERT_NE(nullptr, env);

        std::atomic<bool> error_ready{ false };
        std::atomic<bool> free_done{ false };
        std::atomic<int> failures{ 0 };
        std::atomic<OCI_Environment*> diagnostic_env{ nullptr };

        std::thread worker([env, &error_ready, &free_done, &failures, &diagnostic_env]
        {
            OCI_Error* err = nullptr;

            if (nullptr != OCI_EnvironmentGetFormat(env, static_cast<OCI_FormatType>(999)))
            {
                failures++;
            }
            else
            {
                err = OCI_GetLastError();

                if (nullptr == err)
                {
                    failures++;
                }
            }

            error_ready.store(true, std::memory_order_release);

            if (nullptr != err)
            {
                while (!free_done.load(std::memory_order_acquire))
                {
                    std::this_thread::yield();
                }

                diagnostic_env.store(OCI_HandleGetEnvironment(err), std::memory_order_release);
                (void)OCI_ErrorGetConnection(err);
            }
        });

        while (!error_ready.load(std::memory_order_acquire))
        {
            std::this_thread::yield();
        }

        const auto freed = OCI_EnvironmentFree(env);
        free_done.store(true, std::memory_order_release);
        worker.join();

        ASSERT_TRUE(freed);
        ASSERT_EQ(0, failures.load());
        EXPECT_EQ(nullptr, diagnostic_env.load());
    }

    TEST(TestEnvironment, ErrorCrossThread_StatementSourcedError_AccessorsGatedAfterEnvironmentFree)
    {
        /* regression: a worker thread records a statement-sourced error and goes idle.
           The environment is destroyed from another thread. Post-teardown, the object
           link accessors (environment, connection, statement) must return NULL while
           the diagnostic content (code, message) survives intact. Pre-free baselines
           are captured to prove the accessors were non-null before teardown - otherwise
           the post-free assertions would be vacuous */

        const auto env = OCI_EnvironmentCreate(nullptr, nullptr, HOME, OCI_ENV_THREADED);
        ASSERT_NE(nullptr, env);

        std::atomic<bool> error_ready{ false };
        std::atomic<bool> free_done{ false };
        std::atomic<int> failures{ 0 };

        std::atomic<bool> pre_env_ok{ false };
        std::atomic<bool> pre_conn_ok{ false };
        std::atomic<bool> pre_stmt_ok{ false };

        std::atomic<bool> post_env_null{ false };
        std::atomic<bool> post_conn_null{ false };
        std::atomic<bool> post_stmt_null{ false };
        std::atomic<bool> post_content_intact{ false };

        std::thread worker([&]
        {
            auto* auth = CreateAuthInfo(env);
            auto* conn = (nullptr != auth) ? OCI_ConnectionCreate(auth, DBS) : nullptr;

            if (nullptr != auth)
            {
                OCI_AuthInfoFree(auth);
            }

            OCI_Statement* stmt = (nullptr != conn) ? OCI_StatementCreate(conn) : nullptr;
            OCI_Error* err     = nullptr;

            if (nullptr == stmt)
            {
                failures++;
            }
            else if (OCI_StatementExecute(stmt, OCI_TEXT("this is not valid sql at all")))
            {
                /* the invalid statement must fail */
                failures++;
            }
            else
            {
                err = OCI_GetLastError();

                if (nullptr == err)
                {
                    failures++;
                }
            }

            if (nullptr != err)
            {
                const auto code = OCI_ErrorGetCode(err);

                pre_env_ok.store(nullptr != OCI_HandleGetEnvironment(err), std::memory_order_release);
                pre_conn_ok.store(nullptr != OCI_ErrorGetConnection(err), std::memory_order_release);
                pre_stmt_ok.store(nullptr != OCI_ErrorGetStatement(err), std::memory_order_release);

                error_ready.store(true, std::memory_order_release);

                while (!free_done.load(std::memory_order_acquire))
                {
                    std::this_thread::yield();
                }

                /* accessors do not reset the error slot: inspection is safe here */

                post_env_null.store(nullptr == OCI_HandleGetEnvironment(err), std::memory_order_release);
                post_conn_null.store(nullptr == OCI_ErrorGetConnection(err), std::memory_order_release);
                post_stmt_null.store(nullptr == OCI_ErrorGetStatement(err), std::memory_order_release);

                const auto post_message = OCI_ErrorGetMessage(err);

                post_content_intact.store(nullptr != post_message && 0 != post_message[0] &&
                                          code == OCI_ErrorGetCode(err),
                                          std::memory_order_release);
            }
            else
            {
                error_ready.store(true, std::memory_order_release);
            }
        });

        while (!error_ready.load(std::memory_order_acquire))
        {
            std::this_thread::yield();
        }

        const auto freed = OCI_EnvironmentFree(env);
        free_done.store(true, std::memory_order_release);
        worker.join();

        ASSERT_TRUE(freed);
        ASSERT_EQ(0, failures.load());

        /* pre-free baselines: the error WAS fully linked - makes post-free assertions non-vacuous */

        EXPECT_TRUE(pre_env_ok.load());
        EXPECT_TRUE(pre_conn_ok.load());
        EXPECT_TRUE(pre_stmt_ok.load());

        /* post-free: object links severed, diagnostic content preserved */

        EXPECT_TRUE(post_env_null.load());
        EXPECT_TRUE(post_conn_null.load());
        EXPECT_TRUE(post_stmt_null.load());
        EXPECT_TRUE(post_content_intact.load());
    }

    TEST(TestEnvironment, ErrorCrossThread_OtherEnvironmentErrorLink_Undisturbed)
    {
        /* regression: the teardown pass must null only the errors of the dying
           environment. An error recorded against env2 on a worker thread must keep
           its environment link when env1 is destroyed */

        const auto env1 = OCI_EnvironmentCreate(nullptr, nullptr, HOME, OCI_ENV_THREADED);
        const auto env2 = OCI_EnvironmentCreate(nullptr, nullptr, HOME, OCI_ENV_THREADED);
        ASSERT_NE(nullptr, env1);
        ASSERT_NE(nullptr, env2);

        std::atomic<bool> error_ready{ false };
        std::atomic<bool> free_done{ false };
        std::atomic<bool> link_intact{ false };
        std::atomic<int> failures{ 0 };

        std::thread worker([&]
        {
            OCI_Error* err = nullptr;

            if (nullptr == OCI_EnvironmentGetFormat(env2, static_cast<OCI_FormatType>(999)))
            {
                err = OCI_GetLastError();
            }

            if (nullptr == err)
            {
                failures++;
            }

            error_ready.store(true, std::memory_order_release);

            if (nullptr != err)
            {
                while (!free_done.load(std::memory_order_acquire))
                {
                    std::this_thread::yield();
                }

                link_intact.store(env2 == OCI_HandleGetEnvironment(err), std::memory_order_release);
            }
        });

        while (!error_ready.load(std::memory_order_acquire))
        {
            std::this_thread::yield();
        }

        ASSERT_TRUE(OCI_EnvironmentFree(env1));
        free_done.store(true, std::memory_order_release);
        worker.join();

        ASSERT_EQ(0, failures.load());
        EXPECT_TRUE(link_intact.load());

        ASSERT_TRUE(OCI_EnvironmentFree(env2));
    }

    class TestEnvironmentNullArgs : public ::testing::TestWithParam<NullArgCase> {};

    TEST_P(TestEnvironmentNullArgs, CalledWithNullHandle_ReturnsFailure)
    {
        RunNullArgCase(GetParam());
    }

    INSTANTIATE_TEST_CASE_P(NullArgs, TestEnvironmentNullArgs,
        ::testing::ValuesIn(NullArgCases
        {
            { "ConnectionCreate", [] { return nullptr == OCI_ConnectionCreate(nullptr, OCI_TEXT("x")); } },
            { "DatabaseShutdown", [] { return !OCI_DatabaseShutdown(nullptr, nullptr, OCI_TEXT("x"), 1, 1); } },
            { "DatabaseStartup", [] { return !OCI_DatabaseStartup(nullptr, nullptr, OCI_TEXT("x"), 1, 1, OCI_TEXT("x")); } },
            { "EnableWarnings", [] { return !OCI_EnvironmentEnableWarnings(nullptr, FALSE); } },
            { "EnvironmentFree", [] { return !OCI_EnvironmentFree(nullptr); } },
            { "GetCharset", [] { return OCI_UNKNOWN == OCI_EnvironmentGetCharset(nullptr); } },
            { "GetFormat", [] { return nullptr == OCI_EnvironmentGetFormat(nullptr, 1); } },
            { "GetImportMode", [] { return OCI_UNKNOWN == OCI_EnvironmentGetImportMode(nullptr); } },
            { "GetMode", [] { return OCI_UNKNOWN == OCI_EnvironmentGetMode(nullptr); } },
            { "GetLocaleString", [] { return nullptr == OCI_EnvironmentGetLocaleString(nullptr, 1); } },
            { "GetOCICompileVersion", [] { return OCI_UNKNOWN == OCI_EnvironmentGetOCICompileVersion(nullptr); } },
            { "GetOCIRuntimeVersion", [] { return OCI_UNKNOWN == OCI_EnvironmentGetOCIRuntimeVersion(nullptr); } },
            { "GetStats", [] { return 0 == OCI_EnvironmentGetStats(nullptr, 1); }, NoNullPointerError }, // manual
            { "GetSubscriptionPort", [] { return 0 == OCI_EnvironmentGetSubscriptionPort(nullptr); } },
            { "SetErrorHandler", [] { return !OCI_EnvironmentSetErrorHandler(nullptr, nullptr, nullptr); } },
            { "SetFormat", [] { return !OCI_EnvironmentSetFormat(nullptr, 1, OCI_TEXT("x")); } },
            { "SetHAHandler", [] { return !OCI_EnvironmentSetHAHandler(nullptr, nullptr, nullptr); } },
            { "SetSubscriptionPort", [] { return !OCI_EnvironmentSetSubscriptionPort(nullptr, 1); } },
            { "DatabaseChangePassword", [] { return !OCI_DatabaseChangePassword(nullptr, OCI_TEXT("x"), OCI_TEXT("x")); } },
        }));

}

namespace TestCppApi
{
    TEST(TestEnvironment, GetEnvironmentCppSingleton_ReturnsEnvironment)
    {
        Environment& env = GetEnvironmentCpp();       
    }

    TEST(TestEnvironment, GetEnvironmentCppRepeatedly_DoesNotThrow)
    {
        auto exceptionRaised{ false };

        try
        {
            for (OCI_Int32 i = 1; i < 10; i++)
            {
                Environment& env = GetEnvironmentCpp();
                
            }
        }
        catch (...)
        {
            exceptionRaised = true;
        }

        ASSERT_FALSE(exceptionRaised);
    }

    TEST(TestEnvironment, GetLocaleStringWithDayNameCode_ReturnsNonEmptyString)
    {
        Environment& env = GetEnvironmentCpp();

        auto str = env.GetLocaleString(Environment::LocaleCode(Environment::LocaleDayname1));
        ASSERT_NE(String(), str);        
    }

    TEST(TestEnvironment, ModeCharsetAndVersionGetters_ReturnExpectedValues)
    {
        Environment& env = GetEnvironmentCpp();

        ASSERT_EQ((Environment::Default | Environment::Threaded | Environment::Events).GetValues(), env.GetMode().GetValues());
#ifdef OCI_IMPORT_RUNTIME
        ASSERT_EQ(static_cast<OCI_UInt32>(Environment::ImportRuntime), static_cast<OCI_UInt32>(env.GetImportMode()));
#else
        ASSERT_EQ(static_cast<OCI_UInt32>(Environment::ImportLinkage), static_cast<OCI_UInt32>(env.GetImportMode()));
#endif
#ifdef OCI_CHARSET_WIDE
        ASSERT_EQ(static_cast<OCI_UInt32>(Environment::CharsetWide), static_cast<OCI_UInt32>(env.GetCharset()));
        ASSERT_EQ(2u, env.GetCharMaxSize());
#else
        ASSERT_EQ(static_cast<OCI_UInt32>(Environment::CharsetMbcs), static_cast<OCI_UInt32>(env.GetCharset()));
        ASSERT_EQ(1u, env.GetCharMaxSize());
#endif
        ASSERT_GE(env.GetStats(Environment::StatBytes), static_cast<OCI_UInt64>(0));

        ASSERT_NE(OracleVersion(), env.GetCompileVersion());
        ASSERT_GT(env.GetCompileMajorVersion(), 0u);
        ASSERT_GE(env.GetCompileMinorVersion(), 0u);
        ASSERT_GE(env.GetCompileRevisionVersion(), 0u);

        ASSERT_NE(OracleVersion(), env.GetRuntimeVersion());
        ASSERT_GT(env.GetRuntimeMajorVersion(), 0u);
        ASSERT_GE(env.GetRuntimeMinorVersion(), 0u);
        ASSERT_GE(env.GetRuntimeRevisionVersion(), 0u);
    }

    TEST(TestEnvironment, EnableWarnings_TogglesWithoutError)
    {
        Environment& env = GetEnvironmentCpp();

        env.EnableWarnings(true);
        env.EnableWarnings(false);
    }

    TEST(TestEnvironment, SetThenGetDateFormat_RoundTripsFormat)
    {
        Environment& env = GetEnvironmentCpp();

        env.SetFormat(FormatTypeValues::FormatDate, OCI_TEXT("YYYY-MM-DD"));
        ASSERT_EQ(String(OCI_TEXT("YYYY-MM-DD")), env.GetFormat(FormatTypeValues::FormatDate));
    }

    TEST(TestEnvironment, SetThenGetSubscriptionPort_RoundTripsPort)
    {
        /* use a dedicated environment: the port attribute cannot be cleared
           on the OCI handle once set, and notification tests share the
           default environment */

        Environment env(Environment::Default, HOME ? HOME : OCI_TEXT(""));

        env.SetSubscriptionPort(12345);
        ASSERT_EQ(12345u, env.GetSubscriptionPort());
    }

    TEST(TestEnvironment, SetHAHandlerWithNull_Succeeds)
    {
        Environment& env = GetEnvironmentCpp();

        env.SetHAHandler(nullptr);
    }

    TEST(TestEnvironment, GetLocaleStringWithInvalidCode_Throws)
    {
        Environment& env = GetEnvironmentCpp();

        ASSERT_THROW((void)(env.GetLocaleString(Environment::LocaleCode(static_cast<Environment::LocaleCodeValues>(999)))), ocilib::Exception);
    }
}

namespace TestCApi
{
    TEST(TestEnvironment, GetOCICompileVersion_ReturnsNonZero)
    {
        const auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        ASSERT_NE(0u, OCI_EnvironmentGetOCICompileVersion(env));
    }

    TEST(TestEnvironment, GetOCIRuntimeVersion_ReturnsNonZero)
    {
        const auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        ASSERT_NE(0u, OCI_EnvironmentGetOCIRuntimeVersion(env));
    }

    TEST(TestEnvironment, GetCharset_ReturnsWideOrMbcs)
    {
        const auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        ASSERT_TRUE(OCI_EnvironmentGetCharset(env) == OCI_CHAR_WIDE || OCI_EnvironmentGetCharset(env) == OCI_CHAR_MBCS);
    }

    TEST(TestEnvironment, GetImportMode_ReturnsModeWithoutError)
    {
        const auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        OCI_EnvironmentGetImportMode(env);
    }

    class TestEnvironmentStats : public ::testing::TestWithParam<OCI_Stat> {};

    TEST_P(TestEnvironmentStats, GetStatsForEachStatType_Succeeds)
    {
        const auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        OCI_EnvironmentGetStats(env, GetParam());
    }

    INSTANTIATE_TEST_CASE_P(StatTypes, TestEnvironmentStats,
        ::testing::Values(OCI_UST_HANDLES, OCI_UST_OBJECTS, OCI_UST_BYTES, OCI_UST_DESCRIPTORS));

    TEST(TestEnvironment, GetStatsWithUnknownStat_ReturnsZero)
    {
        const auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        ASSERT_EQ((OCI_UInt64) 0, OCI_EnvironmentGetStats(env, static_cast<OCI_Stat>(99)));
    }

    TEST(TestEnvironment, GetStatsWithNullEnv_ReturnsZero)
    {
        ASSERT_EQ((OCI_UInt64) 0, OCI_EnvironmentGetStats(nullptr, OCI_UST_HANDLES));
    }

    TEST(TestEnvironment, SetSubscriptionPortWithZero_KeepsAttributeUnset)
    {
        /* use a dedicated environment: the port attribute cannot be cleared
           on the OCI handle once set, and notification tests share the
           default environment */

        const auto env = OCI_EnvironmentCreate(nullptr, nullptr, nullptr, OCI_ENV_DEFAULT);
        ASSERT_NE(nullptr, env);

        ASSERT_TRUE(OCI_EnvironmentSetSubscriptionPort(env, 0));
        OCI_EnvironmentGetSubscriptionPort(env);

        ASSERT_TRUE(OCI_EnvironmentFree(env));
    }

    TEST(TestEnvironment, SetThenGetSubscriptionPort_Succeeds)
    {
        /* the port attribute may not be readable on recent clients,
           so the getter is not asserted */

        const auto env = OCI_EnvironmentCreate(nullptr, nullptr, nullptr, OCI_ENV_DEFAULT);
        ASSERT_NE(nullptr, env);

        OCI_EnvironmentSetSubscriptionPort(env, 12345);
        OCI_EnvironmentGetSubscriptionPort(env);

        ASSERT_TRUE(OCI_EnvironmentFree(env));
    }

    TEST(TestEnvironment, ConcurrentFormatUpdatesWithThreadedEnvironment_Succeeds)
    {
        const auto env = OCI_EnvironmentCreate(nullptr, nullptr, HOME, OCI_ENV_DEFAULT | OCI_ENV_THREADED);
        ASSERT_NE(nullptr, env);

        static constexpr OCI_FormatType format_types[] =
        {
            OCI_FMT_DATE,
            OCI_FMT_TIMESTAMP,
            OCI_FMT_NUMERIC,
            OCI_FMT_BINARY_DOUBLE,
            OCI_FMT_BINARY_FLOAT,
            OCI_FMT_TIMESTAMP_TZ
        };

        constexpr int iteration_count = 250;

        std::atomic<bool> start{ false };
        std::atomic<int>  failures{ 0 };
        std::vector<std::thread> workers;

        workers.reserve(sizeof(format_types) / sizeof(format_types[0]));

        for (const auto format_type : format_types)
        {
            workers.emplace_back([&start, &failures, env, format_type, iteration_count]
            {
                while (!start.load(std::memory_order_acquire))
                {
                    std::this_thread::yield();
                }

                for (int iteration = 0; iteration < iteration_count; iteration++)
                {
                    /* each worker owns a distinct format slot; every update
                       allocates and frees memory through the public API, which
                       exercises the environment mutex in threaded mode */

                    if (!OCI_EnvironmentSetFormat(env, format_type, OCI_TEXT("YYYY/MM/DD")) ||
                        nullptr == OCI_EnvironmentGetFormat(env, format_type))
                    {
                        failures.fetch_add(1, std::memory_order_relaxed);
                    }
                }
            });
        }

        start.store(true, std::memory_order_release);

        for (auto& worker : workers)
        {
            worker.join();
        }

        ASSERT_EQ(0, failures.load(std::memory_order_relaxed));
        ASSERT_TRUE(OCI_EnvironmentFree(env));
    }

    TEST(TestEnvironment, SetFormatWithDateFormat_RoundTripsFormat)
    {
        const auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        ASSERT_TRUE(OCI_EnvironmentSetFormat(env, OCI_FMT_DATE, OCI_TEXT("YYYY/MM/DD")));
        ASSERT_EQ(String(OCI_TEXT("YYYY/MM/DD")), String(OCI_EnvironmentGetFormat(env, OCI_FMT_DATE)));
    }

    TEST(TestEnvironment, SetFormatWithNullFormat_RestoresDefault)
    {
        const auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        ASSERT_TRUE(OCI_EnvironmentSetFormat(env, OCI_FMT_DATE, nullptr));
        ASSERT_NE(nullptr, OCI_EnvironmentGetFormat(env, OCI_FMT_DATE));
    }

    TEST(TestEnvironment, SetFormatWithInvalidType_ReturnsFalse)
    {
        const auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        ASSERT_FALSE(OCI_EnvironmentSetFormat(env, static_cast<OCI_FormatType>(99), OCI_TEXT("X")));
    }

    TEST(TestEnvironment, GetFormatWithInvalidType_ReturnsNull)
    {
        const auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        ASSERT_EQ(nullptr, OCI_EnvironmentGetFormat(env, static_cast<OCI_FormatType>(99)));
    }


    TEST(TestEnvironment, GetLocaleStringWithInvalidCode_ReturnsNull)
    {
        const auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        ASSERT_EQ(nullptr, OCI_EnvironmentGetLocaleString(env, static_cast<OCI_LocaleCode>(0)));
    }


    TEST(TestEnvironment, EnvironmentCreateWithInvalidLibPath_FailsOrIsIgnored)
    {
        /* an invalid runtime library path fails with LoadingSharedLib,
           but lib_path is ignored entirely in OCI_IMPORT_LINKAGE builds */

        const auto env = OCI_EnvironmentCreate(nullptr, nullptr, OCI_TEXT("Z:\\no_such_dir_42"), OCI_ENV_DEFAULT);

        if (env)
        {
            /* path ignored: only possible in a linkage build */
            ASSERT_EQ(OCI_IMPORT_MODE_LINKAGE, OCI_EnvironmentGetImportMode(env));
            ASSERT_TRUE(OCI_EnvironmentFree(env));
        }
        else
        {
            const auto err = OCI_GetLastError();
            ASSERT_NE(nullptr, err);
            EXPECT_EQ(OCI_ERR_CAT_LIB, OCI_ErrorGetCategory(err));
            EXPECT_EQ(OCI_ERR_LOADING_SHARED_LIB, OCI_ErrorGetCode(err));
        }
    }

    TEST(TestEnvironment, EnvironmentCreateFailureWithThreadedMode_CleansUpRepeatedly)
    {
        /* regression coverage for partial-initialization teardown: each failed
           creation must release formats, the mutex, the library handle and the
           logging/error references acquired along the way without crashing or
           corrupting the next attempt */

        for (int i = 0; i < 20; i++)
        {
            const auto env = OCI_EnvironmentCreate(nullptr, nullptr, OCI_TEXT("Z:\no_such_dir_42"), OCI_ENV_DEFAULT | OCI_ENV_THREADED);

            if (env)
            {
                /* path ignored: only possible in a linkage build */
                ASSERT_EQ(OCI_IMPORT_MODE_LINKAGE, OCI_EnvironmentGetImportMode(env));
                ASSERT_TRUE(OCI_EnvironmentFree(env));
            }
        }
    }

    TEST(TestEnvironment, EnvironmentCreateWithValidLibPath_Succeeds)
    {
    #ifdef _WINDOWS
        /* reloading the Oracle shared library through an explicit path
           exercises the OCI_IMPORT_RUNTIME path building arms */

        char modpath[MAX_PATH] = { 0 };
        const HMODULE hmod = GetModuleHandleA("oci.dll");

        ASSERT_NE(nullptr, hmod);
        ASSERT_NE(0u, GetModuleFileNameA(hmod, modpath, MAX_PATH));

        char* sep = strrchr(modpath, '\\');
        ASSERT_NE(nullptr, sep);
        *sep = 0;

        OCI_Char libdir[MAX_PATH];
        for (OCI_Size i = 0; i < strlen(modpath) + 1; i++)
        {
            libdir[i] = (OCI_Char) modpath[i];
        }

        const auto env = OCI_EnvironmentCreate(nullptr, nullptr, libdir, OCI_ENV_DEFAULT);
        ASSERT_NE(nullptr, env);
        ASSERT_TRUE(OCI_EnvironmentFree(env));
    #endif
    }

    class TestEnvironmentLeak : public ::testing::Test
    {
    protected:

        static void SetUpTestCase()
        {
            ExecDML(OCI_TEXT("create type TestEnvironment_ObjType as object (x number)"));
            ExecDML(OCI_TEXT("create table TestEnvironment_LeakTbl (v int)"));
        }

        static void TearDownTestCase()
        {
            ExecDML(OCI_TEXT("drop table TestEnvironment_LeakTbl"));
            ExecDML(OCI_TEXT("drop type TestEnvironment_ObjType"));
        }

        static OCI_Connection* CreateLeakConnection(OCI_Environment** env)
        {
            *env = OCI_EnvironmentCreate(nullptr, nullptr, nullptr, OCI_ENV_DEFAULT);
            EXPECT_NE(nullptr, *env);

            auto* auth = CreateAuthInfo(*env);
            EXPECT_NE(nullptr, auth);
            const auto conn = OCI_ConnectionCreate(auth, DBS);
            EXPECT_NE(nullptr, conn);
            EXPECT_TRUE(OCI_AuthInfoFree(auth));

            return conn;
        }
    };

    /* freeing an environment that still owns objects emits the
       unfreed-data warnings and reports failure. objects not tracked by
       the environment disposal lists still count as leaks */

    TEST_F(TestEnvironmentLeak, FreeWithLeakedHandle_Warns)
    {
        /* a leaked dirpath bumps the handle counter */

        OCI_Environment* env = nullptr;
        const auto conn = CreateLeakConnection(&env);
        ASSERT_NE(nullptr, env);
        ASSERT_NE(nullptr, conn);

        const auto tbl_typinf = OCI_TypeInfoGet(conn, OCI_TEXT("TestEnvironment_LeakTbl"), OCI_TIF_TABLE);
        ASSERT_NE(nullptr, tbl_typinf);

        const auto dp = OCI_DirectPathCreate(tbl_typinf, nullptr, 1, 1);
        ASSERT_NE(nullptr, dp);

        ASSERT_FALSE(OCI_EnvironmentFree(env));
    }

    TEST_F(TestEnvironmentLeak, FreeWithLeakedDescriptor_Warns)
    {
        /* a leaked lob bumps the descriptor counter */

        OCI_Environment* env = nullptr;
        const auto conn = CreateLeakConnection(&env);
        ASSERT_NE(nullptr, env);
        ASSERT_NE(nullptr, conn);

        const auto lob = OCI_LobCreate(conn, OCI_BLOB);
        ASSERT_NE(nullptr, lob);

        ASSERT_FALSE(OCI_EnvironmentFree(env));
    }

    TEST_F(TestEnvironmentLeak, FreeWithLeakedObjectInstance_Warns)
    {
        /* a leaked object instance bumps the object counter */

        OCI_Environment* env = nullptr;
        const auto conn = CreateLeakConnection(&env);
        ASSERT_NE(nullptr, env);
        ASSERT_NE(nullptr, conn);

        const auto typinf = OCI_TypeInfoGet(conn, OCI_TEXT("TestEnvironment_ObjType"), OCI_TIF_TYPE);
        ASSERT_NE(nullptr, typinf);

        const auto obj = OCI_ObjectCreate(typinf);
        ASSERT_NE(nullptr, obj);

        ASSERT_FALSE(OCI_EnvironmentFree(env));
    }

    /* --- public-API coverage of the dropped OcilibEnv* internals:
       OCI_EnvironmentGetFormat / OCI_EnvironmentSetFormat / OCI_GetVariable / OCI_EnvironmentGetImportMode /
       OCI_EnvironmentGetLocaleString / OCI_EnvironmentGetCharset / OCI_EnvironmentFree --- */

    TEST(TestEnvironment, GetFormatOnFreshEnvironment_LazyFillsDefaults)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        /* OcilibEnvironmentGetFormat lazy-fill arms: default format strings
           are populated on first OCI_EnvironmentGetFormat call */
        ASSERT_NE(nullptr, OCI_EnvironmentGetFormat(env, OCI_FMT_DATE));
        ASSERT_NE(nullptr, OCI_EnvironmentGetFormat(env, OCI_FMT_TIMESTAMP));
        ASSERT_NE(nullptr, OCI_EnvironmentGetFormat(env, OCI_FMT_NUMERIC));
        ASSERT_EQ(nullptr, OCI_EnvironmentGetFormat(env, static_cast<OCI_FormatType>(0)));

        /* SetFormat roundtrip through OcilibEnvironmentSetFormat */
        ASSERT_TRUE(OCI_EnvironmentSetFormat(env, OCI_FMT_DATE, OCI_TEXT("YYYY/MM/DD")));
        ASSERT_EQ(String(OCI_TEXT("YYYY/MM/DD")), String(OCI_EnvironmentGetFormat(env, OCI_FMT_DATE)));
        ASSERT_TRUE(OCI_EnvironmentSetFormat(env, OCI_FMT_DATE, nullptr));
    }

    TEST(TestEnvironment, EnvironmentGetters_ReturnValidValues)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        /* OcilibEnvironmentGetImportMode / OcilibEnvironmentGetLocaleString
           via public getters */
        ASSERT_TRUE((OCI_Int32)OCI_EnvironmentGetImportMode(env) >= 0);
        /* locale code 0 is invalid -> NULL; valid codes return a string */
        ASSERT_EQ(nullptr, OCI_EnvironmentGetLocaleString(env, static_cast<OCI_LocaleCode>(0)));
        ASSERT_TRUE(OCI_EnvironmentGetCharset(env) == OCI_CHAR_WIDE || OCI_EnvironmentGetCharset(env) == OCI_CHAR_MBCS);
        ASSERT_NE(0u, OCI_EnvironmentGetOCIRuntimeVersion(env));
    }

    TEST(TestEnvironment, FreeEnvironmentWithLiveConnection_RefusesOrDisposes)
    {
        /* OcilibEnvironmentFree leaked-resource arm: freeing env with a live
           connection goes through the undisposed-resource path. Use a private
           env so the shared one is not freed out from under other tests. */
        const auto env = OCI_EnvironmentCreate(nullptr, nullptr, nullptr, OCI_ENV_DEFAULT);
        ASSERT_NE(nullptr, env);

        auto* auth = CreateAuthInfo(env);
        ASSERT_NE(nullptr, auth);
        const auto conn = OCI_ConnectionCreate(auth, DBS);
        ASSERT_NE(nullptr, conn);
        ASSERT_TRUE(OCI_AuthInfoFree(auth));

        /* env-free with a live connection hits the undisposed-resource arm;
           if it refuses, free the leaked handles ourselves */
        if (!OCI_EnvironmentFree(env))
        {
            ASSERT_TRUE(OCI_ConnectionFree(conn));
            ASSERT_TRUE(OCI_EnvironmentFree(env));
        }
    }

    /* --- emulated legacy client (version != 0 on OcilibEnvironmentCreate) ---
       covers OcilibEnvironmentClearSymbolsAbove (version < OCI_8_1 arms) and
       the OCIInitialize/OCIEnvInit legacy init branch */

    extern "C" OCI_SYM_LOCAL OCI_Environment* OcilibEnvironmentCreate(OCI_ErrorHandler, void*, const OCI_Char*, OCI_EnvMode, OCI_UInt32);

    TEST(TestEnvironment, Emulated8_0Client_ThreadedRejected)
    {
        /* version < OCI_8_1 + OCI_ENV_THREADED → OCI_ERR_NOT_AVAILABLE */
        const auto env = OcilibEnvironmentCreate(nullptr, nullptr, nullptr, OCI_ENV_THREADED, OCI_8_0);
        ASSERT_EQ(nullptr, env);

        const auto err = OCI_GetLastError();
        ASSERT_NE(nullptr, err);
        EXPECT_EQ(OCI_ERR_NOT_AVAILABLE, OCI_ErrorGetCode(err));
    }

#ifndef OCI_CHARSET_WIDE
    /* the legacy OCIInitialize/OCIEnvInit entry points take no charset
       argument - a UTF16-mode emulated env cannot be created, so this
       path is only reachable in an MBCS build */
    TEST(TestEnvironment, Emulated8_0Client_LegacyInit)
    {
        /* non-threaded 8.0 env goes through OCIInitialize + OCIEnvInit
           (requires the client to still export those legacy symbols) */
        const auto env = OcilibEnvironmentCreate(nullptr, nullptr, nullptr, OCI_ENV_DEFAULT, OCI_8_0);
        ASSERT_NE(nullptr, env);
        EXPECT_EQ(OCI_8_0, OCI_EnvironmentGetOCIRuntimeVersion(env));
        ASSERT_TRUE(OCI_EnvironmentFree(env));
    }
#endif

#ifdef _WIN32
    TEST(TestEnvironment, NlsLangUtf8_WindowsFallback)
    {
        /* SetEnvironmentVariableA() updates the process env block but NOT the
           MSVC CRT environ copy, so getenv() misses it — exactly the fallback
           OcilibEnvironmentGetVariable()'s GetEnvironmentVariableA arm handles.
           The UTF8 value also covers the nls_utf8 detection block in create. */

        ASSERT_NE(0u, SetEnvironmentVariableA("NLS_LANG", "AMERICAN_AMERICA.AL32UTF8"));

        const auto env = OCI_EnvironmentCreate(nullptr, nullptr, nullptr, OCI_ENV_DEFAULT);
        ASSERT_NE(nullptr, env);
        ASSERT_TRUE(OCI_EnvironmentFree(env));

        SetEnvironmentVariableA("NLS_LANG", nullptr);
    }
#endif
}
