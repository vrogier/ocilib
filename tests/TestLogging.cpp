#include "ocilib_tests.h"

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#ifdef _WINDOWS
#include <windows.h>
#endif

namespace TestCApi
{
    /* internal hooks (src/log.h) — direct access for precise assertions */

    extern "C" OCI_SYM_LOCAL void OcilibLogWrite(OCI_LogCategory category, OCI_LogLevel level,
                                                 const char* function, const OCI_Char* format, ...);
    extern "C" OCI_SYM_LOCAL OCI_Char* OcilibLogFormatSigned(OCI_Char* buffer, OCI_Size count, long long value);
    extern "C" OCI_SYM_LOCAL OCI_Char* OcilibLogFormatUnsigned(OCI_Char* buffer, OCI_Size count, unsigned long long value);
    extern "C" OCI_SYM_LOCAL OCI_Char* OcilibLogFormatPointer(OCI_Char* buffer, OCI_Size count, const void* value);
    extern "C" OCI_SYM_LOCAL OCI_Char* OcilibLogFormatString(OCI_Char* buffer, OCI_Size count, const OCI_Char* value);
    extern "C" OCI_SYM_LOCAL OCI_Boolean OcilibLogStrEquals(const char* value, const char* name);
    extern "C" OCI_SYM_LOCAL const char* OcilibLogGetLevelName(OCI_LogLevel level);
    extern "C" OCI_SYM_LOCAL const char* OcilibLogGetCategoryName(OCI_LogCategory category);
    extern "C" OCI_SYM_LOCAL OCI_Boolean OcilibLogInitialize(void);
    extern "C" OCI_SYM_LOCAL OCI_Boolean OcilibLogCleanup(void);

    /* ------------------------------------------------------------------ */
    /* helpers                                                             */
    /* ------------------------------------------------------------------ */

    struct CapturedLine
    {
        OCI_LogLevel    level;
        OCI_LogCategory category;
        OCI_UInt64      thread_id;
        OCI_UInt32      message_len;
        String          message;
    };

    struct Capture
    {
        std::vector<CapturedLine> lines;
    };

    static void CaptureHandler(void* ctx, const OCI_LogMessage* msg)
    {
        auto* capture = static_cast<Capture*>(ctx);

        capture->lines.push_back({ msg->level, msg->category, msg->thread_id, msg->message_len,
                                   msg->message ? msg->message : OCI_TEXT("") });
    }

    static OCI_LogConfig MakeConfig(OCI_LogLevel level, OCI_LogCategory categories,
                                    const OCI_Char* output, OCI_LogHandler handler, void* ctx)
    {
        OCI_LogConfig config;

        config.level               = level;
        config.categories          = categories;
        config.output              = output;
        config.handler             = handler;
        config.handler_ctx         = ctx;
        config.handler_ctx_destroy = nullptr;

        return config;
    }

    static void ResetLogging()
    {
        OCI_LogConfig config = MakeConfig(OCI_LOG_LEVEL_NONE, OCI_LOG_CAT_ALL, nullptr, nullptr, nullptr);
        OCI_LogSetConfiguration(&config);
    }

    static OCI_UInt64 CurrentThreadId()
    {
    #ifdef _WINDOWS
        return (OCI_UInt64) GetCurrentThreadId();
    #else
        return (OCI_UInt64) (OCI_Size) pthread_self();
    #endif
    }

    /* the logger is process-wide state shared with every other test: the guard
       leaves it disabled when a test ends, even when an assertion aborts it */

    struct LogResetGuard
    {
        ~LogResetGuard() { ResetLogging(); }
    };

#define LOG_RESET_GUARD LogResetGuard logResetGuard

    /* ------------------------------------------------------------------ */
    /* validation                                                          */
    /* ------------------------------------------------------------------ */

    TEST(TestLogging, NullConfig_ReturnsFalse)
    {
        LOG_RESET_GUARD;

        ASSERT_FALSE(OCI_LogSetConfiguration(nullptr));

        const auto err = OCI_GetLastError();
        ASSERT_NE(nullptr, err);
        EXPECT_EQ(OCI_ERR_CAT_LIB, static_cast<OCI_Int32>(OCI_ErrorGetCategory(err)));
        EXPECT_EQ(OCI_ERR_NULL_POINTER, static_cast<OCI_Int32>(OCI_ErrorGetCode(err)));
    }

