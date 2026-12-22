/*
 * OCILIB - C Driver for Oracle (C Wrapper for Oracle OCI)
 *
 * Website: http://www.ocilib.net
 *
 * Copyright (c) 2007-2026 Vincent ROGIER <vince.rogier@gmail.com>
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include "log.h"

#include "exception.h"

#include "stringutils.h"
#include "mutex.h"

#include "once.h"

#include <ctype.h>
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifndef _WINDOWS
  #include <sys/time.h>
  #include <pthread.h>
#endif

/* map to the CRT functions matching the OCI_Char width */

#ifdef OCI_CHARSET_MBCS
#define OcilibLogSnprintf   snprintf
#define OcilibLogVsnprintf  vsnprintf
#define OcilibLogFputs      fputs
#else
#define OcilibLogSnprintf   swprintf
#define OcilibLogVsnprintf  vswprintf
#define OcilibLogFputs      fputws
#endif

#ifdef OCI_CHARSET_ANSI
#define OcilibLogStrlen     strlen
#else
#define OcilibLogStrlen     wcslen
#endif

#define OCILIB_LOG_BUFFER_SIZE  4096
#define OCILIB_LOG_PREFIX_SIZE   512
#define OCILIB_LOG_LINE_SIZE    (OCILIB_LOG_BUFFER_SIZE + OCILIB_LOG_PREFIX_SIZE)
#define OCILIB_LOG_COUNT(array) ((OCI_Size) (sizeof(array) / sizeof(OCI_Char)) - 1)

static OCI_Logger OcilibLogger;

/* --------------------------------------------------------------------------------------------- *
 * OcilibLogIsEnabled
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibLogIsEnabled
(
    OCI_LogCategory category,
    OCI_LogLevel    level
)
{
    /* unlocked fast-path check: benign race, worst case one extra or missing line */

    return (OcilibLogger.initialized && (OcilibLogger.categories & category) != 0 && OcilibLogger.level >= level);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibLogGetLevelName
 * --------------------------------------------------------------------------------------------- */

