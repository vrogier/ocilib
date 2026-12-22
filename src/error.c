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

#include "error.h"
#include "atomic.h"
#include "handle.h"

#include "macros.h"
#include "mutex.h"
#include "once.h"
#include "stringutils.h"
#include "threadkey.h"

/* upper bound preventing overflow of the length arithmetic and cached capacities */

#define OCI_ERR_TEXT_MAX_LEN ((OCI_Size) 65536)

static OCI_ThreadKey *error_tss;
static OCI_Once      error_tss_once         = OCI_ONCE_INIT;
static OCI_Boolean   error_tss_status       = FALSE;
static OCI_Mutex    *error_registry_mutex   = NULL;
static OCI_Boolean   error_registry_status  = FALSE;
static OCI_Error *error_registry_head       = NULL;

#ifdef OCILIB_THREAD_LOCAL

/* per-thread cache of the key value, avoids OcilibOnceRun() + OcilibThreadKeyGet() on every call */
OCILIB_THREAD_LOCAL OCI_Error *OcilibErrorTls = NULL;

#endif

/* --------------------------------------------------------------------------------------------- *
 * OcilibErrorTssDtor
 * --------------------------------------------------------------------------------------------- */

static void OcilibErrorTssDtor
(
    void* value
)
{
    if (value != NULL)
    {
#ifdef OCILIB_THREAD_LOCAL

        if (OcilibErrorTls == value)
        {
            OcilibErrorTls = NULL;
        }

#endif

        OcilibErrorFree((OCI_Error*)value);
    }
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibErrorTssCreate
 * --------------------------------------------------------------------------------------------- */

static void OcilibErrorTssCreate
(
    void
)
{
    error_registry_mutex   = OcilibMutexCreate(FALSE);
    error_registry_status  = (NULL != error_registry_mutex);
    error_tss              = OcilibThreadKeyCreate(OcilibErrorTssDtor);
    error_tss_status       = (NULL != error_tss);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibErrorInitialize
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibErrorInitialize
(
    void
)
{
    OcilibOnceRun(&error_tss_once, OcilibErrorTssCreate);

    return error_tss_status && error_registry_status;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibErrorRegistryAdd
 * --------------------------------------------------------------------------------------------- */

static void OcilibErrorRegistryAdd
(
    OCI_Error* err
)
{
    if (error_registry_status)
    {
        OcilibMutexLock(error_registry_mutex);

        err->registry_next = error_registry_head;
        error_registry_head = err;

        OcilibMutexUnlock(error_registry_mutex);
    }
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibErrorRegistryRemove
 * --------------------------------------------------------------------------------------------- */

static void OcilibErrorRegistryRemove
(
    OCI_Error* err
)
{
    if (error_registry_status)
    {
        OcilibMutexLock(error_registry_mutex);

        OCI_Error** current = &error_registry_head;

        while (*current != NULL)
        {
            if (*current == err)
            {
                *current = err->registry_next;
                break;
            }

            current = &(*current)->registry_next;
        }

        err->registry_next = NULL;

        OcilibMutexUnlock(error_registry_mutex);
    }
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibErrorCreate
 * --------------------------------------------------------------------------------------------- */

OCI_Error* OcilibErrorCreate
(
    OCI_Environment* env
)
{
    OCI_Error* err = (OCI_Error*)calloc(1, sizeof(OCI_Error));

    if (err != NULL)
    {
        if (error_tss_status && error_registry_status)
        {
            err->source_ptr = NULL;

            OcilibAtomicStore((void**) &err->env, env);

            err->htype = OCI_IPC_ERROR;

            OcilibErrorRegistryAdd(err);
        }
        else
        {
            free(err);
            err = NULL;
        }
    }

    return err;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibErrorFreeBuffers
 * --------------------------------------------------------------------------------------------- */

void OcilibErrorFreeBuffers
(
    OCI_Error* err
)
{
    if (NULL != err)
    {
        free(err->message);
        free(err->location);
        free(err->source);

        err->message  = NULL;
        err->location = NULL;
        err->source   = NULL;

        err->message_len  = 0;
        err->location_len = 0;
        err->source_len   = 0;
    }
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibErrorFree
 * --------------------------------------------------------------------------------------------- */

void OcilibErrorFree
(
    OCI_Error* err
)
{
    if (NULL != err)
    {
        OcilibErrorRegistryRemove(err);
        OcilibErrorFreeBuffers(err);

        free(err);
    }
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibErrorReset
 * --------------------------------------------------------------------------------------------- */

void OcilibErrorReset
(
    OCI_Error* err
)
{
    if (err && OCI_UNKNOWN != err->type)
    {
        err->active      = FALSE;
        err->source_ptr  = NULL;
        err->source_type = OCI_UNKNOWN;
        err->type        = OCI_UNKNOWN;
        err->category    = OCI_UNKNOWN;
        err->code        = 0;
        err->row         = 0;

        if (NULL != err->message)
        {
            err->message[0] = 0;
        }

        if (NULL != err->location)
        {
            err->location[0] = 0;
        }

        if (NULL != err->source)
        {
            err->source[0] = 0;
        }
    }
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibErrorReserve
 * --------------------------------------------------------------------------------------------- */

static OCI_Size OcilibErrorReserve
(
    OCI_Char **buffer,
    OCI_Size  *capacity,
    OCI_Size   required
)
{
    OCI_Size available = *capacity;

    if (available < required)
    {
        OCI_Char* new_buffer = realloc(*buffer, (required + 1) * sizeof(OCI_Char));

        if (new_buffer != NULL)
        {
            *buffer   = new_buffer;
            available = required;
        }
    }

    *capacity = available;

    return NULL != *buffer ? available : 0;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibErrorStoreText
 * --------------------------------------------------------------------------------------------- */

static OCI_Size OcilibErrorStoreText
(
    OCI_Char      **buffer,
    OCI_Size       *capacity,
    const OCI_Char *text,
    OCI_Size        text_len
)
{
    const OCI_Size available = OcilibErrorReserve(buffer, capacity, text_len);
    OCI_Size       copy_len  = text_len;

    if (copy_len > available)
    {
        copy_len = available;
    }

    if (*buffer != NULL)
    {
        if (copy_len > 0 && text != NULL)
        {
            memcpy(*buffer, text, copy_len * sizeof(OCI_Char));
        }

        (*buffer)[copy_len] = 0;
    }

    return copy_len;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibErrorStoreLocation
 * --------------------------------------------------------------------------------------------- */

static OCI_Size OcilibErrorStoreLocation
(
    OCI_Char  **buffer,
    OCI_Size   *capacity,
    const char *location,
    OCI_Size    location_len
)
{
    const OCI_Size available = OcilibErrorReserve(buffer, capacity, location_len);
    OCI_Size       copy_len  = location_len;

    if (copy_len > available)
    {
        copy_len = available;
    }

    if (*buffer != NULL)
    {
        if (copy_len > 0 && location != NULL)
        {
            OcilibStringMbcsToNative(location, *buffer, copy_len);
        }
        else
        {
            (*buffer)[0] = 0;
        }
    }

    return copy_len;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibErrorSet
 * --------------------------------------------------------------------------------------------- */

#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-nonliteral"
#endif

void OcilibErrorSet
(
    OCI_Error       * err,
    OCI_ErrorType     type,
    OCI_ErrorCategory category,
    OCI_ErrorCode     code,
    void            * source_ptr,
    OCI_PointerType   source_type,
    const char      * location,
    OCI_Char        * message,
    OCI_UInt32        row
)
{
    /* the env gate depends on this invariant: a sourced error always has an environment */

#ifndef NDEBUG
    assert(NULL == source_ptr || NULL != OcilibAtomicLoad((void**) &err->env));
#endif

    err->type        = type;
    err->category    = category;
    err->code        = code;
    err->source_ptr  = source_ptr;
    err->source_type = source_type;
    err->row         = row;

    const OCI_Char* format = OCI_TEXT("Error occurred at %s: %s");

    const OCI_Size format_len = ostrlen(format);

    OCI_Size message_len  = message ? ostrlen(message) : 0;
    OCI_Size location_len = location ? strlen(location) : 0;

    if (message_len > OCI_ERR_TEXT_MAX_LEN)
    {
        message_len = OCI_ERR_TEXT_MAX_LEN;
    }

    if (location_len > OCI_ERR_TEXT_MAX_LEN)
    {
        location_len = OCI_ERR_TEXT_MAX_LEN;
    }

    OCI_Size source_len = message_len;

    OCI_Size location_capacity = err->location_len;
    OCI_Size message_capacity  = err->message_len;
    OCI_Size source_capacity   = err->source_len;

    /* store the converted location, never beyond the real capacity */

    location_len = OcilibErrorStoreLocation(&err->location, &location_capacity,
                                            location, location_len);
    err->location_len = (OCI_UInt32)location_capacity;

    /* store the source message verbatim, never beyond the real capacity */

    OcilibErrorStoreText(&err->source, &source_capacity,
                         message, source_len);

    err->source_len = (OCI_UInt32)source_capacity;

    /* allocate storage for the composed message */

    const OCI_Size source_text_len = err->source != NULL ? ostrlen(err->source) : 0;

    /* exact output length: the format text minus its two conversion markers */

    const OCI_Size total_len = format_len - 2 * OCI_SIZE_ERR_FMT_MARKER + source_text_len + location_len;

    const OCI_Size message_available = OcilibErrorReserve(&err->message, &message_capacity, total_len);

    /* format message, bounded by the capacity we actually have rather than by
       the capacity we asked for */

    if (err->message != NULL && message_available > 0)
    {
        OcilibStringFormat(err->message, (OCI_Int32)message_available, format,
                           err->location != NULL ? err->location : OCI_TEXT(""),
                           err->source != NULL ? err->source : OCI_TEXT(""));
    }

    err->message_len = (OCI_UInt32)message_capacity;
}

#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

/* --------------------------------------------------------------------------------------------- *
 * OcilibErrorResetSource
 * --------------------------------------------------------------------------------------------- */

void OcilibErrorResetSource
(
    OCI_Error* err,
    void     * source_ptr
)
{
    if (NULL == err)
    {
        err = OcilibErrorGet(NULL, FALSE, FALSE);
    }

    if (err != NULL && err->source_ptr == source_ptr)
    {
        err->source_ptr  = NULL;
        err->source_type = OCI_UNKNOWN;
    }
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibErrorResetEnvironment
 * --------------------------------------------------------------------------------------------- */

void OcilibErrorResetEnvironment
(
    OCI_Environment* env
)
{
    if (error_registry_status)
    {
        OcilibMutexLock(error_registry_mutex);

        /* single cross-thread word: null the environment link only. Source pointers are
           never touched here - they become unreachable because every accessor gates on
           the environment first. CAS, not a blind write: an error re-stamped for another
           environment must be left undisturbed */

        for (OCI_Error* err = error_registry_head; err != NULL; err = err->registry_next)
        {
            void* expected = env;

            OcilibAtomicCompareExchange((void**) &err->env, &expected, NULL);
        }

        OcilibMutexUnlock(error_registry_mutex);
    }
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibErrorGetEnvironment
 * --------------------------------------------------------------------------------------------- */

OCI_Environment* OcilibErrorGetEnvironment
(
    OCI_Error* err
)
{
    OCI_Environment* env = NULL;

    if (err != NULL)
    {
        env = (OCI_Environment*)OcilibAtomicLoad((void**) &err->env);
    }

    return env;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibErrorGet
 * --------------------------------------------------------------------------------------------- */

OCI_Error* OcilibErrorGet
(
    OCI_Environment* env,
    OCI_Boolean      check_state,
    OCI_Boolean      reset_err
)
{
    OCI_Error* err = NULL;

#ifdef OCILIB_THREAD_LOCAL

    err = OcilibErrorTls;

    if (err == NULL)

#endif

    {
        OcilibOnceRun(&error_tss_once, OcilibErrorTssCreate);

        if (error_tss_status)
        {
            err = (OCI_Error*)OcilibThreadKeyGet(error_tss);
        }

        if (err == NULL && error_tss_status && error_registry_status)
        {
            err = OcilibErrorCreate(env);

            if (err != NULL && !OcilibThreadKeySet(error_tss, err))
            {
                OcilibErrorFree(err);
                err = NULL;
            }
        }

#ifdef OCILIB_THREAD_LOCAL

        /* cache only values owned by the tss destructor */
        if (err != NULL && error_tss_status && OcilibThreadKeyGet(error_tss) == err)
        {
            OcilibErrorTls = err;
        }

#endif
    }

    if (err != NULL && check_state && err->active)
    {
        err = NULL;
    }

    if (err != NULL && reset_err)
    {
        OcilibErrorReset(err);

        if ((OCI_Environment*)OcilibAtomicLoad((void**) &err->env) != env)
        {
            OcilibAtomicStore((void**) &err->env, env);
        }
    }

    return err;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibErrorGetLastError
 * --------------------------------------------------------------------------------------------- */

OCI_Error* OcilibErrorGetLastError
(
    void
)
{
    OCI_Error* err = OcilibErrorGet(NULL, TRUE, FALSE);

    if (NULL != err && OCI_UNKNOWN == err->code)
    {
        err = NULL;
    }

    return err;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibErrorGetString
 * --------------------------------------------------------------------------------------------- */

const OCI_Char* OcilibErrorGetString
(
    OCI_Error* err
)
{
    if (NULL == err) return (NULL);

    return err->message;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibErrorGetMessage
 * --------------------------------------------------------------------------------------------- */

const OCI_Char* OcilibErrorGetMessage
(
    OCI_Error* err
)
{
    const OCI_Char* message = OCI_TEXT("");

    if (NULL != err && NULL != err->source)
    {
        message = err->source;
    }

    return message;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibErrorGetType
 * --------------------------------------------------------------------------------------------- */

OCI_ErrorType OcilibErrorGetType
(
    OCI_Error* err
)
{
    if (NULL == err) return (OCI_UNKNOWN);

    return err->type;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibErrorGetCategory
 * --------------------------------------------------------------------------------------------- */

OCI_ErrorCategory OcilibErrorGetCategory
(
    OCI_Error* err
)
{
    if (NULL == err) return (OCI_UNKNOWN);

    return err->category;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibErrorGetCode
 * --------------------------------------------------------------------------------------------- */

OCI_ErrorCode OcilibErrorGetCode
(
    OCI_Error* err
)
{
    if (NULL == err) return (0);

    return err->code;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibErrorGetSource
 * --------------------------------------------------------------------------------------------- */

void* OcilibErrorGetSource
(
    OCI_Error* err
)
{
    if (NULL == err) return (NULL);

    /* env gate: a null environment means the world this error describes is gone */

    if (NULL == OcilibErrorGetEnvironment(err)) return (NULL);

    return err->source_ptr;

}

/* --------------------------------------------------------------------------------------------- *
 * OcilibErrorGetSourceType
 * --------------------------------------------------------------------------------------------- */

OCI_PointerType OcilibErrorGetSourceType
(
    OCI_Error* err
)
{
    if (NULL == err) return (OCI_UNKNOWN);

    if (NULL == OcilibErrorGetEnvironment(err)) return (OCI_UNKNOWN);

    if (NULL == err->source_ptr) return (OCI_UNKNOWN);

    return err->source_type;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibErrorGetLocation
 * --------------------------------------------------------------------------------------------- */

const OCI_Char* OcilibErrorGetLocation
(
    OCI_Error* err
)
{
    if (NULL == err) return (NULL);

    return err->location;

}

/* --------------------------------------------------------------------------------------------- *
 * OcilibErrorGetConnection
 * --------------------------------------------------------------------------------------------- */

OCI_Connection* OcilibErrorGetConnection
(
    OCI_Error* err
)
{
    if (NULL == err)
    {
        return NULL;
    }

    if (NULL == OcilibErrorGetEnvironment(err))
    {
        return NULL;
    }

    return OcilibHandleGetConnection(err->source_ptr);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibErrorGetStatement
 * --------------------------------------------------------------------------------------------- */

OCI_Statement* OcilibErrorGetStatement
(
    OCI_Error* err
)
{
    if (NULL == err) return (NULL);

    if (NULL == OcilibErrorGetEnvironment(err)) return (NULL);

    void* source_ptr = err->source_ptr;

    if (NULL == source_ptr)
    {
        return NULL;
    }

    switch (err->source_type)
    {
        case OCI_IPC_STATEMENT:
            return (OCI_Statement*)source_ptr;
        case OCI_IPC_RESULTSET:
            return ((OCI_Resultset*)source_ptr)->stmt;
        case OCI_IPC_BIND:
            return ((OCI_Bind*)source_ptr)->stmt;
    }

    return NULL;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibErrorGetRow
 * --------------------------------------------------------------------------------------------- */

OCI_Int32 OcilibErrorGetRow
(
    OCI_Error* err
)
{
    if (NULL == err) return (-1);

    return (err->row > 0) ? ((OCI_Int32) err->row - 1) : -1;
}
