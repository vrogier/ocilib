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

#include "errorpool.h"

#include "defs.h"
#include "log.h"
#include "macros.h"
#include "memory.h"
#include "handle.h"

/* -----------------------------------------------------------------------------------------------
 * Error handle pool.
 *
 * In shared threaded environments, operations outside a serialized connection
 * domain lease a private OCIError per call instead of writing into object-owned
 * handles shared with other threads.
 *
 * Sits below the entry machinery by necessity (invoked while the context is
 * being built): no ENTER_FUNC, raw dispatch calls, manual accounting. Plain CRT
 * allocation and exclusion from environment statistics are deliberate: the
 * cache is held for the environment lifetime and tracked growth would look like
 * a leak. Leaf mutex, no lock ordering constraints.
 * --------------------------------------------------------------------------------------------- */

#define OCI_ERRORPOOL_INITIAL_CAPACITY 8

/* --------------------------------------------------------------------------------------------- *
 * OcilibErrorPoolAllocHandle (raw dispatch call, no entry machinery)
 * --------------------------------------------------------------------------------------------- */

/* pool handles are internal infrastructure, excluded from the environment statistics:
   cached for the environment lifetime, they would look like leaks. Leak detection is
   the outstanding counter checked at teardown */

static OCIError * OcilibErrorPoolAllocHandle
(
    OCI_Environment *env
)
{
    OCIError *err = NULL;

    sword ret = env->api->OCIHandleAlloc((CONST dvoid *) env->handle, (dvoid **) (void *) &err,
                                         (ub4) OCI_HTYPE_ERROR, (size_t) 0, (dvoid **) NULL);

    if (!(OCI_SUCCESSFUL(ret) && NULL != err))
    {
        err = NULL;
    }

    return err;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibErrorPoolFreeHandle (raw dispatch call, no entry machinery)
 * --------------------------------------------------------------------------------------------- */

static OCI_Boolean OcilibErrorPoolFreeHandle
(
    OCI_Environment *env,
    OCIError        *err
)
{
    const sword rc = env->api->OCIHandleFree((dvoid *) err, (ub4) OCI_HTYPE_ERROR);

    return (OCI_SUCCESS == rc);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibErrorPoolCreate
 * --------------------------------------------------------------------------------------------- */

OCI_ErrorPool * OcilibErrorPoolCreate
(
    OCI_Environment *env
)
{
    ENTER_FUNC_NO_OCI_NOLOG
    (
        /* returns */ OCI_ErrorPool*, NULL,
        /* context */ OCI_IPC_ENVIRONMENT, env
    );

    CHECK_NULL(env);

    OCI_ErrorPool *pool = (OCI_ErrorPool *) calloc(1, sizeof(OCI_ErrorPool));

    if (NULL != pool)
    {
        pool->env = env;

        pool->items = (OCIError **) calloc(OCI_ERRORPOOL_INITIAL_CAPACITY, sizeof(OCIError *));

        if (NULL != pool->items)
        {
            pool->capacity = OCI_ERRORPOOL_INITIAL_CAPACITY;

            if (thrd_success == mtx_init(&pool->mutex, mtx_plain))
            {
                pool->mutex_initialized = TRUE;

                SET_RETVAL(pool);
            }
            else
            {
                free(pool->items);
                free(pool);
            }
        }
        else
        {
            free(pool);
        }
    }

    EXIT_FUNC_NOLOG();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibErrorPoolFree
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibErrorPoolFree
(
    OCI_ErrorPool *pool
)
{
    ENTER_FUNC_NO_OCI_NOLOG
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_ENVIRONMENT, (NULL != pool) ? pool->env : NULL
    );

    CHECK_NULL(pool);

    /* environment teardown is single-threaded by contract - no locking here */

    if (pool->outstanding > 0)
    {
        OcilibLogWrite(OCI_LOG_CAT_LIB, OCI_LOG_LEVEL_WARN, __func__,
                       OCI_TEXT("error pool teardown with %u leased handle(s) still outstanding"),
                       pool->outstanding);
    }

    for (ub4 i = 0; i < pool->count; i++)
    {
        if (NULL != pool->items[i])
        {
            OcilibErrorPoolFreeHandle(pool->env, pool->items[i]);
        }
    }

    free(pool->items);

    if (pool->mutex_initialized)
    {
        mtx_destroy(&pool->mutex);
    }

    free(pool);

    SET_SUCCESS();

    EXIT_FUNC_NOLOG();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibErrorPoolAcquire
 * --------------------------------------------------------------------------------------------- */

OCIError * OcilibErrorPoolAcquire
(
    OCI_ErrorPool *pool
)
{
    ENTER_FUNC_NO_OCI_NOLOG
    (
        /* returns */ OCIError*, NULL,
        /* context */ OCI_IPC_ENVIRONMENT, (NULL != pool) ? pool->env : NULL
    );

    CHECK_NULL(pool);

    OCIError *err = NULL;

    mtx_lock(&pool->mutex);

    if (pool->count > 0)
    {
        err = pool->items[--pool->count];
        pool->items[pool->count] = NULL;
        pool->outstanding++;
    }

    mtx_unlock(&pool->mutex);

    if (NULL == err)
    {
        /* allocate outside the mutex; failure simply yields NULL */

        err = OcilibErrorPoolAllocHandle(pool->env);

        if (NULL != err)
        {
            mtx_lock(&pool->mutex);
            pool->outstanding++;
            mtx_unlock(&pool->mutex);
        }
    }

    SET_RETVAL(err);

    EXIT_FUNC_NOLOG();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibErrorPoolRelease
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibErrorPoolRelease
(
    OCI_ErrorPool *pool,
    OCIError      *err
)
{
    ENTER_FUNC_NO_OCI_NOLOG
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_ENVIRONMENT, (NULL != pool) ? pool->env : NULL
    );

    CHECK_NULL(pool);
    CHECK_NULL(err);

    /* realloc failure leaves the array intact: growth is safe inside the mutex */

    mtx_lock(&pool->mutex);

    if (pool->count == pool->capacity)
    {
        const ub4   newcap = pool->capacity * 2;
        OCIError **growth  = (OCIError **) realloc(pool->items, newcap * sizeof(OCIError *));

        if (NULL != growth)
        {
            pool->items    = growth;
            pool->capacity = newcap;
        }
    }

    OCI_Boolean cached = FALSE;

    if (pool->count < pool->capacity)
    {
        pool->items[pool->count++] = err;
        cached                     = TRUE;
    }

    if (pool->outstanding > 0)
    {
        pool->outstanding--;
    }

    mtx_unlock(&pool->mutex);

    if (!cached)
    {
        /* cache growth failed (out of memory): return the handle to Oracle
           instead of leaking it */

        OcilibErrorPoolFreeHandle(pool->env, err);
    }

    SET_SUCCESS();

    EXIT_FUNC_NOLOG();
}


/* --------------------------------------------------------------------------------------------- *
 * OcilibErrorResolveContext
 *
 * Entry-time resolution of the call error handle. Runs below the entry
 * machinery: no ENTER_FUNC, no exceptions, no memory module. Rules:
 *
 *   - connection-domain object: embedded con->err in every mode
 *   - anything else in default/serialized mode: the object embedded handle
 *   - anything else in shared threaded mode: a lease returned by the exit hook
 *
 * Pool acquisition failure leaves err NULL: acceptable degradation - falling
 * back to a shared handle would reintroduce the race this machinery kills.
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibErrorResolveContext
(
    OCI_Context *ctx
)
{
    OCI_Connection *con = NULL;

    ctx->err        = NULL;
    ctx->err_leased = FALSE;

    if (NULL == ctx->source_ptr || NULL == ctx->env)
    {
        return FALSE;
    }

    /* longs are caller-owned and may be freed after their statement: walking the dead
       parent chain is use-after-free (ASan-verified). Treat as environment-scoped */

    if (OCI_IPC_LONG != ctx->source_type)
    {
        con = OcilibHandleGetConnection(ctx->source_ptr);
    }

    if (NULL != con)
    {
        /* connection domain: embedded in every mode, never leased */
        ctx->err = con->err;
        return TRUE;
    }

    /* environment-scoped object: single embedded handle in non-shared modes,
       per-operation lease in shared threaded mode */

    if (OCI_ETM_SHARED != ctx->env->threading_mode)
    {
        ctx->err = ctx->env->err;
        return TRUE;
    }

    if (NULL != ctx->env->err_pool)
    {
        ctx->err        = OcilibErrorPoolAcquire(ctx->env->err_pool);
        ctx->err_leased = (NULL != ctx->err);
    }

    /* FALSE means degraded resolution: no usable error handle, see the
       acquisition-failure contract above */

    return (NULL != ctx->err);
}