const char * OcilibLogGetLevelName
(
    OCI_LogLevel level
)
{
    switch (level)
    {
        case OCI_LOG_LEVEL_ERROR: return "ERR";
        case OCI_LOG_LEVEL_WARN:  return "WRN";
        case OCI_LOG_LEVEL_INFO:  return "INF";
        case OCI_LOG_LEVEL_DEBUG: return "DBG";
        case OCI_LOG_LEVEL_TRACE: return "TRC";
        case OCI_LOG_LEVEL_NONE: return "NIL";
        default:            return "?";
    }
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibLogGetCategoryName
 * --------------------------------------------------------------------------------------------- */

const char * OcilibLogGetCategoryName
(
    OCI_LogCategory category
)
{
    switch (category)
    {
        case OCI_LOG_CAT_LIB: return "LIB";
        case OCI_LOG_CAT_MEM: return "MEM";
        case OCI_LOG_CAT_OCI: return "OCI";
        case OCI_LOG_CAT_ALL: return "ALL";
        default:              return "?";
    }
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibLogStrEquals / OcilibLogNativeEquals
 * --------------------------------------------------------------------------------------------- */

/* ASCII-only case folding: sufficient for the level/category/sink tokens */

#define OCILIB_LOG_DEFINE_STR_EQUALS(funcname, type)        \
                                                            \
        OCI_Boolean funcname                                \
        (                                                   \
    const type *value,                                      \
    const type *name                                        \
        )                                                   \
        {                                                   \
            if (!value || !name)                            \
            {                                               \
                return FALSE;                               \
            }                                               \
                                                            \
            while (*value && *name)                         \
            {                                               \
                int a = (int) *value++;                     \
                int b = (int) *name++;                      \
                                                            \
                if (a >= 'a' && a <= 'z') a -= ('a' - 'A'); \
                if (b >= 'a' && b <= 'z') b -= ('a' - 'A'); \
                                                            \
                if (a != b)                                 \
                {                                           \
                    return FALSE;                           \
                }                                           \
            }                                               \
                                                            \
            return *value == 0 && *name == 0;               \
        }
OCILIB_LOG_DEFINE_STR_EQUALS(OcilibLogStrEquals, char)

OCILIB_LOG_DEFINE_STR_EQUALS(OcilibLogNativeEquals, OCI_Char)

/* --------------------------------------------------------------------------------------------- *
 * OcilibLogGetTime
 * --------------------------------------------------------------------------------------------- */

static void OcilibLogGetTime
(
    OCI_Int32 *year,
    OCI_Int32 *month,
    OCI_Int32 *day,
    OCI_Int32 *hour,
    OCI_Int32 *min,
    OCI_Int32 *sec,
    OCI_Int32 *msec
)
{
#ifdef _WINDOWS

    SYSTEMTIME st;

    GetLocalTime(&st);

    *year  = (OCI_Int32) st.wYear;
    *month = (OCI_Int32) st.wMonth;
    *day   = (OCI_Int32) st.wDay;
    *hour  = (OCI_Int32) st.wHour;
    *min   = (OCI_Int32) st.wMinute;
    *sec   = (OCI_Int32) st.wSecond;
    *msec  = (OCI_Int32) st.wMilliseconds;

#else

    struct timeval tv;
    struct tm     *tm = NULL;

    *msec = 0;

    if (gettimeofday(&tv, NULL) == 0)
    {
        tm    = localtime(&tv.tv_sec);
        *msec = (OCI_Int32) (tv.tv_usec / 1000);
    }
    else
    {
        time_t now = time(NULL);
        tm = localtime(&now);
    }

    if (tm)
    {
        *year  = tm->tm_year + 1900;
        *month = tm->tm_mon + 1;
        *day   = tm->tm_mday;
        *hour  = tm->tm_hour;
        *min   = tm->tm_min;
        *sec   = tm->tm_sec;
    }
    else
    {
        *year = *month = *day = *hour = *min = *sec = 0;
    }

#endif
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibLogOpenFile
 * --------------------------------------------------------------------------------------------- */

static FILE * OcilibLogOpenFile
(
    const OCI_Char *path
)
{
#if defined(OCI_CHARSET_MBCS)

    return fopen(path, "a");

#elif defined(_WINDOWS)

    return _wfopen(path, OCI_TEXT("a"));

#else

    /* POSIX fopen() takes a MBCS path: convert with wcstombs() */

    char path_mb[OCI_SIZE_BUFFER * MB_LEN_MAX + 1];

    if (wcstombs(path_mb, path, sizeof(path_mb) - 1) == (OCI_Size) -1)
    {
        return NULL;
    }

    path_mb[sizeof(path_mb) - 1] = 0;

    return fopen(path_mb, "a");

#endif
}

/* The logger lock is process-global: created once via OcilibOnceRun() and never
 * destroyed - destroying it would leave a concurrent OcilibLogWrite() locking
 * freed memory. The same lock guards the sink and the logger state.
 */

static OCI_Mutex *logger_mutex;
static OCI_Once  logger_mutex_once = OCI_ONCE_INIT;

/* --------------------------------------------------------------------------------------------- *
 * OcilibLogMutexCreate
 * --------------------------------------------------------------------------------------------- */

static void OcilibLogMutexCreate(void)
{
    logger_mutex = OcilibMutexCreate(FALSE);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibLogLock
 * --------------------------------------------------------------------------------------------- */

static void OcilibLogLock(void)
{
    OcilibOnceRun(&logger_mutex_once, OcilibLogMutexCreate);

    /* allocation failure leaves the mutex NULL permanently (the once flag is
       consumed regardless): fall back to unsynchronized output rather than
       crashing the diagnostic path - interleaved lines beat no lines */

    if (NULL != logger_mutex)
    {
        OcilibMutexLock(logger_mutex);
    }
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibLogUnlock
 * --------------------------------------------------------------------------------------------- */

static void OcilibLogUnlock(void)
{
    if (NULL != logger_mutex)
    {
        OcilibMutexUnlock(logger_mutex);
    }
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibLogApplyConfigUnlocked
 * --------------------------------------------------------------------------------------------- */

/* atomic: on failure nothing is modified. Never raises, never allocates - safe under the lock */

static OCI_Boolean OcilibLogApplyConfigUnlocked
(
    OCI_LogLevel                 level,
    OCI_LogCategory              categories,
    const OCI_Char              *output,
    OCI_LogHandler               handler,
    void                        *handler_ctx,
    OCI_LogHandlerContextDestroy handler_ctx_destroy
)
{
    FILE       *file       = NULL;
    OCI_Boolean file_owned = FALSE;

    if (level > OCI_LOG_LEVEL_TRACE)
    {
        return FALSE;
    }

    if (output && output[0])
    {
        if (OcilibLogNativeEquals(output, OCI_TEXT("STDERR")))
        {
            file = stderr;
        }
        else if (OcilibLogNativeEquals(output, OCI_TEXT("STDOUT")))
        {
            file = stdout;
        }
        else
        {
            file = OcilibLogOpenFile(output);

            if (!file)
            {
                return FALSE;
            }

            file_owned = TRUE;
        }
    }

    if (OcilibLogger.file && OcilibLogger.file_owned)
    {
        fclose(OcilibLogger.file);
    }

    void                        *previous_ctx     = OcilibLogger.handler_ctx;
    OCI_LogHandlerContextDestroy previous_destroy = OcilibLogger.handler_ctx_destroy;

    OcilibLogger.level               = level;
    OcilibLogger.categories          = categories;
    OcilibLogger.file                = file;
    OcilibLogger.file_owned          = file_owned;
    OcilibLogger.handler             = handler;
    OcilibLogger.handler_ctx         = handler_ctx;
    OcilibLogger.handler_ctx_destroy = handler_ctx_destroy;

    /* dispose under the lock: handlers are invoked under this same lock */

    if (previous_destroy && previous_ctx)
    {
        previous_destroy(previous_ctx);
    }

    OcilibLogger.output_path[0] = 0;

    if (output)
    {
        OCI_Size i = 0;

        while (i < OCI_SIZE_BUFFER && output[i])
        {
            OcilibLogger.output_path[i] = output[i];
            i++;
        }

        OcilibLogger.output_path[i] = 0;
    }

    /* successful configuration marks the logger initialized: creation must not re-seed over it */

    OcilibLogger.initialized = TRUE;

    return TRUE;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibLogInitializeUnlocked
 * --------------------------------------------------------------------------------------------- */

static OCI_Boolean OcilibLogInitializeUnlocked(void)
{
    if (OcilibLogger.ref_count > 0 || OcilibLogger.initialized)
    {
        OcilibLogger.ref_count++;
        return TRUE;
    }

    OcilibLogger.level               = OCI_LOG_LEVEL_NONE;
    OcilibLogger.categories          = OCI_LOG_CAT_ALL;
    OcilibLogger.file                = NULL;
    OcilibLogger.file_owned          = FALSE;
    OcilibLogger.initialized         = FALSE;
    OcilibLogger.output_path[0]      = 0;
    OcilibLogger.ref_count           = 0;
    OcilibLogger.handler             = NULL;
    OcilibLogger.handler_ctx         = NULL;
    OcilibLogger.handler_ctx_destroy = NULL;

    const char *level_str  = getenv("OCILIB_LOG_LEVEL");
    const char *cat_str    = getenv("OCILIB_LOG_CAT");
    const char *output_str = getenv("OCILIB_LOG_OUTPUT");

    OCI_LogLevel level = OCI_LOG_LEVEL_NONE;

    if (level_str && level_str[0])
    {
        if      (OcilibLogStrEquals(level_str, "ERROR")) level = OCI_LOG_LEVEL_ERROR;
        else if (OcilibLogStrEquals(level_str, "WARN"))  level = OCI_LOG_LEVEL_WARN;
        else if (OcilibLogStrEquals(level_str, "INFO"))  level = OCI_LOG_LEVEL_INFO;
        else if (OcilibLogStrEquals(level_str, "DEBUG")) level = OCI_LOG_LEVEL_DEBUG;
        else if (OcilibLogStrEquals(level_str, "TRACE")) level = OCI_LOG_LEVEL_TRACE;
    }

    if (level == OCI_LOG_LEVEL_NONE)
    {
        OcilibLogger.ref_count = 1;
        return TRUE;
    }

    OCI_LogCategory categories = OCI_LOG_CAT_ALL;

    if (cat_str)
    {
        char  cat_buf[128];
        char *token, *next;

        snprintf(cat_buf, sizeof(cat_buf), "%s", cat_str);
        categories = 0;

        for (token = cat_buf; token && *token; token = next)
        {
            next = strchr(token, ',');
            if (next) { *next = 0; next++; }
            while (*token == ' ') token++;
            if      (OcilibLogStrEquals(token, "LIB")) categories |= OCI_LOG_CAT_LIB;
            else if (OcilibLogStrEquals(token, "MEM")) categories |= OCI_LOG_CAT_MEM;
            else if (OcilibLogStrEquals(token, "OCI")) categories |= OCI_LOG_CAT_OCI;
            else if (OcilibLogStrEquals(token, "ALL")) categories |= OCI_LOG_CAT_ALL;
        }
    }

    /* seeding materializes into the same configuration the programmatic API applies;
       unset output defaults to stderr, unopenable file falls back to stderr */

    OCI_Char output_native[OCI_SIZE_BUFFER + 1];

    const OCI_Char *output = OCI_TEXT("STDERR");

    if (output_str && output_str[0])
    {
        OcilibStringMbcsToNative(output_str, output_native, OCI_SIZE_BUFFER);
        output = output_native;
    }

    if (!OcilibLogApplyConfigUnlocked(level, categories, output, NULL, NULL, NULL))
    {
        OcilibLogApplyConfigUnlocked(level, categories, OCI_TEXT("STDERR"), NULL, NULL, NULL);
    }

    OcilibLogger.ref_count = 1;

    return TRUE;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibLogInitialize
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibLogInitialize(void)
{
    OCI_Boolean res = FALSE;

    OcilibLogLock();

    res = OcilibLogInitializeUnlocked();

    OcilibLogUnlock();

    return res;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibLogCleanup
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibLogCleanup(void)
{
    OcilibLogLock();

    if (OcilibLogger.ref_count > 0)
    {
        OcilibLogger.ref_count--;
    }

    if (OcilibLogger.ref_count == 0 && OcilibLogger.initialized)
    {
        if (OcilibLogger.file && OcilibLogger.file_owned)
        {
            fclose(OcilibLogger.file);
        }

        if (OcilibLogger.handler_ctx_destroy && OcilibLogger.handler_ctx)
        {
            OcilibLogger.handler_ctx_destroy(OcilibLogger.handler_ctx);
        }

        OcilibLogger.file                = NULL;
        OcilibLogger.file_owned          = FALSE;
        OcilibLogger.handler             = NULL;
        OcilibLogger.handler_ctx         = NULL;
        OcilibLogger.handler_ctx_destroy = NULL;

        /* logger_mutex is intentionally not destroyed: see its declaration */

        OcilibLogger.initialized = FALSE;
    }

    OcilibLogUnlock();

    return TRUE;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibLogSetConfiguration
 * --------------------------------------------------------------------------------------------- */

/* no standard entry/exit trace macros here: logging the logging machinery is a recursion trap */

OCI_Boolean OcilibLogSetConfiguration
(
    OCI_LogConfig *config
)
{
    OCI_Context ctx = { NULL, "OCI_LogSetConfiguration", OCI_UNKNOWN, NULL };

    OCI_Boolean res;

    if (!config)
    {
        OcilibExceptionNullPointer(&ctx, OCI_UNKNOWN);
        return FALSE;
    }

    OcilibLogLock();

    res = OcilibLogApplyConfigUnlocked(config->level, config->categories,
                                       config->output, config->handler, config->handler_ctx,
                                       config->handler_ctx_destroy);

    OcilibLogUnlock();

    if (!res)
    {
        if (config->level > OCI_LOG_LEVEL_TRACE)
        {
            OcilibExceptionArgInvalidValue(&ctx, OCI_TEXT("OCI_LogConfig::level"), (OCI_UInt32) config->level);
        }
        else
        {
            OcilibExceptionFileOpen(&ctx, config->output);
        }
    }

    return res;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibLogGetThreadId
 * --------------------------------------------------------------------------------------------- */

/* --------------------------------------------------------------------------------------------- *
 * OcilibLogGetThreadId
 * --------------------------------------------------------------------------------------------- */

static OCI_UInt64 OcilibLogGetThreadId
(
    void
)
{
#if defined(_WIN32)
    /* the numeric OS thread id — the same one shown by debuggers/tools */
    return (OCI_UInt64) GetCurrentThreadId();
#else
    return (OCI_UInt64) (OCI_Size) pthread_self();
#endif
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibLogWrite
 * --------------------------------------------------------------------------------------------- */

void OcilibLogWrite
(
    OCI_LogCategory category,
    OCI_LogLevel    level,
    const char     *function,
    const OCI_Char *format,
    ...
)
{
    va_list args;

    OCI_Char message[OCILIB_LOG_BUFFER_SIZE];
    OCI_Char func_text[256];

    OCI_Int32 chars;

    /* Unlocked fast-path gate.
       Everything that touches the sinks below is done under the lock. */

    if (!OcilibLogIsEnabled(category, level))
    {
        return;
    }

    const OCI_UInt64 thread_id = OcilibLogGetThreadId();

    /* body and function name serve both the text sink and the handler */

    OcilibStringMbcsToNative(function ? function : "", func_text, OCILIB_LOG_COUNT(func_text));

    /* compose '<func>: <body>' once for both consumers */

    chars = OcilibLogSnprintf(message, OCILIB_LOG_COUNT(message), OCI_TEXT("%s: "), func_text);

    if (chars < 0 || (OCI_Size) chars >= OCILIB_LOG_COUNT(message))
    {
        chars      = 0;
        message[0] = 0;
    }

    va_start(args, format);
    chars = OcilibLogVsnprintf(message + chars, OCILIB_LOG_COUNT(message) - (OCI_Size) chars, format, args);
    va_end(args);

    if (chars < 0)
    {
        message[0] = 0;
    }

    OcilibLogLock();

    if (OcilibLogger.file)
    {
        OCI_Char prefix[OCILIB_LOG_PREFIX_SIZE];
        OCI_Char line[OCILIB_LOG_LINE_SIZE];

        OCI_Char level_text[16];
        OCI_Char cat_text[16];

        OCI_Int32 year = 0, month = 0, day = 0;
        OCI_Int32 hour = 0, min = 0, sec = 0, msec = 0;

        OcilibLogGetTime(&year, &month, &day, &hour, &min, &sec, &msec);

        OcilibStringMbcsToNative(OcilibLogGetLevelName(level),       level_text, OCILIB_LOG_COUNT(level_text));
        OcilibStringMbcsToNative(OcilibLogGetCategoryName(category), cat_text,   OCILIB_LOG_COUNT(cat_text));

        OcilibLogSnprintf(prefix, OCILIB_LOG_COUNT(prefix),
                          OCI_TEXT("%04d-%02d-%02d %02d:%02d:%02d.%03d [%s] [%s] [%llu] "),
                          year, month, day, hour, min, sec, msec,
                          level_text, cat_text,
                          thread_id);

        chars = OcilibLogSnprintf(line, OCILIB_LOG_COUNT(line), OCI_TEXT("%s%s\n"), prefix, message);

        if (chars < 0)
        {
            line[0] = 0;
        }

        OcilibLogFputs(line, OcilibLogger.file);
        fflush(OcilibLogger.file);
    }

    if (OcilibLogger.handler)
    {
        /* reuse the logger line struct: the handler runs under the lock, no reentrancy */

        OcilibLogger.message.level       = level;
        OcilibLogger.message.category    = category;
        OcilibLogger.message.thread_id   = thread_id;
        OcilibLogger.message.message     = message;
        OcilibLogger.message.message_len = (OCI_UInt32) OcilibLogStrlen(message);

        OcilibLogger.handler(OcilibLogger.handler_ctx, &OcilibLogger.message);
    }

    OcilibLogUnlock();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibLogFormatSigned
 * --------------------------------------------------------------------------------------------- */

OCI_Char * OcilibLogFormatSigned
(
    OCI_Char *buffer,
    OCI_Size  count,
    long long value
)
{
    if (buffer && count > 0)
    {
        OcilibLogSnprintf(buffer, count - 1, OCI_TEXT("%lld"), value);
        buffer[count - 1] = 0;
    }

    return buffer;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibLogFormatUnsigned
 * --------------------------------------------------------------------------------------------- */

OCI_Char * OcilibLogFormatUnsigned
(
    OCI_Char          *buffer,
    OCI_Size           count,
    unsigned long long value
)
{
    if (buffer && count > 0)
    {
        OcilibLogSnprintf(buffer, count - 1, OCI_TEXT("%llu"), value);
        buffer[count - 1] = 0;
    }

    return buffer;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibLogFormatPointer
 * --------------------------------------------------------------------------------------------- */

OCI_Char * OcilibLogFormatPointer
(
    OCI_Char   *buffer,
    OCI_Size    count,
    const void *value
)
{
    if (buffer && count > 0)
    {
        OcilibLogSnprintf(buffer, count - 1, OCI_TEXT("%p"), value);
        buffer[count - 1] = 0;
    }

    return buffer;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibLogFormatString
 * --------------------------------------------------------------------------------------------- */

OCI_Char * OcilibLogFormatString
(
    OCI_Char       *buffer,
    OCI_Size        count,
    const OCI_Char *value
)
{
    if (buffer && count > 0)
    {
        OCI_Size i = 0;

        if (NULL == value)
        {
            value = OCI_TEXT("(null)");
        }

        buffer[i++] = OCI_TEXT('"');

        while (i + 2 < count && value[i - 1])
        {
            buffer[i] = value[i - 1];
            i++;
        }

        buffer[i++] = OCI_TEXT('"');
        buffer[i]   = 0;
    }

    return buffer;
}
