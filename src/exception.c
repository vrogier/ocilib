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

#include "exception.h"

#include <stdio.h>

#include "error.h"
#include "macros.h"
#include "stringutils.h"
#include "oci/jsondom.h"

static const OCI_Char * TypeNames[OCI_IPC_COUNT] =
{
    OCI_TEXT("OCI_Boolean pointer"),
    OCI_TEXT("generic pointer"),
    OCI_TEXT("OCI_Int16 pointer"),
    OCI_TEXT("OCI_Int32 pointer"),
    OCI_TEXT("OCI_Int64 pointer"),
    OCI_TEXT("OCI_Double pointer"),
    OCI_TEXT("OCI_Float pointer"),
    OCI_TEXT("string pointer"),
    OCI_TEXT("function callback"),

    OCI_TEXT("Error handle"),
    OCI_TEXT("Environment handle"),
    OCI_TEXT("TypeInfo handle"),
    OCI_TEXT("Connection handle"),
    OCI_TEXT("Pool handle"),
    OCI_TEXT("Transaction handle"),
    OCI_TEXT("Statement handle"),
    OCI_TEXT("Resultset handle"),
    OCI_TEXT("Column handle"),
    OCI_TEXT("Date handle"),
    OCI_TEXT("Timestamp handle"),
    OCI_TEXT("Interval handle"),
    OCI_TEXT("Lob handle"),
    OCI_TEXT("File handle"),
    OCI_TEXT("Long handle"),
    OCI_TEXT("Object handle"),
    OCI_TEXT("Collection handle"),
    OCI_TEXT("Collection iterator handle"),
    OCI_TEXT("Collection element handle"),
    OCI_TEXT("Number handle"),
    OCI_TEXT("Hash Table handle"),
    OCI_TEXT("Bind handle"),
    OCI_TEXT("Ref handle"),
    OCI_TEXT("Direct Path handle"),
    OCI_TEXT("Subscription handle"),
    OCI_TEXT("Event handle"),
    OCI_TEXT("Array handle"),
    OCI_TEXT("Message handle"),
    OCI_TEXT("Enqueue handle"),
    OCI_TEXT("Dequeue handle"),
    OCI_TEXT("Agent handle"),
    OCI_TEXT("XmlType handle"),
    OCI_TEXT("Vector handle"),
    OCI_TEXT("SODA database handle"),
    OCI_TEXT("SODA collection handle"),
    OCI_TEXT("SODA document handle"),
    OCI_TEXT("SODA operation options handle"),
    OCI_TEXT("SODA collection cursor handle"),
    OCI_TEXT("SODA document cursor handle"),

    OCI_TEXT("Internal list handle"),
    OCI_TEXT("Internal list item handle"),
    OCI_TEXT("Internal array of bind handles"),
    OCI_TEXT("Internal define handle"),
    OCI_TEXT("Internal array of define handles"),
    OCI_TEXT("Internal hash entry handle"),
    OCI_TEXT("Internal array of hash entry handles"),
    OCI_TEXT("Internal hash value handle"),
    OCI_TEXT("Internal thread key handle"),
    OCI_TEXT("Internal Oracle date handle"),
    OCI_TEXT("Internal C time structure"),
    OCI_TEXT("Internal array of resultset handles"),
    OCI_TEXT("Internal array of PL/SQL sizes integers"),
    OCI_TEXT("Internal array of PL/SQL return codes integers"),
    OCI_TEXT("Internal server output handle"),
    OCI_TEXT("Internal array of indicator integers"),
    OCI_TEXT("Internal array of buffer length integers"),
    OCI_TEXT("Internal array of data buffers"),
    OCI_TEXT("Internal Long handle data buffer"),
    OCI_TEXT("Internal trace info structure"),
    OCI_TEXT("Internal array of direct path columns"),
    OCI_TEXT("Internal array of batch error objects"),
    OCI_TEXT("Internal statement array"),
    OCI_TEXT("JSON handle"),
    OCI_TEXT("JSON node handle"),
    OCI_TEXT("Sharding key handle"),
    OCI_TEXT("Authentication information handle")
};

#if defined(OCI_CHARSET_WIDE) && !defined(_MSC_VER)