    TEST(TestLogging, InvalidLevel_ReturnsFalseAndKeepsState)
    {
        LOG_RESET_GUARD;

        Capture capture;

        OCI_LogConfig valid = MakeConfig(OCI_LOG_LEVEL_INFO, OCI_LOG_CAT_ALL, nullptr, CaptureHandler, &capture);
        ASSERT_TRUE(OCI_LogSetConfiguration(&valid));

        OCI_LogConfig invalid = MakeConfig((OCI_LogLevel) 999, OCI_LOG_CAT_ALL, nullptr, nullptr, nullptr);
        ASSERT_FALSE(OCI_LogSetConfiguration(&invalid));

        const auto err = OCI_GetLastError();
        ASSERT_NE(nullptr, err);
        EXPECT_EQ(OCI_ERR_CAT_LIB, static_cast<OCI_Int32>(OCI_ErrorGetCategory(err)));
        EXPECT_EQ(OCI_ERR_ARG_INVALID_VALUE, static_cast<OCI_Int32>(OCI_ErrorGetCode(err)));

        /* the rejected call must not have modified anything:
           the previous handler is still installed and active */

        /* raising the configuration error itself logged an ERROR line to the
           still-active handler - the probe must add exactly one more */

        capture.lines.clear();

        OcilibLogWrite(OCI_LOG_CAT_LIB, OCI_LOG_LEVEL_INFO, "probe", OCI_TEXT("still configured"));

        ASSERT_EQ(1u, capture.lines.size());
    }

    TEST(TestLogging, UnopenableFileOutput_ReturnsFalseAndKeepsState)
    {
        LOG_RESET_GUARD;

        Capture capture;

        OCI_LogConfig valid = MakeConfig(OCI_LOG_LEVEL_INFO, OCI_LOG_CAT_ALL, nullptr, CaptureHandler, &capture);
        ASSERT_TRUE(OCI_LogSetConfiguration(&valid));

        const String bad_path = OCI_TEXT("nonexistent_dir_xyz123/ocilib_log.txt");

        OCI_LogConfig invalid = MakeConfig(OCI_LOG_LEVEL_INFO, OCI_LOG_CAT_ALL, bad_path.c_str(), nullptr, nullptr);
        ASSERT_FALSE(OCI_LogSetConfiguration(&invalid));

        const auto err = OCI_GetLastError();
        ASSERT_NE(nullptr, err);
        EXPECT_EQ(OCI_ERR_CAT_LIB, static_cast<OCI_Int32>(OCI_ErrorGetCategory(err)));
        EXPECT_EQ(OCI_ERR_FILE_OPEN, static_cast<OCI_Int32>(OCI_ErrorGetCode(err)));

        capture.lines.clear();

        OcilibLogWrite(OCI_LOG_CAT_LIB, OCI_LOG_LEVEL_INFO, "probe", OCI_TEXT("still configured"));

        ASSERT_EQ(1u, capture.lines.size());
    }

    /* ------------------------------------------------------------------ */
    /* handler delivery                                                    */
    /* ------------------------------------------------------------------ */

    TEST(TestLogging, HandlerCapture_ReceivesStructuredFields)
    {
        LOG_RESET_GUARD;

        Capture capture;

        OCI_LogConfig config = MakeConfig(OCI_LOG_LEVEL_TRACE, OCI_LOG_CAT_ALL, nullptr, CaptureHandler, &capture);
        ASSERT_TRUE(OCI_LogSetConfiguration(&config));

        OcilibLogWrite(OCI_LOG_CAT_LIB, OCI_LOG_LEVEL_INFO, "MyFunction", OCI_TEXT("value %d"), 42);

        ASSERT_EQ(1u, capture.lines.size());

        const auto& line = capture.lines[0];

        EXPECT_EQ(OCI_LOG_LEVEL_INFO, line.level);
        EXPECT_EQ(OCI_LOG_CAT_LIB, line.category);
        EXPECT_EQ(CurrentThreadId(), line.thread_id);
        /* message text includes the emitting function name: no prefix, no trailing newline */

        EXPECT_EQ(String(OCI_TEXT("MyFunction: value 42")), line.message);
        EXPECT_EQ(static_cast<OCI_UInt32>(line.message.size()), line.message_len);
    }

