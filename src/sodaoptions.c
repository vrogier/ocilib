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

    if (NULL != options->keys)
    {
        OCI_Environment *env = NULL != options->sdb ? options->sdb->env : NULL;

        for (i = 0; i < options->key_count; i++)
        {
            if (NULL != options->keys[i])
            {
                OcilibMemoryFree(env, options->keys[i]);
            }
        }

        OcilibMemoryFree(env, options->keys);
    }

    if (NULL != options->key_lengths)
    {
        OcilibMemoryFree(NULL != options->sdb ? options->sdb->env : NULL, options->key_lengths);
    }

    options->keys        = NULL;
    options->key_lengths = NULL;
    options->key_count   = 0;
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

    /* per Oracle documentation, setting attribute OCI_ATTR_SODA_KEY after
       OCISodaOperKeysSet() overrides the key list. The key byte strings are
       released only once the attribute has been set successfully because
       OCI references the key list memory until it is overridden. */

    CHECK(OcilibSodaOptionsSetKeyAttr(options, key));

    OcilibSodaOptionsClearKeys(options);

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

    /* OCI does not copy the key arrays passed to OCISodaOperKeysSet(): the
       memory must stay valid until the operation executes. The options object
       therefore owns copies of the keys, released when new keys are set or
       the object is freed.

       Known Oracle client defect: OCISodaOperKeysSet() crashes inside the OCI
       client library when the environment is UTF-16 (wide builds), even with
       a NULL/empty key list, on all tested client versions (21c to 23ai).
       Oracle's own drivers never hit it because they only run UTF-8 client
       environments. There is no workaround: multi-key operations are
       effectively unavailable in wide builds. */

    OcilibSodaOptionsClearKeys(options);

    if (count > 0)
    {
        OCI_Environment *env = options->sdb->env;

        ALLOC_DATA(OCI_IPC_VOID, options->keys, count);
        ALLOC_DATA(OCI_IPC_VOID, options->key_lengths, count);

        for (i = 0; i < count; i++)
        {
            OCI_Size klen = 0;

            CHECK_PTR(OCI_IPC_STRING, keys[i]);

            klen = ostrlen(keys[i]);

            options->keys[i] = (OraText*)OcilibMemoryAlloc
                               (
                                   env, OCI_IPC_STRING, sizeof(OCI_Char), (klen + 1), TRUE
                               );
            CHECK(NULL != options->keys[i]);

            memcpy(options->keys[i], keys[i], klen * sizeof(OCI_Char));

            options->key_lengths[i] = (ub4)klen;
        }

        options->key_count = count;
    }

    CHECK_OCI
    (
        options->sdb->con->err,
        OCISodaOperKeysSet,
        options->handle,
        options->keys,
        options->key_lengths,
        (ub4)count,
        options->sdb->con->err,
        OCI_DEFAULT
    );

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

    SET_SUCCESS();

    EXIT_FUNC();
}