static const OCI_Char * ErrorMessages[OCI_ERR_COUNT] =
{
    OCI_TEXT("No error"),
    OCI_TEXT("OCILIB has not been initialized"),
    OCI_TEXT("Cannot load OCI shared library (%ls)"),
    OCI_TEXT("Cannot load OCI symbols from shared library"),
    OCI_TEXT("OCILIB has not been initialized in multi threaded mode"),
    OCI_TEXT("Memory allocation failure (type %ls, size : %zu)"),
    OCI_TEXT("Feature not available (%ls) "),
    OCI_TEXT("A null %ls has been provided"),
    OCI_TEXT("Oracle data type (sql code %d) not supported for this operation "),
    OCI_TEXT("Unknown identifier %c while parsing SQL"),
    OCI_TEXT("Unknown argument %d while retrieving data"),
    OCI_TEXT("Index %d out of bounds"),
    OCI_TEXT("Found %d non freed %ls"),
    OCI_TEXT("Maximum number of binds (%d) already reached"),
    OCI_TEXT("Object attribute '%ls' not found"),
    OCI_TEXT("The integer parameter value must be at least %d"),
    OCI_TEXT("Elements are not compatible"),
    OCI_TEXT("The statement must be %ls to perform this operation"),
    OCI_TEXT("The statement is not scrollable"),
    OCI_TEXT("Name or position '%ls' already binded to the statement"),
    OCI_TEXT("Invalid new size for bind arrays (initial %d, current %d, new %d)"),
    OCI_TEXT("Column '%ls' not find in table '%ls'"),
    OCI_TEXT("Unable to perform this operation on a %ls direct path process"),
    OCI_TEXT("Cannot create OCI environment"),
    OCI_TEXT("Name or position '%ls' previously binded with different data type"),
    OCI_TEXT("Object '%ls' type does not match the requested object type"),
    OCI_TEXT("Item '%ls' (type %d)  not found"),
    OCI_TEXT("Argument '%ls' : Invalid value %d"),
    OCI_TEXT("Binding '%ls': Passing non NULL host variable is not allowed when bind allocation mode is internal"),
    OCI_TEXT("Found %d non freed allocated bytes"),
    OCI_TEXT("Mutex failure"),
    OCI_TEXT("Invalid combination: %ls"),
    OCI_TEXT("Output buffer too small: %d characters required (terminating NUL excluded)")
};

#else

static const OCI_Char * ErrorMessages[OCI_ERR_COUNT] =
{
    OCI_TEXT("No error"),
    OCI_TEXT("OCILIB has not been initialized"),
    OCI_TEXT("Cannot load OCI shared library (%s)"),
    OCI_TEXT("Cannot load OCI symbols from shared library"),
    OCI_TEXT("OCILIB has not been initialized in multi threaded mode"),
    OCI_TEXT("Memory allocation failure (type %s, size : %zu)"),
    OCI_TEXT("Feature not available (%s) "),
    OCI_TEXT("A null %s has been provided"),
    OCI_TEXT("Oracle data type (sql code %d) not supported for this operation "),
    OCI_TEXT("Unknown identifier %c while parsing SQL : "),
    OCI_TEXT("Unknown argument %d while retrieving data"),
    OCI_TEXT("Index %d out of bounds"),
    OCI_TEXT("Found %d non freed %s"),
    OCI_TEXT("Maximum number of binds (%d) already reached"),
    OCI_TEXT("Object attribute '%s' not found"),
    OCI_TEXT("The integer parameter value must be at least %d"),
    OCI_TEXT("Elements are not compatible"),
    OCI_TEXT("The statement must be %s to perform this operation"),
    OCI_TEXT("The statement is not scrollable"),
    OCI_TEXT("Name or position '%s' already binded to the statement"),
    OCI_TEXT("Invalid new size for bind arrays (initial %d, current %d, new %d)"),
    OCI_TEXT("Column '%s' not find in table '%s'"),
    OCI_TEXT("Unable to perform this operation on a %s direct path process"),
    OCI_TEXT("Cannot create OCI environment"),
    OCI_TEXT("Name or position '%s' previously binded with different datatype"),
    OCI_TEXT("Object '%s' type does not match the requested object type"),
    OCI_TEXT("Item '%s' (type %d)  not found"),
    OCI_TEXT("Argument '%s' : Invalid value %d"),
    OCI_TEXT("Binding '%s': Passing non NULL host variable is not allowed when bind allocation mode is internal"),
    OCI_TEXT("Found %d non freed allocated bytes"),
    OCI_TEXT("Mutex failure"),
    OCI_TEXT("Invalid combination: %s"),
    OCI_TEXT("Output buffer too small: %d characters required (terminating NUL excluded)")
};