    TEST(TestLogging, LevelGating_SuppressesLinesAboveConfiguredLevel)
    {
        LOG_RESET_GUARD;

        Capture capture;

        OCI_LogConfig config = MakeConfig(OCI_LOG_LEVEL_INFO, OCI_LOG_CAT_ALL, nullptr, CaptureHandler, &capture);
        ASSERT_TRUE(OCI_LogSetConfiguration(&config));

        OcilibLogWrite(OCI_LOG_CAT_LIB, OCI_LOG_LEVEL_ERROR, "probe", OCI_TEXT("error"));
        OcilibLogWrite(OCI_LOG_CAT_LIB, OCI_LOG_LEVEL_INFO,  "probe", OCI_TEXT("info"));
        OcilibLogWrite(OCI_LOG_CAT_LIB, OCI_LOG_LEVEL_DEBUG, "probe", OCI_TEXT("debug"));
        OcilibLogWrite(OCI_LOG_CAT_LIB, OCI_LOG_LEVEL_TRACE, "probe", OCI_TEXT("trace"));

        ASSERT_EQ(2u, capture.lines.size());
        EXPECT_EQ(String(OCI_TEXT("probe: error")), capture.lines[0].message);
        EXPECT_EQ(String(OCI_TEXT("probe: info")),  capture.lines[1].message);
    }

    TEST(TestLogging, CategoryGating_OnlySelectedCategoriesPass)
    {
        LOG_RESET_GUARD;

        Capture capture;

        OCI_LogConfig config = MakeConfig(OCI_LOG_LEVEL_TRACE, OCI_LOG_CAT_LIB, nullptr, CaptureHandler, &capture);
        ASSERT_TRUE(OCI_LogSetConfiguration(&config));

        OcilibLogWrite(OCI_LOG_CAT_LIB, OCI_LOG_LEVEL_INFO, "probe", OCI_TEXT("lib"));
        OcilibLogWrite(OCI_LOG_CAT_MEM, OCI_LOG_LEVEL_INFO, "probe", OCI_TEXT("mem"));
        OcilibLogWrite(OCI_LOG_CAT_OCI, OCI_LOG_LEVEL_INFO, "probe", OCI_TEXT("oci"));

        ASSERT_EQ(1u, capture.lines.size());
        EXPECT_EQ(String(OCI_TEXT("probe: lib")), capture.lines[0].message);
    }

    TEST(TestLogging, LevelNone_DisablesAllDelivery)
    {
        LOG_RESET_GUARD;

        Capture capture;

        OCI_LogConfig config = MakeConfig(OCI_LOG_LEVEL_NONE, OCI_LOG_CAT_ALL, nullptr, CaptureHandler, &capture);
        ASSERT_TRUE(OCI_LogSetConfiguration(&config));

        OcilibLogWrite(OCI_LOG_CAT_LIB, OCI_LOG_LEVEL_ERROR, "probe", OCI_TEXT("never"));

        EXPECT_EQ(0u, capture.lines.size());
    }

    /* ------------------------------------------------------------------ */
    /* text output                                                         */
    /* ------------------------------------------------------------------ */

    TEST(TestLogging, FileOutput_WritesPrefixedLine)
    {
        LOG_RESET_GUARD;

        const auto tmp = std::filesystem::temp_directory_path() / "ocilib_test_logging.txt";
        {
            std::error_code ec;
            std::filesystem::remove(tmp, ec);
        }

        const String path = tmp.string().empty() ? OCI_TEXT("") :
        #ifdef OCI_CHARSET_WIDE
            tmp.wstring();
        #else
            tmp.string();
        #endif

        OCI_LogConfig config = MakeConfig(OCI_LOG_LEVEL_DEBUG, OCI_LOG_CAT_ALL, path.c_str(), nullptr, nullptr);
        ASSERT_TRUE(OCI_LogSetConfiguration(&config));

        OcilibLogWrite(OCI_LOG_CAT_LIB, OCI_LOG_LEVEL_INFO, "MyFunction", OCI_TEXT("hello file"));

        /* reconfiguring replaces the sink and closes the library-owned file */

        ResetLogging();

        std::string raw;
        {
            std::ifstream in(tmp, std::ios::binary);
            std::ostringstream ss;
            ss << in.rdbuf();
            raw = ss.str();
        }

        ASSERT_FALSE(raw.empty());

    #ifndef OCI_CHARSET_WIDE
        /* [INF] [LIB] [tid] MyFunction: hello file — with a timestamp prefix */

        EXPECT_NE(std::string::npos, raw.find("[INF] [LIB]"));
        EXPECT_NE(std::string::npos, raw.find("MyFunction: hello file"));
        EXPECT_EQ('\n', raw.back());
    #endif

        std::error_code ec;
        std::filesystem::remove(tmp, ec);
    }

