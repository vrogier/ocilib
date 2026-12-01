#pragma once

#define _SILENCE_TR1_NAMESPACE_DEPRECATION_WARNING

#include "gtest/gtest.h"

#include <array>
#include <vector>
#include <string>
#include <algorithm>
#include <atomic>

#define OCILIBPP_DEBUG_MEMORY_ENABLED
#define OCILIBPP_DEBUG_MEMORY_THROW

#include <ocilib.hpp>

#ifdef OCI_CHARSET_WIDE
    #define TO_STRING std::to_wstring
    using String = std::wstring;
    #define osprintf wsprintf
    #define ostrlen wcslen
#else
    #define TO_STRING std::to_string
    using String = std::string;
    #define osprintf sprintf
    #define ostrlen strlen
#endif

#ifdef _MSC_VER
#  define OCI_API __stdcall
#endif

#include "../include/ocilib.h"

/* Test configuration — loaded once at startup in main.cpp from these
   environment variables (all required; OCILIB_TEST_HOME and
   OCILIB_TEST_SUBSCR_ADDR may be set empty):
     OCILIB_TEST_DB       connection string  (e.g. localhost:1523/FREEPDB1)
     OCILIB_TEST_USR      application user
     OCILIB_TEST_PWD      application user password
     OCILIB_TEST_SYS_USR  sysdba user
     OCILIB_TEST_SYS_PWD  sysdba password
     OCILIB_TEST_HOME     Oracle client library dir ('' = PATH lookup)
     OCILIB_TEST_SUBSCR_ADDR  notification callback IP address ('' = let OCI
                          pick; set it when the DB server cannot reach the
                          auto-detected address, e.g. server in a container) */
extern const OCI_Char* DBS;
extern const OCI_Char* USR;
extern const OCI_Char* PWD;
extern const OCI_Char* SYS_USR;
extern const OCI_Char* SYS_PWD;
extern const OCI_Char* HOME;
extern const OCI_Char* SUBSCR_ADDR;
#define PWD_WRONG OCI_TEXT("pwd_wrong")
#define ARRAY_SIZE 10
#define STRING_SIZE 20

#include "mutex"

using Mutex = std::recursive_mutex;
using Guard = std::lock_guard<::Mutex>;

struct Error
{
    OCI_ErrorCode Code;
    OCI_ErrorCategory Category;
};

using Errors = std::vector<Error>;

struct Context
{
    Errors Errs;
    ::Mutex Lock;
};


#ifndef _WINDOWS
#include <unistd.h>
#define Sleep(x) usleep(x * 1000);
#endif

void ExecDML(String dml);
String ToUpper(String str);

/* Authentication adapters: build a temporary OCI_AuthInfo with user/pwd
   credentials around the new handle-based creation APIs. Auth material is
   consumed during the creation calls, so the handle can be freed right
   after. */
OCI_Environment * GetEnvironment(OCI_ErrorHandler err_handler);
OCI_AuthInfo * GetAuthInfo();
OCI_AuthInfo * CreateAuthInfo(OCI_Environment* env);
OCI_Environment * GetSpecificEnvironment(OCI_ErrorHandler err_handler, OCI_UInt32 version, OCI_EnvMode mode = OCI_ENV_DEFAULT);
ocilib::Environment& GetEnvironmentCpp();

/* Known Oracle client defect: OCISodaOperKeysSet crashes inside the Oracle
   client library in UTF-16 (OCI_CHARSET_WIDE) environments - even with an
   empty key list - on all tested client versions (21c to 23ai). Multi-key
   SODA operations are therefore unusable in wide builds; tests exercising
   them are skipped there. */
#ifdef OCI_CHARSET_WIDE
#define SKIP_SODA_MULTIKEY_IF_WIDE() do { SkipTest("OCISodaOperKeysSet crashes in UTF-16 environments (Oracle client defect)"); return; } while (0)
#else
#define SKIP_SODA_MULTIKEY_IF_WIDE() ((void)0)
#endif

/* Known Oracle client issue: in UTF-16 (OCI_CHARSET_WIDE) environments,
   OCIVectorToText from clients >= 23.7 only writes as many bytes as there
   are characters, so vector to text returns the first half of the text */
inline String ExpectedVectorText(OCI_Environment* env, const String& text)
{
#ifdef OCI_CHARSET_WIDE
    if (OCI_EnvironmentGetOCIRuntimeVersion(env) >= OCI_23_7)
    {
        return text.substr(0, text.size() / 2);
    }
#else
    (void) env;
#endif
    return text;
}

