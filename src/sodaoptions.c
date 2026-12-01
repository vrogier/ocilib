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

#include "sodaoptions.h"

#include "macros.h"
#include "memory.h"
#include "stringutils.h"

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaOptionsCreate
 * --------------------------------------------------------------------------------------------- */

OCI_SodaOptions * OcilibSodaOptionsCreate
(
    OCI_SodaDatabase *sdb
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_SodaOptions*, NULL,
        /* context */ OCI_IPC_SODA_DB, sdb
    );

    OCI_SodaOptions *options = NULL;

    CHECK_PTR(OCI_IPC_SODA_DB, sdb);
    CHECK_SODA_ENABLED(sdb->con);

    ALLOC_HANDLE(OCI_IPC_SODA_OPTIONS, options);
    options->sdb = sdb;

    CHECK
    (
        OcilibMemoryAllocHandle
        (
            sdb->env,
            (dvoid *)sdb->env->handle,
            (dvoid **)&options->handle,
            OCI_HTYPE_SODA_OPER_OPTIONS
        )
    );

    SET_RETVAL(options);

    CLEANUP_AND_EXIT_FUNC
    (
        if (FAILURE && NULL != options)
        {
            OcilibSodaOptionsFree(options);
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaOptionsClearKeys
 * --------------------------------------------------------------------------------------------- */

static void OcilibSodaOptionsClearKeys
(
    OCI_SodaOptions *options
)
{
    OCI_UInt32 i;

    if (NULL == options)
    {
        return;
    }

    for (i = 0; i < options->key_count; i++)
    {
        if (NULL != options->keys[i])
        {
            OcilibMemoryFree(NULL != options->sdb ? options->sdb->env : NULL, options->keys[i]);
        }
    }

    if (NULL != options->keys)
    {
        OcilibMemoryFree(NULL != options->sdb ? options->sdb->env : NULL, options->keys);
    }

    options->keys      = NULL;
    options->key_count = 0;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaOptionsFree
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibSodaOptionsFree
(
    OCI_SodaOptions *options
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_SODA_OPTIONS, options
    );

    CHECK_PTR(OCI_IPC_SODA_OPTIONS, options);

    OcilibSodaOptionsClearKeys(options);
    FREE(options->version);
    FREE(options->filter);
    FREE(options->hint);

    if (NULL != options->handle)
    {
        OcilibMemoryFreeHandle(options->sdb->env, (dvoid*)options->handle, OCI_HTYPE_SODA_OPER_OPTIONS);
    }

    OcilibErrorResetSource(NULL, options);
    FREE(options);

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaOptionsSetKeyAttr
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibSodaOptionsSetKeyAttr
(
    OCI_SodaOptions *options,
    const OCI_Char  *key
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_SODA_OPTIONS, options
    );

    CHECK_PTR(OCI_IPC_SODA_OPTIONS, options);
    CHECK_PTR(OCI_IPC_STRING, key);
    CHECK_PTR(OCI_IPC_SODA_DB, options->sdb);
    CHECK_SODA_ENABLED(options->sdb->con);

    CHECK_ATTRIB_SET
    (
        OCI_HTYPE_SODA_OPER_OPTIONS,
        OCI_ATTR_SODA_KEY,
        options->handle,
        (void*)(key),
        (ub4)OcilibStringDBSize(key),
        options->sdb->con->err
    );

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaOptionsSetKey
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibSodaOptionsSetKey
(
    OCI_SodaOptions *options,
    const OCI_Char  *key
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_SODA_OPTIONS, options
    );

    CHECK_PTR(OCI_IPC_SODA_OPTIONS, options);

    /* single key setting overrides any previously set key list */

    OcilibSodaOptionsClearKeys(options);
    options->key_list_set = FALSE;

    CHECK(OcilibSodaOptionsSetKeyAttr(options, key));

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaOptionsSetKeys
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibSodaOptionsSetKeys
(
    OCI_SodaOptions *options,
    const OCI_Char **keys,
    OCI_UInt32       count
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_SODA_OPTIONS, options
    );

    OCI_UInt32 i = 0;

    CHECK_PTR(OCI_IPC_SODA_OPTIONS, options);

    if (count > 0)
    {
        CHECK_PTR(OCI_IPC_VOID, keys);
    }

    CHECK_PTR(OCI_IPC_SODA_DB, options->sdb);
    CHECK_SODA_ENABLED(options->sdb->con);

    /* OCISodaOperKeysSet() is unreliable on the client: it crashes under a
     * UTF-16 environment (access violation on 23.6) and fails under MBCS
     * on 23ai. Multiple key operations are therefore emulated in OCILIB by
     * caching the keys and iterating over them in the consuming calls (find,
     * count, remove, replace), which use the OCI_ATTR_SODA_KEY attribute.
     */

    OcilibSodaOptionsClearKeys(options);

    if (count > 0)
    {
        ALLOC_DATA(OCI_IPC_VOID, options->keys, count);

        for (i = 0; i < count; i++)
        {
            CHECK_PTR(OCI_IPC_STRING, keys[i]);

            options->keys[i] = OcilibStringDuplicate(options->sdb->env, keys[i], 0);
            CHECK(NULL != options->keys[i]);
        }

        options->key_count = count;
    }

    options->key_list_set = TRUE;

    SET_SUCCESS();

    CLEANUP_AND_EXIT_FUNC
    (
        if (FAILURE)
        {
            OcilibSodaOptionsClearKeys(options);
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaOptionsSetVersion
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibSodaOptionsSetVersion
(
    OCI_SodaOptions *options,
    const OCI_Char  *version
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_SODA_OPTIONS, options
    );

    CHECK_PTR(OCI_IPC_SODA_OPTIONS, options);
    CHECK_PTR(OCI_IPC_STRING, version);
    CHECK_PTR(OCI_IPC_SODA_DB, options->sdb);
    CHECK_SODA_ENABLED(options->sdb->con);

    CHECK_ATTRIB_SET
    (
        OCI_HTYPE_SODA_OPER_OPTIONS,
        OCI_ATTR_SODA_VERSION,
        options->handle,
        (void*)(version),
        (ub4)OcilibStringDBSize(version),
        options->sdb->con->err
    );

    OCI_Char *cached_version = OcilibStringDuplicate(options->env, version, 0);
    CHECK(NULL != cached_version);

    FREE(options->version);
    options->version     = cached_version;
    options->version_set = TRUE;

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaOptionsSetFilter
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibSodaOptionsSetFilter
(
    OCI_SodaOptions *options,
    const OCI_Char  *filterSpec
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_SODA_OPTIONS, options
    );

    CHECK_PTR(OCI_IPC_SODA_OPTIONS, options);
    CHECK_PTR(OCI_IPC_STRING, filterSpec);
    CHECK_PTR(OCI_IPC_SODA_DB, options->sdb);
    CHECK_SODA_ENABLED(options->sdb->con);

    CHECK_ATTRIB_SET
    (
        OCI_HTYPE_SODA_OPER_OPTIONS,
        OCI_ATTR_SODA_FILTER,
        options->handle,
        (void*)(filterSpec),
        (ub4)OcilibStringDBSize(filterSpec),
        options->sdb->con->err
    );

    OCI_Char *cached_filter = OcilibStringDuplicate(options->env, filterSpec, 0);
    CHECK(NULL != cached_filter);

    FREE(options->filter);
    options->filter     = cached_filter;
    options->filter_set = TRUE;

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaOptionsSetSkip
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibSodaOptionsSetSkip
(
    OCI_SodaOptions *options,
    OCI_UInt32       count
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_SODA_OPTIONS, options
    );

    ub4 val = (ub4)count;

    CHECK_PTR(OCI_IPC_SODA_OPTIONS, options);
    CHECK_PTR(OCI_IPC_SODA_DB, options->sdb);
    CHECK_SODA_ENABLED(options->sdb->con);

    CHECK_ATTRIB_SET
    (
        OCI_HTYPE_SODA_OPER_OPTIONS,
        OCI_ATTR_SODA_SKIP,
        options->handle,
        &val,
        sizeof(val),
        options->sdb->con->err
    );

    options->skip     = count;
    options->skip_set = TRUE;

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaOptionsSetLimit
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibSodaOptionsSetLimit
(
    OCI_SodaOptions *options,
    OCI_UInt32       count
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_SODA_OPTIONS, options
    );

    ub4 val = (ub4)count;

    CHECK_PTR(OCI_IPC_SODA_OPTIONS, options);
    CHECK_PTR(OCI_IPC_SODA_DB, options->sdb);
    CHECK_SODA_ENABLED(options->sdb->con);

    CHECK_ATTRIB_SET
    (
        OCI_HTYPE_SODA_OPER_OPTIONS,
        OCI_ATTR_SODA_LIMIT,
        options->handle,
        &val,
        sizeof(val),
        options->sdb->con->err
    );

    options->limit     = count;
    options->limit_set = TRUE;

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaOptionsSetFetchArraySize
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibSodaOptionsSetFetchArraySize
(
    OCI_SodaOptions *options,
    OCI_UInt32       count
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_SODA_OPTIONS, options
    );

    ub4 val = (ub4)count;

    CHECK_PTR(OCI_IPC_SODA_OPTIONS, options);
    CHECK_PTR(OCI_IPC_SODA_DB, options->sdb);
    CHECK_SODA_ENABLED(options->sdb->con);

    CHECK_ATTRIB_SET
    (
        OCI_HTYPE_SODA_OPER_OPTIONS,
        OCI_ATTR_SODA_FETCH_ARRAY_SIZE,
        options->handle,
        &val,
        sizeof(val),
        options->sdb->con->err
    );

    options->fetch_array_size     = count;
    options->fetch_array_size_set = TRUE;

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaOptionsSetHint
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibSodaOptionsSetHint
(
    OCI_SodaOptions *options,
    const OCI_Char  *hint
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_SODA_OPTIONS, options
    );

    CHECK_PTR(OCI_IPC_SODA_OPTIONS, options);
    CHECK_PTR(OCI_IPC_STRING, hint);
    CHECK_PTR(OCI_IPC_SODA_DB, options->sdb);
    CHECK_SODA_ENABLED(options->sdb->con);

    /* OCI_ATTR_SODA_HINT is only available on client 19.11+ or 21.3+ */

    const OCI_UInt32 ver = options->sdb->env->version_runtime;

    if ((ver < OCI_19_11) || (ver >= OCI_21_1 && ver < OCI_21_3))
    {
        THROW(OcilibExceptionNotAvailable, OCI_FEATURE_SODA);
    }

    CHECK_ATTRIB_SET
    (
        OCI_HTYPE_SODA_OPER_OPTIONS,
        OCI_ATTR_SODA_HINT,
        options->handle,
        (void*)(hint),
        (ub4)OcilibStringDBSize(hint),
        options->sdb->con->err
    );

    OCI_Char *cached_hint = OcilibStringDuplicate(options->env, hint, 0);
    CHECK(NULL != cached_hint);

    FREE(options->hint);
    options->hint     = cached_hint;
    options->hint_set = TRUE;

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaOptionsSetLock
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibSodaOptionsSetLock
(
    OCI_SodaOptions *options,
    OCI_Boolean      lock
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_SODA_OPTIONS, options
    );

    ub4 val = (ub4)(lock ? 1 : 0);

    CHECK_PTR(OCI_IPC_SODA_OPTIONS, options);
    CHECK_PTR(OCI_IPC_SODA_DB, options->sdb);
    CHECK_SODA_ENABLED(options->sdb->con);

    CHECK_ATTRIB_SET
    (
        OCI_HTYPE_SODA_OPER_OPTIONS,
        OCI_ATTR_SODA_LOCK,
        options->handle,
        &val,
        sizeof(val),
        options->sdb->con->err
    );

    options->lock     = lock;
    options->lock_set = TRUE;

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaOptionsCloneWithoutKey
 * --------------------------------------------------------------------------------------------- */

OCI_SodaOptions * OcilibSodaOptionsCloneWithoutKey
(
    OCI_SodaOptions *options
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_SodaOptions*, NULL,
        /* context */ OCI_IPC_SODA_OPTIONS, options
    );

    OCI_SodaOptions *clone = NULL;

    CHECK_PTR(OCI_IPC_SODA_OPTIONS, options);
    CHECK_PTR(OCI_IPC_SODA_DB, options->sdb);
    CHECK_SODA_ENABLED(options->sdb->con);

    clone = OcilibSodaOptionsCreate(options->sdb);
    CHECK_NULL(clone);

    if (options->version_set)
    {
        CHECK(OcilibSodaOptionsSetVersion(clone, options->version));
    }

    if (options->filter_set)
    {
        CHECK(OcilibSodaOptionsSetFilter(clone, options->filter));
    }

    if (options->skip_set)
    {
        CHECK(OcilibSodaOptionsSetSkip(clone, options->skip));
    }

    if (options->limit_set)
    {
        CHECK(OcilibSodaOptionsSetLimit(clone, options->limit));
    }

    if (options->fetch_array_size_set)
    {
        CHECK(OcilibSodaOptionsSetFetchArraySize(clone, options->fetch_array_size));
    }

    if (options->hint_set)
    {
        CHECK(OcilibSodaOptionsSetHint(clone, options->hint));
    }

    if (options->lock_set)
    {
        CHECK(OcilibSodaOptionsSetLock(clone, options->lock));
    }

    SET_RETVAL(clone);

    CLEANUP_AND_EXIT_FUNC
    (
        if (FAILURE && NULL != clone)
        {
            OcilibSodaOptionsFree(clone);
        }
    );
}