#endif

static const OCI_Char * OracleFeatures[OCI_FEATURE_COUNT] =
{
    OCI_TEXT("Oracle 9.0 support for Unicode data"),
    OCI_TEXT("Oracle 9.0 Timestamps and Intervals"),
    OCI_TEXT("Oracle 9.2 Direct path date caching"),
    OCI_TEXT("Oracle 9.2 Statement caching"),
    OCI_TEXT("Oracle 10g R1 LOBs size extensions"),
    OCI_TEXT("Oracle 10g R2 Database change notification"),
    OCI_TEXT("Oracle 10g R2 remote database startup/shutdown"),
    OCI_TEXT("Oracle 10g R2 High Availability"),
    OCI_TEXT("Oracle 12c R1 PL/SQL extended support"),
    OCI_TEXT("Oracle 8.1 multihreading support"),
    OCI_TEXT("Oracle 23ai Vectors support"),
    OCI_TEXT("Oracle 18.1 SODA support"),
    OCI_TEXT("Oracle 21.1 JSON support"),
    OCI_TEXT("Oracle 19.4 client-side secure notification mode"),
    OCI_TEXT("Oracle 12c R2 sharding support"),
    OCI_TEXT("Oracle 23.7 sparse vectors support"),
    OCI_TEXT("Oracle 23ai SQL BOOLEAN support"),
    OCI_TEXT("Oracle 23.6 string-indexed collections support"),
    OCI_TEXT("Oracle 19.13 token-based authentication")
};

typedef struct StatementState
{
    OCI_Int32       state;
    const OCI_Char *name;
} StatementState;

static const StatementState StatementStates[OCI_STMT_STATES_COUNT] =
{
    { OCI_STMT_CLOSED,    OCI_TEXT("closed")         },
    { OCI_STMT_PARSED,    OCI_TEXT("parsed")         },
    { OCI_STMT_PREPARED,  OCI_TEXT("prepared")       },
    { OCI_STMT_DESCRIBED, OCI_TEXT("described")      },
    { OCI_STMT_EXECUTED,  OCI_TEXT("executed")       }
};

static const OCI_Char * DirPathStates[OCI_DPS_COUNT] =
{
    OCI_TEXT("non prepared"),
    OCI_TEXT("prepared"),
    OCI_TEXT("converted"),
    OCI_TEXT("terminated")
};

static const OCI_Char * HandleNames[OCI_HDLE_COUNT] =
{
    OCI_TEXT("OCI handle"),
    OCI_TEXT("OCI descriptors"),
    OCI_TEXT("OCI Object handles")
};

#define EXCEPTION_IMPL(err_code, ...)                       \
                                                            \
        OCI_Error *err = OcilibExceptionGetError(ctx->env); \
        if (err)                                            \
        {                                                   \
            OCI_Char message[512];                          \
            OcilibStringFormat                              \
            (                                               \
    message, osizeof(message) - (OCI_Size)1,                \
    ErrorMessages[err_code],                                \
    __VA_ARGS__                                             \
            );                                              \
                                                            \
            OcilibErrorSet                                  \
            (                                               \
    err,                                                    \
    OCI_ERR_TYPE_ERROR,                                     \
    OCI_ERR_CAT_LIB,                                        \
    (OCI_Int32)(err_code),                                  \
    ctx->source_ptr,                                        \
    ctx->source_type,                                       \
    ctx->location,                                          \
    message,                                                \
    0                                                       \
            );                                              \
                                                            \
            OcilibExceptionCallHandler(err);                \
        }                                                   \


#define EXCEPTION_IMPL_NO_ARGS(err_code)                    \
                                                            \
        OCI_Error *err = OcilibExceptionGetError(ctx->env); \
        if (err)                                            \
        {                                                   \
            OCI_Char message[512];                          \
            OcilibStringFormat                              \
            (                                               \
    message,                                                \
    osizeof(message) - (OCI_Size)1,                         \
    OCI_TEXT("%s"),                                         \
    ErrorMessages[err_code]                                 \
            );                                              \
                                                            \
            OcilibErrorSet                                  \
            (                                               \
    err,                                                    \
    OCI_ERR_TYPE_ERROR,                                     \
    OCI_ERR_CAT_LIB,                                        \
    (OCI_Int32)(err_code),                                  \
    ctx->source_ptr,                                        \
    ctx->source_type,                                       \
    ctx->location,                                          \
    message,                                                \
    0                                                       \
            );                                              \
                                                            \
            OcilibExceptionCallHandler(err);                \
        }                                                   \