    TEST(TestLogging, HandlerAndFileOutput_BothReceiveLine)
    {
        LOG_RESET_GUARD;

        Capture capture;

        const auto tmp = std::filesystem::temp_directory_path() / "ocilib_test_logging_both.txt";
        {
            std::error_code ec;
            std::filesystem::remove(tmp, ec);
        }

        const String path =
        #ifdef OCI_CHARSET_WIDE
            tmp.wstring();
        #else
            tmp.string();
        #endif

        OCI_LogConfig config = MakeConfig(OCI_LOG_LEVEL_DEBUG, OCI_LOG_CAT_ALL, path.c_str(), CaptureHandler, &capture);
        ASSERT_TRUE(OCI_LogSetConfiguration(&config));

        OcilibLogWrite(OCI_LOG_CAT_LIB, OCI_LOG_LEVEL_INFO, "probe", OCI_TEXT("both sinks"));

        ASSERT_EQ(1u, capture.lines.size());

        ResetLogging();

        std::error_code ec;
        EXPECT_LT(0u, std::filesystem::file_size(tmp, ec));

        std::filesystem::remove(tmp, ec);
    }

    /* ------------------------------------------------------------------ */
    /* API call tracing                                                    */
    /* ------------------------------------------------------------------ */

    TEST(TestLogging, TraceLevel_CapturesApiEnterAndLeave)
    {
        LOG_RESET_GUARD;

        Capture capture;

        OCI_LogConfig config = MakeConfig(OCI_LOG_LEVEL_TRACE, OCI_LOG_CAT_ALL, nullptr, CaptureHandler, &capture);
        ASSERT_TRUE(OCI_LogSetConfiguration(&config));

        const auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        /* any public API call emits ENTER / LEAVE (ret=...) trace lines
           through the type-aware LOG_RETVAL rendering */

        const auto version = OCI_EnvironmentGetOCICompileVersion(env);
        ASSERT_LT(0u, version);

        bool seen_enter = false;
        bool seen_leave = false;

        for (const auto& line : capture.lines)
        {
            if (line.category == OCI_LOG_CAT_LIB && line.message.find(OCI_TEXT(": ENTER")) != String::npos)
            {
                seen_enter = true;
            }
            if (line.category == OCI_LOG_CAT_LIB && line.message.find(OCI_TEXT(": LEAVE (ret=")) != String::npos)
            {
                seen_leave = true;
            }
        }

        EXPECT_TRUE(seen_enter);
        EXPECT_TRUE(seen_leave);
    }

    /* ------------------------------------------------------------------ */
    /* format helpers                                                      */
    /* ------------------------------------------------------------------ */

    TEST(TestLogging, FormatSigned_RendersDecimal)
    {
        LOG_RESET_GUARD;

        OCI_Char buffer[64];

        EXPECT_EQ(String(OCI_TEXT("-42")), String(OcilibLogFormatSigned(buffer, (sizeof(buffer) / sizeof(buffer[0])), -42)));
        EXPECT_EQ(String(OCI_TEXT("0")),   String(OcilibLogFormatSigned(buffer, (sizeof(buffer) / sizeof(buffer[0])), 0)));
    }

    TEST(TestLogging, FormatUnsigned_RendersDecimal)
    {
        LOG_RESET_GUARD;

        OCI_Char buffer[64];

        EXPECT_EQ(String(OCI_TEXT("42")), String(OcilibLogFormatUnsigned(buffer, (sizeof(buffer) / sizeof(buffer[0])), 42)));
    }

    TEST(TestLogging, FormatPointer_RendersNonEmpty)
    {
        LOG_RESET_GUARD;

        OCI_Char buffer[64];

        int value = 0;

        const auto* rendered = OcilibLogFormatPointer(buffer, (sizeof(buffer) / sizeof(buffer[0])), &value);
        ASSERT_NE(nullptr, rendered);
        EXPECT_LT(0u, ostrlen(rendered));
    }

    TEST(TestLogging, FormatString_RendersQuotedAndNull)
    {
        LOG_RESET_GUARD;

        OCI_Char buffer[64];

        EXPECT_EQ(String(OCI_TEXT("\"abc\"")),   String(OcilibLogFormatString(buffer, (sizeof(buffer) / sizeof(buffer[0])), OCI_TEXT("abc"))));
        EXPECT_EQ(String(OCI_TEXT("\"(null)\"")), String(OcilibLogFormatString(buffer, (sizeof(buffer) / sizeof(buffer[0])), nullptr)));
    }

    /* ------------------------------------------------------------------ */
    /* comparison and naming helpers                                       */
    /* ------------------------------------------------------------------ */

    TEST(TestLogging, StrEquals_CaseInsensitiveAscii)
    {
        LOG_RESET_GUARD;

        EXPECT_TRUE(OcilibLogStrEquals("debug", "DEBUG"));
        EXPECT_TRUE(OcilibLogStrEquals("Debug", "DEBUG"));
        EXPECT_FALSE(OcilibLogStrEquals("debugg", "DEBUG"));
        EXPECT_FALSE(OcilibLogStrEquals(nullptr, "DEBUG"));
        EXPECT_FALSE(OcilibLogStrEquals("debug", nullptr));
    }

    TEST(TestLogging, LevelAndCategoryNames_AreStable)
    {
        LOG_RESET_GUARD;

        EXPECT_STREQ("ERR", OcilibLogGetLevelName(OCI_LOG_LEVEL_ERROR));
        EXPECT_STREQ("WRN", OcilibLogGetLevelName(OCI_LOG_LEVEL_WARN));
        EXPECT_STREQ("INF", OcilibLogGetLevelName(OCI_LOG_LEVEL_INFO));
        EXPECT_STREQ("DBG", OcilibLogGetLevelName(OCI_LOG_LEVEL_DEBUG));
        EXPECT_STREQ("TRC", OcilibLogGetLevelName(OCI_LOG_LEVEL_TRACE));

        EXPECT_STREQ("LIB", OcilibLogGetCategoryName(OCI_LOG_CAT_LIB));
        EXPECT_STREQ("MEM", OcilibLogGetCategoryName(OCI_LOG_CAT_MEM));
        EXPECT_STREQ("OCI", OcilibLogGetCategoryName(OCI_LOG_CAT_OCI));
    }

    /* ------------------------------------------------------------------ */
    /* handler context disposal                                            */
    /* ------------------------------------------------------------------ */

    namespace
    {
        struct DestroyProbe
        {
            int   destroy_count = 0;
            void* last_ctx      = nullptr;
        };

        void CountingDestroy(void* ctx)
        {
            auto* probe = static_cast<DestroyProbe*>(ctx);

            probe->destroy_count++;
            probe->last_ctx = ctx;
        }

        void NoopHandler(void*, const OCI_LogMessage*)
        {
        }
    }

    TEST(TestLogging, ReplacementDisposesPreviousHandlerCtx)
    {
        LOG_RESET_GUARD;

        DestroyProbe probeA;
        DestroyProbe probeB;

        OCI_LogConfig configA = MakeConfig(OCI_LOG_LEVEL_INFO, OCI_LOG_CAT_ALL, nullptr, NoopHandler, &probeA);
        configA.handler_ctx_destroy = CountingDestroy;

        ASSERT_TRUE(OCI_LogSetConfiguration(&configA));
        EXPECT_EQ(0, probeA.destroy_count);

        /* replacing the configuration disposes the previous context exactly once */

        OCI_LogConfig configB = MakeConfig(OCI_LOG_LEVEL_INFO, OCI_LOG_CAT_ALL, nullptr, NoopHandler, &probeB);
        configB.handler_ctx_destroy = CountingDestroy;

        ASSERT_TRUE(OCI_LogSetConfiguration(&configB));

        EXPECT_EQ(1, probeA.destroy_count);
        EXPECT_EQ(&probeA, probeA.last_ctx);
        EXPECT_EQ(0, probeB.destroy_count);
    }

    TEST(TestLogging, ResetToNoHandlerDisposesPreviousHandlerCtx)
    {
        LOG_RESET_GUARD;

        DestroyProbe probe;

        OCI_LogConfig config = MakeConfig(OCI_LOG_LEVEL_INFO, OCI_LOG_CAT_ALL, nullptr, NoopHandler, &probe);
        config.handler_ctx_destroy = CountingDestroy;

        ASSERT_TRUE(OCI_LogSetConfiguration(&config));

        /* resetting to a handler-less configuration still disposes the context */

        OCI_LogConfig reset = MakeConfig(OCI_LOG_LEVEL_NONE, OCI_LOG_CAT_ALL, nullptr, nullptr, nullptr);

        ASSERT_TRUE(OCI_LogSetConfiguration(&reset));

        EXPECT_EQ(1, probe.destroy_count);
        EXPECT_EQ(&probe, probe.last_ctx);
    }

    TEST(TestLogging, FailedConfigurationKeepsPreviousCtxAlive)
    {
        LOG_RESET_GUARD;

        DestroyProbe probe;

        OCI_LogConfig config = MakeConfig(OCI_LOG_LEVEL_INFO, OCI_LOG_CAT_ALL, nullptr, NoopHandler, &probe);
        config.handler_ctx_destroy = CountingDestroy;

        ASSERT_TRUE(OCI_LogSetConfiguration(&config));

        /* an invalid replacement changes nothing: the live context is not disposed */

        OCI_LogConfig invalid = MakeConfig((OCI_LogLevel) 99, OCI_LOG_CAT_ALL, nullptr, nullptr, nullptr);

        ASSERT_FALSE(OCI_LogSetConfiguration(&invalid));

        EXPECT_EQ(0, probe.destroy_count);
    }

}

namespace TestCppApi
{
    struct CapturedLine
    {
        ocilib::Log::Level    level;
        ocilib::Log::Category category;
        ocilib::UInt64        threadId;
        ocilib::String        message;
    };

    struct Capture
    {
        std::vector<CapturedLine> lines;
    };


    TEST(TestLogging, SetConfigurationCpp_HandlerReceivesStructuredMessage)
    {
        TestCApi::LogResetGuard logResetGuard;

        Capture capture;

        ocilib::Log::Configuration config;
        config.level   = ocilib::Log::Trace;
        config.output  = OCI_TEXT("");   /* no text output: pure callback operation */
        config.handler = [&capture](const ocilib::Log::Message& msg)
        {
            /* the message view is valid only for the duration of the callback: copy what you keep */

            capture.lines.push_back({ msg.level, msg.category, msg.threadId, ocilib::String(msg.message) });
        };

        ASSERT_NO_THROW(ocilib::Log::SetConfiguration(config));

        /* exercising a public API emits lines through the installed handler */

        auto& env = GetEnvironmentCpp();
        ASSERT_LT(0u, static_cast<OCI_UInt32>(env.GetRuntimeVersion()));

        ASSERT_FALSE(capture.lines.empty());

        /* message texts include the emitting function name */

        bool anyText = false;

        for (const auto& line : capture.lines)
        {
            if (line.message.find(OCI_TEXT(": ")) != ocilib::String::npos)
            {
                anyText = true;
            }
        }

        EXPECT_TRUE(anyText);
    }

    TEST(TestLogging, SetConfigurationCpp_InvalidConfigThrows)
    {
        TestCApi::LogResetGuard logResetGuard;

        ocilib::Log::Configuration config;
        config.level  = ocilib::Log::Info;
        config.output = OCI_TEXT("nonexistent_dir_xyz123/ocilib_log.txt");

        ASSERT_THROW(ocilib::Log::SetConfiguration(config), ocilib::Exception);
    }

    TEST(TestLogging, ConfigurationCpp_DefaultsAreNoneAndAll)
    {
        TestCApi::LogResetGuard logResetGuard;

        ocilib::Log::Configuration config;

        EXPECT_EQ(ocilib::Log::None, config.level.GetValue());
        EXPECT_EQ(static_cast<OCI_UInt32>(OCI_LOG_CAT_ALL), config.categories.GetValues());
        EXPECT_TRUE(config.output.empty());
        EXPECT_FALSE(config.handler != nullptr);
    }

    TEST(TestLogging, ReplacementDisposesCppHandlerHolder)
    {
        TestCApi::LogResetGuard logResetGuard;

        /* the captured shared_ptr dies when the holder holding the lambda is
           destroyed: weak_ptr expiration observes disposal of the C++ holder */

        auto captured = std::make_shared<int>(42);
        std::weak_ptr<int> weak = captured;

        ocilib::Log::Configuration config;
        config.level   = ocilib::Log::Info;
        config.handler = [captured](const ocilib::Log::Message&) { (void) *captured; };

        ASSERT_NO_THROW(ocilib::Log::SetConfiguration(config));
        EXPECT_FALSE(weak.expired());

        /* release the configuration's own copy of the lambda: after replacement,
           the only remaining reference is the one inside the library-held holder */

        config.handler = nullptr;

        /* replacing the configuration destroys the previous holder */

        ocilib::Log::Configuration replacement;
        replacement.level   = ocilib::Log::Info;
        replacement.handler = [](const ocilib::Log::Message&) {};

        ASSERT_NO_THROW(ocilib::Log::SetConfiguration(replacement));

        captured.reset();

        EXPECT_TRUE(weak.expired());
    }
}