/* --------------------------------------------------------------------------------------------- *
 * OcilibExceptionGetError
 * --------------------------------------------------------------------------------------------- */

OCI_Error * OcilibExceptionGetError
(
    OCI_Environment *env
)
{
    return OcilibErrorGet(env, TRUE, TRUE);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibExceptionCallHandler
 * --------------------------------------------------------------------------------------------- */

static void OcilibExceptionCallHandler
(
    OCI_Error *err
)
{
    if (err)
    {
        OCI_LogCategory log_cat = OCI_LOG_CAT_LIB;
        OCI_LogLevel    level   = OCI_LOG_ERROR;
        const OCI_Char *label   = OCI_TEXT("OCILIB");
        const OCI_Char *type    = OCI_TEXT("error");

        switch (err->category)
        {
            case OCI_ERR_CAT_OCI:
            {
                log_cat = OCI_LOG_CAT_LIB;
                label   = OCI_TEXT("OCI");
                break;
            }
            case OCI_ERR_CAT_JZN:
            {
                log_cat = OCI_LOG_CAT_LIB;
                label   = OCI_TEXT("JZN");
                break;
            }
            case OCI_ERR_CAT_LIB:
            default:
            {
                log_cat = OCI_LOG_CAT_LIB;
                label   = OCI_TEXT("OCILIB");
                break;
            }
        }

        if (OCI_ERR_TYPE_WARNING == err->type)
        {
            level = OCI_LOG_WARN;
            type  = OCI_TEXT("warning");
        }

        OCILIB_LOG_WITH_FUNC(__func__, log_cat, level,
                             OCI_TEXT("%s: %s %s %d: %s"),
                             err->location ? err->location : OCI_TEXT(""),
                             label, type,
                             (OCI_Int32) err->code,
                             err->message ? err->message : OCI_TEXT(""));

        err->active = TRUE;

        if (err->env != NULL && err->env->error_handler != NULL)
        {
            err->env->error_handler(err->env->error_handler_ctx, err);
        }

        err->active = FALSE;
    }
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibExceptionOCI
 * --------------------------------------------------------------------------------------------- */

void OcilibExceptionJson
(
    OCI_Context *ctx,
    JsonDomDoc  *jdoc
)
{
    OCI_Error *err = OcilibExceptionGetError(ctx->env);
    if (err && jdoc)
    {
        sword    jerr                    = 0;
        char    *msg                     = NULL;
        OCI_Char buffer[OCI_SIZE_BUFFER] = OCI_TEXT("");

        if (jdoc->mthds_jznDomDoc && jdoc->mthds_jznDomDoc->jznDomGetError)
        {
            msg = (char*) jdoc->mthds_jznDomDoc->jznDomGetError(jdoc, &jerr, TRUE);
        }

        if (NULL != msg && 0 != *msg)
        {
            OCI_Size len = min(strlen(msg), (OCI_Size)OCI_SIZE_BUFFER - 1);
            OcilibStringMbcsToNative((const char *)msg, buffer, len);
        }
        else
        {
            OcilibStringFormat(buffer, osizeof(buffer) - (OCI_Size)1,
                               OCI_TEXT("JSON DOM error [%d]"), (OCI_Int32)jerr);
        }

        OcilibErrorSet(err, OCI_ERR_TYPE_ERROR, OCI_ERR_CAT_JZN, (OCI_ErrorCode)jerr,
                       ctx->source_ptr, ctx->source_type, ctx->location,
                       buffer, (OCI_UInt32)0);

        OcilibExceptionCallHandler(err);
    }
}

void OcilibExceptionOCI
(
    OCI_Context *ctx,
    OCIError   * oci_err,
    sword        call_ret
)
{
    const OCI_Boolean warning           = OCI_SUCCESS_WITH_INFO == call_ret;
    const OCI_Boolean report_diagnostic = !warning || (NULL != ctx->env && ctx->env->warnings_on);
    OCI_Error        *err               = report_diagnostic ? OcilibExceptionGetError(ctx->env) : NULL;

    if (err)
    {
        sb4       err_code                = 0;
        OCI_Char  buffer[OCI_SIZE_BUFFER] = OCI_TEXT("");
        OCI_Int32 err_size                = (OCI_Int32)OCI_SIZE_BUFFER* (OCI_Int32)sizeof(OCI_Char);

        dbtext * err_msg = (dbtext *) (buffer);

        buffer[0] = 0;

        ctx->env->api->OCIErrorGet((dvoid *)oci_err, (ub4)1, (OraText *)NULL, &err_code,
                                   (OraText *)err_msg, (ub4)err_size, (ub4)OCI_HTYPE_ERROR);

        if (err_code == 0 && err_msg[0] == 0)
        {
            /* for some OCI call might return an error but OCIErrorGet() not giving more
             * information. thus let's provide a message in this case known OCI errors */

            switch (call_ret)
            {
                case OCI_SUCCESS:
                    ostrcpy(buffer, OCI_TEXT("Oracle Client error: OCI_SUCCESS"));
                    break;
                case OCI_SUCCESS_WITH_INFO:
                    ostrcpy(buffer, OCI_TEXT("Oracle Client error: OCI_SUCCESS_WITH_INFO"));
                    break;
                case OCI_ERROR:
                    ostrcpy(buffer, OCI_TEXT("Oracle Client error: OCI_ERROR"));
                    break;
                case OCI_INVALID_HANDLE:
                    ostrcpy(buffer, OCI_TEXT("Oracle Client error: OCI_INVALID_HANDLE"));
                    break;
                case OCI_NEED_DATA:
                    ostrcpy(buffer, OCI_TEXT("Oracle Client error: OCI_NEED_DATA"));
                    break;
                case OCI_STILL_EXECUTING:
                    ostrcpy(buffer, OCI_TEXT("Oracle Client error: OCI_STILL_EXECUTING"));
                    break;
                default:
                    OcilibStringFormat(buffer, osizeof(buffer) - (OCI_Size)1,
                                       OCI_TEXT("Oracle Client error: OCI error code [%d]"), call_ret);
                    break;
            }
        }

        OcilibErrorSet
        (
            err,
            (warning ? OCI_ERR_TYPE_WARNING : OCI_ERR_TYPE_ERROR),
            OCI_ERR_CAT_OCI,
            (OCI_ErrorCode)err_code,
            ctx->source_ptr,
            ctx->source_type,
            ctx->location,
            buffer,
            0
        );

        OcilibExceptionCallHandler(err);
    }
}

#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-nonliteral"
#endif

/* --------------------------------------------------------------------------------------------- *
 * OcilibExceptionNotInitialized
 * --------------------------------------------------------------------------------------------- */

void OcilibExceptionNotInitialized
(
    OCI_Context* ctx
)
{
    EXCEPTION_IMPL_NO_ARGS(OCI_ERR_NOT_INITIALIZED);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibExceptionLoadingShareLib
 * --------------------------------------------------------------------------------------------- */

void OcilibExceptionLoadingSharedLib
(
    OCI_Context* ctx
)
{
#ifdef OCI_IMPORT_RUNTIME

    EXCEPTION_IMPL(OCI_ERR_LOADING_SHARED_LIB, OCI_DL_NAME);
#else

    OCI_NOT_USED(ctx);

#endif
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibExceptionLoadingSymbols
 * --------------------------------------------------------------------------------------------- */

void OcilibExceptionLoadingSymbols
(
    OCI_Context* ctx
)
{
    EXCEPTION_IMPL_NO_ARGS(OCI_ERR_LOADING_SYMBOLS);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibExceptionNotMultithreaded
 * --------------------------------------------------------------------------------------------- */

void OcilibExceptionNotMultithreaded
(
    OCI_Context* ctx
)
{
    EXCEPTION_IMPL_NO_ARGS(OCI_ERR_MULTITHREADED);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibExceptionMutex
 * --------------------------------------------------------------------------------------------- */

void OcilibExceptionMutex
(
    OCI_Context* ctx
)
{
    EXCEPTION_IMPL_NO_ARGS(OCI_ERR_MUTEX);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibExceptionNullPointer
 * --------------------------------------------------------------------------------------------- */

void OcilibExceptionNullPointer
(
    OCI_Context   * ctx,
    OCI_PointerType type
)
{
    EXCEPTION_IMPL(OCI_ERR_NULL_POINTER, TypeNames[type]);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibExceptionMemory
 * --------------------------------------------------------------------------------------------- */

void OcilibExceptionMemory
(
    OCI_Context   * ctx,
    OCI_PointerType type,
    OCI_Size        nb_bytes
)
{
    EXCEPTION_IMPL(OCI_ERR_MEMORY, TypeNames[type], nb_bytes);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibExceptionNotAvailable
 * --------------------------------------------------------------------------------------------- */

void OcilibExceptionNotAvailable
(
    OCI_Context* ctx,
    OCI_Int32    feature
)
{
    EXCEPTION_IMPL(OCI_ERR_NOT_AVAILABLE, OracleFeatures[feature - 1]);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibExceptionInvalidCombination
 * --------------------------------------------------------------------------------------------- */

void OcilibExceptionInvalidCombination
(
    OCI_Context   * ctx,
    const OCI_Char* detail
)
{
    EXCEPTION_IMPL(OCI_ERR_INVALID_COMBINATION, detail);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibExceptionBufferTooSmall
 * --------------------------------------------------------------------------------------------- */

void OcilibExceptionBufferTooSmall
(
    OCI_Context* ctx,
    OCI_Int32    required
)
{
    EXCEPTION_IMPL(OCI_ERR_BUFFER_TOO_SMALL, required);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibExceptionDatatypeNotSupported
 * --------------------------------------------------------------------------------------------- */

void OcilibExceptionDatatypeNotSupported
(
    OCI_Context* ctx,
    OCI_Int32    code
)
{
    EXCEPTION_IMPL(OCI_ERR_DATATYPE_NOT_SUPPORTED, code);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibExceptionParsingError
 * --------------------------------------------------------------------------------------------- */

void OcilibExceptionParsingToken
(
    OCI_Context* ctx,
    OCI_Char     token
)
{
    EXCEPTION_IMPL(OCI_ERR_PARSE_TOKEN, token);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibExceptionMappingArgument
 * --------------------------------------------------------------------------------------------- */

void OcilibExceptionMappingArgument
(
    OCI_Context* ctx,
    OCI_Int32    arg
)
{
    EXCEPTION_IMPL(OCI_ERR_MAP_ARGUMENT, arg);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibExceptionOutOfBounds
 * --------------------------------------------------------------------------------------------- */

void OcilibExceptionOutOfBounds
(
    OCI_Context* ctx,
    OCI_Int32    value
)
{
    EXCEPTION_IMPL(OCI_ERR_OUT_OF_BOUNDS, value);
}

/* --------------------------------------------------------------------------------------------- *
* OcilibExceptionUnfreedData
* --------------------------------------------------------------------------------------------- */

void OcilibExceptionUnfreedData
(
    OCI_Context* ctx,
    OCI_Int32    type_elem,
    OCI_Int32    nb_elem
)
{
    EXCEPTION_IMPL(OCI_ERR_UNFREED_DATA, nb_elem, HandleNames[type_elem - 1]);
}

/* --------------------------------------------------------------------------------------------- *
* OcilibExceptionUnfreedBytes
* --------------------------------------------------------------------------------------------- */

void OcilibExceptionUnfreedBytes
(
    OCI_Context* ctx,
    OCI_UInt64   nb_bytes
)
{
    EXCEPTION_IMPL(OCI_ERR_UNFREED_BYTES, nb_bytes);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibExceptionRuntimeLoading
 * --------------------------------------------------------------------------------------------- */

void OcilibExceptionMaxBind
(
    OCI_Context* ctx
)
{
    EXCEPTION_IMPL(OCI_ERR_MAX_BIND, OCI_BIND_MAX);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibExceptionAttributeNotFound
 * --------------------------------------------------------------------------------------------- */

void OcilibExceptionAttributeNotFound
(
    OCI_Context   * ctx,
    const OCI_Char *attr
)
{
    EXCEPTION_IMPL(OCI_ERR_ATTR_NOT_FOUND, attr);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibExceptionMinimumValue
 * --------------------------------------------------------------------------------------------- */

void OcilibExceptionMinimumValue
(
    OCI_Context* ctx,
    OCI_Int32    min
)
{
    EXCEPTION_IMPL(OCI_ERR_MIN_VALUE, min);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibExceptionTypeNotCompatible
 * --------------------------------------------------------------------------------------------- */

void OcilibExceptionTypeNotCompatible
(
    OCI_Context* ctx
)
{
    EXCEPTION_IMPL_NO_ARGS(OCI_ERR_NOT_COMPATIBLE);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibExceptionStatementState
 * --------------------------------------------------------------------------------------------- */

void OcilibExceptionStatementState
(
    OCI_Context* ctx,
    OCI_Int32    state
)
{
    OCI_Int32 i = 0, index = 0;

    for (; i < OCI_STMT_STATES_COUNT; i++)
    {
        if (state == StatementStates[i].state)
        {
            index = i;
            break;
        }
    }

    EXCEPTION_IMPL(OCI_ERR_STMT_STATE, StatementStates[index].name);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibExceptionStatementNotScrollable
 * --------------------------------------------------------------------------------------------- */

void OcilibExceptionStatementNotScrollable
(
    OCI_Context* ctx
)
{
    EXCEPTION_IMPL_NO_ARGS(OCI_ERR_STMT_NOT_SCROLLABLE);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibExceptionBindAlreadyUsed
 * --------------------------------------------------------------------------------------------- */

void OcilibExceptionBindAlreadyUsed
(
    OCI_Context    * ctx,
    const OCI_Char * bind
)
{
    EXCEPTION_IMPL(OCI_ERR_BIND_ALREADY_USED, bind);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibExceptionBindArraySize
 * --------------------------------------------------------------------------------------------- */

void OcilibExceptionBindArraySize
(
    OCI_Context* ctx,
    OCI_UInt32   maxsize,
    OCI_UInt32   cursize,
    OCI_UInt32   newsize
)
{
    EXCEPTION_IMPL(OCI_ERR_BIND_ARRAY_SIZE, maxsize, cursize, newsize);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibExceptionDirPathColNotFound
 * --------------------------------------------------------------------------------------------- */

void OcilibExceptionDirPathColNotFound
(
    OCI_Context    * ctx,
    const OCI_Char * column,
    const OCI_Char  *table
)
{
    EXCEPTION_IMPL(OCI_ERR_COLUMN_NOT_FOUND, column, table);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibExceptionDirPathState
 * --------------------------------------------------------------------------------------------- */

void OcilibExceptionDirPathState
(
    OCI_Context* ctx,
    OCI_Int32    state
)
{
    EXCEPTION_IMPL(OCI_ERR_DIRPATH_STATE, DirPathStates[state - 1]);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibExceptionOCIEnvironment
 * --------------------------------------------------------------------------------------------- */

void OcilibExceptionOCIEnvironment
(
    OCI_Context* ctx
)
{
    EXCEPTION_IMPL_NO_ARGS(OCI_ERR_CREATE_OCI_ENVIRONMENT);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibExceptionRebindBadDatatype
 * --------------------------------------------------------------------------------------------- */

void OcilibExceptionRebindBadDatatype
(
    OCI_Context    * ctx,
    const OCI_Char * bind
)
{
    EXCEPTION_IMPL(OCI_ERR_REBIND_BAD_DATATYPE, bind);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibExceptionTypeInfoWrongType
 * --------------------------------------------------------------------------------------------- */

void OcilibExceptionTypeInfoWrongType
(
    OCI_Context    * ctx,
    const OCI_Char * name
)
{
    EXCEPTION_IMPL(OCI_ERR_TYPEINFO_DATATYPE, name);
}

/* --------------------------------------------------------------------------------------------- *
* OcilibExceptionItemNotFound
* --------------------------------------------------------------------------------------------- */

void OcilibExceptionItemNotFound
(
    OCI_Context   * ctx,
    const OCI_Char *name,
    OCI_PointerType type
)
{
    EXCEPTION_IMPL(OCI_ERR_ITEM_NOT_FOUND, name, type);
}

/* --------------------------------------------------------------------------------------------- *
* OcilibExceptionArgInvalidValue
* --------------------------------------------------------------------------------------------- */

void OcilibExceptionArgInvalidValue
(
    OCI_Context   * ctx,
    const OCI_Char *name,
    OCI_UInt32      value
)
{
    EXCEPTION_IMPL(OCI_ERR_ARG_INVALID_VALUE, name, value);
}

/* --------------------------------------------------------------------------------------------- *
* OcilibExceptionExternalBindingNotAllowed
* --------------------------------------------------------------------------------------------- */

void OcilibExceptionExternalBindingNotAllowed
(
    OCI_Context   * ctx,
    const OCI_Char *bind
)
{
    EXCEPTION_IMPL(OCI_ERR_BIND_EXTERNAL_NOT_ALLOWED, bind);
}

#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif
