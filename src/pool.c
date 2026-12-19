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

#include "pool.h"

#include "authinfo.h"
#include "callback.h"
#include "connection.h"
#include "list.h"
#include "macros.h"
#include "stringutils.h"

static OCI_UInt32 PoolTypeValues[] =
{
    OCI_POOL_CONNECTION, OCI_POOL_SESSION
};

/* --------------------------------------------------------------------------------------------- *
 * OcilibPoolDispose
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibPoolDispose
(
    OCI_Pool *pool
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_POOL, pool
    );

    OCI_Boolean res = TRUE;

    CHECK_PTR(OCI_IPC_POOL, pool);

#if OCI_VERSION_COMPILE >= OCI_9_0

    if (pool->env->version_runtime >= OCI_9_0)
    {
        /* close pool handle */

        if (pool->handle)
        {
            /* the pool name is only set once the pool is successfully created */

            if (NULL != pool->name)
            {
                /* a pool destruction failure is reported but must not skip the
                   remaining resource releases (handles, strings) */

                sword destroy_ret = OCI_SUCCESS;

                if (OCI_HTYPE_CPOOL == pool->kind)
                {
                    OCI_CALL
                    (
                        destroy_ret,
                        OCIConnectionPoolDestroy,
                        (OCICPool *) pool->handle,
                        pool->err, (ub4) OCI_DEFAULT
                    );
                }

  #if OCI_VERSION_COMPILE >= OCI_9_2

                else
                {
                    OCI_CALL
                    (
                        destroy_ret,
                        OCISessionPoolDestroy,
                        (OCISPool*)pool->handle,
                        pool->err, (ub4)OCI_SPD_FORCE
                    );
                }

  #endif

                if (OCI_FAILURE(destroy_ret))
                {
                    res = FALSE;

                    OcilibExceptionOCI(&ocilib_call_context, pool->err, destroy_ret);

                    OCILIB_LOG(OCI_LOG_CAT_LIB, OCI_LOG_LEVEL_WARN,
                               OCI_TEXT("OCI_Pool %p: pool destruction failed"), (void *) pool);
                }
            }

            OcilibMemoryFreeHandle(pool->env, (void *) pool->handle, (ub4) pool->kind);
        }

  #if OCI_VERSION_COMPILE >= OCI_11_1

        /* close authentication handle */

        if (NULL != pool->authp)
        {
            OcilibMemoryFreeHandle(pool->env, (void *) pool->authp, OCI_HTYPE_AUTHINFO);
        }

  #endif

        /* close error handle */

        if (NULL != pool->err)
        {
            OcilibMemoryFreeHandle(pool->env, (void *) pool->err, OCI_HTYPE_ERROR);
        }
    }

#endif

    pool->err    = NULL;
    pool->handle = NULL;
    pool->authp  = NULL;

    pool->token_cbk     = NULL;
    pool->token_cbk_ctx = NULL;

    /* free strings */

    FREE(pool->name);
    FREE(pool->db);
    FREE(pool->user);
    OcilibStringSecureFree(pool->env, pool->pwd);

    OcilibErrorResetSource(NULL, pool);

    SET_RETVAL(res);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibPoolSetTokenAuth
 *
 * Set the token authentication material and the renewal callback on the pool
 * authentication handle. The pool itself is the callback OCI context
 * --------------------------------------------------------------------------------------------- */

static OCI_Boolean OcilibPoolSetTokenAuth
(
    OCI_Pool           *pool,
    OCI_AuthInfo *auth
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_POOL, pool
    );

    CHECK_PTR(OCI_IPC_POOL,      pool);
    CHECK_PTR(OCI_IPC_AUTH_INFO, auth);

#if OCI_VERSION_COMPILE >= OCI_19_13

    if (NULL != auth->token)
    {
        CHECK_ATTRIB_SET
        (
            OCI_HTYPE_AUTHINFO, OCI_ATTR_TOKEN,
            pool->authp, auth->token, OcilibStringDBSize(auth->token),
            pool->err
        );
    }

    if (auth->token_is_bearer)
    {
        boolean is_bearer = TRUE;

        CHECK_ATTRIB_SET
        (
            OCI_HTYPE_AUTHINFO, OCI_ATTR_TOKEN_ISBEARER,
            pool->authp, &is_bearer, sizeof(is_bearer),
            pool->err
        );
    }

    if (NULL != auth->token_iam_private_key)
    {
        CHECK_ATTRIB_SET
        (
            OCI_HTYPE_AUTHINFO, OCI_ATTR_IAM_PRIVKEY,
            pool->authp, auth->token_iam_private_key, OcilibStringDBSize(auth->token_iam_private_key),
            pool->err
        );
    }

    if (NULL != auth->token_callback)
    {
        pool->token_cbk     = auth->token_callback;
        pool->token_cbk_ctx = auth->token_callback_ctx;

        CHECK_ATTRIB_SET
        (
            OCI_HTYPE_AUTHINFO, OCI_ATTR_TOKEN_CBK,
            pool->authp, (void *) OcilibCallbackTokenRenewal, 0,
            pool->err
        );

        CHECK_ATTRIB_SET
        (
            OCI_HTYPE_AUTHINFO, OCI_ATTR_TOKEN_CBKCTX,
            pool->authp, pool, 0,
            pool->err
        );
    }

#endif

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibPoolCreate
 * --------------------------------------------------------------------------------------------- */

OCI_Pool * OcilibPoolCreate
(
    OCI_AuthInfo *auth,
    const OCI_Char     *db,
    OCI_PoolType        type,
    OCI_UInt32          min_con,
    OCI_UInt32          max_con,
    OCI_UInt32          incr_con
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Pool*, NULL,
        /* context */ OCI_IPC_ENVIRONMENT, NULL != auth ? auth->env : NULL
    );

    dbtext* dbstr_name = NULL;
    dbtext* dbstr_db   = NULL;
    dbtext* dbstr_user = NULL;
    dbtext* dbstr_pwd  = NULL;

    OCI_Int32 dbsize_name = -1;
    OCI_Int32 dbsize_db   = -1;
    OCI_Int32 dbsize_user = -1;
    OCI_Int32 dbsize_pwd  = -1;

    OCI_Pool* pool = NULL;

    CHECK_PTR(OCI_IPC_AUTH_INFO, auth);

    /* the environment is owned by the authentication information handle:
       single source of truth, no mismatch possible */

    OCI_Environment *env = auth->env;

    CHECK_PTR(OCI_IPC_ENVIRONMENT, env);
    CHECK_ENUM_VALUE( type, PoolTypeValues, OCI_TEXT("Pool Type"));
    CHECK_MIN(max_con, 1);

    CHECK(OcilibAuthInfoValidate(env, auth));

    {
        /* sharding keys are routing directives supplied per acquired connection,
           not pool creation material */

        if (NULL != auth->sharding_key || NULL != auth->sharding_super_key)
        {
            THROW(OcilibExceptionInvalidCombination,
                  OCI_TEXT("sharding keys cannot be set at pool creation: they are routing directives supplied per acquired connection"));
        }

        /* session pools must be established through OCISessionGet(): any
           session mode other than plain SYSDBA forces the legacy
           OCISessionBegin() logon path, which does not support session pools */

        if (OCI_POOL_SESSION == type && (auth->mode & ~(OCI_UInt32) OCI_SESSION_SYSDBA) != 0)
        {
            THROW(OcilibExceptionInvalidCombination,
                  OCI_TEXT("session pool modes are limited to OCI_SESSION_DEFAULT and OCI_SESSION_SYSDBA"));
        }

        /* token authentication pools are homogeneous session pools carrying
           the token material on the pool authentication handle */

        if (OcilibAuthInfoHasTokenMaterial(auth) && OCI_POOL_SESSION != type)
        {
            THROW(OcilibExceptionInvalidCombination,
                  OCI_TEXT("token authentication requires a session pool"));
        }

        /* pool wide proxy client identities are not supported yet;
           client identity is supplied per acquired connection */

        if (OcilibAuthInfoHasProxyIdentity(auth))
        {
            THROW(OcilibExceptionInvalidCombination,
                  OCI_TEXT("proxy client identity cannot be set at pool creation: it is supplied per acquired connection"));
        }
    }

    const OCI_Char *user = auth->user;
    const OCI_Char *pwd  = auth->password;

    /* create pool object */

    LIST_ATOMIC_ADD(env->pools, pool);

    CHECK_NULL(pool);

    pool->env   = env;
    pool->htype = OCI_IPC_POOL;

    pool->mode = auth->mode;
    pool->min  = min_con;
    pool->max  = max_con;
    pool->incr = incr_con;

    pool->homogeneous     = FALSE;
    pool->token_auth      = OcilibAuthInfoHasTokenMaterial(auth);
    pool->token_is_bearer = auth->token_is_bearer;

    pool->db   = OcilibStringDuplicate(pool->env, db   ? db   : OCI_TEXT(""), 0);
    pool->user = OcilibStringDuplicate(pool->env, user ? user : OCI_TEXT(""), 0);
    pool->pwd  = OcilibStringDuplicate(pool->env, pwd  ? pwd  : OCI_TEXT(""), 0);

#if OCI_VERSION_COMPILE < OCI_9_2

    type = OCI_POOL_CONNECTION;

#endif

#if OCI_VERSION_COMPILE >= OCI_9_0

    if (OCI_POOL_CONNECTION == type)
    {
        pool->kind = OCI_HTYPE_CPOOL;
    }

  #if OCI_VERSION_COMPILE >= OCI_9_2

    else
    {
        pool->kind = OCI_HTYPE_SPOOL;
    }

  #endif

    if (env->version_runtime >= OCI_9_0)
    {
        /* allocate error handle */

        CHECK(OcilibMemoryAllocHandle(env, env->handle,
                                      (dvoid **)(void *)&pool->err,
                                      OCI_HTYPE_ERROR));

        /* allocate pool handle */

        CHECK(OcilibMemoryAllocHandle(env, env->handle,
                                      (dvoid **)(void *)&pool->handle,
                                      (ub4)pool->kind));

        /* allocate authentication handle only if needed */

  #if OCI_VERSION_COMPILE >= OCI_11_1

        if ((OCI_HTYPE_SPOOL == pool->kind) && (env->version_runtime >= OCI_11_1))
        {
            /* allocate authentication handle */

            CHECK(OcilibMemoryAllocHandle(env, env->handle,
                                          (dvoid **)(void *)&pool->authp,
                                          OCI_HTYPE_AUTHINFO));

            /* set OCILIB driver layer name attribute only for session pools here
                For standalone connections and connection pool this attribute is set
                in OCI_ConnectionLogon() */

            CHECK(OcilibConnectionSetDriverName(env, pool->authp, OCI_HTYPE_AUTHINFO, pool->err));

            /* set authentication handle on the session pool.

               Ordering is significant and verified live against 23ai: the
               token material must be populated AFTER attaching the handle to
               the pool. Attaching an already populated token authentication
               handle crashes OCI inside OCISessionGet() when the renewal
               callback path is exercised — whether OCI copies or references
               the handle contents at attach time is not documented, and the
               attach-first ordering is the one reference drivers use */

            CHECK_ATTRIB_SET
            (
                OCI_HTYPE_SPOOL, OCI_ATTR_SPOOL_AUTH,
                pool->handle, pool->authp,
                sizeof(pool->authp),
                pool->err
            );

            if (pool->token_auth)
            {
                CHECK(OcilibPoolSetTokenAuth(pool, auth));
            }
        }

  #endif

        /* create the pool */

        dbstr_db    = (dbtext *) (pool->db);
        dbsize_db   = OcilibStringDBSize(pool->db);
        dbstr_user  = (dbtext *) (pool->user);
        dbsize_user = OcilibStringDBSize(pool->user);
        dbstr_pwd   = (dbtext *) (pool->pwd);
        dbsize_pwd  = OcilibStringDBSize(pool->pwd);

        if (OCI_HTYPE_CPOOL == pool->kind)
        {
            CHECK_OCI
            (
                pool->err,
                OCIConnectionPoolCreate,
                pool->env->handle, pool->err, (OCICPool *)pool->handle,
                (OraText **) (dvoid *) &dbstr_name,
                (sb4*) &dbsize_name,
                (OraText *) dbstr_db, (sb4) dbsize_db,
                (ub4)pool->min, (ub4)pool->max,
                (ub4)pool->incr, (OraText *) dbstr_user,
                (sb4) dbsize_user, (OraText *) dbstr_pwd,
                (sb4) dbsize_pwd,  (ub4) OCI_DEFAULT
            );
        }

  #if OCI_VERSION_COMPILE >= OCI_9_2

        else
        {
            ub4 sess_mode = OCI_DEFAULT;

            if (pool->token_auth ||
                (!(pool->mode & OCI_SESSION_SYSDBA) &&
                 IS_STRING_VALID(pool->user) &&
                 IS_STRING_VALID(pool->pwd)))
            {
                sess_mode        |= OCI_SPC_HOMOGENEOUS;
                pool->homogeneous = TRUE;
            }

            CHECK_OCI
            (
                pool->err,
                OCISessionPoolCreate,
                pool->env->handle, pool->err, (OCISPool *)pool->handle,
                (OraText **) (dvoid *) &dbstr_name,
                (ub4*) &dbsize_name,
                (OraText *) dbstr_db, (ub4) dbsize_db,
                (ub4)pool->min, (ub4)pool->max,
                (ub4)pool->incr, (OraText *) dbstr_user,
                (ub4) dbsize_user, (OraText *) dbstr_pwd,
                (ub4) dbsize_pwd,  (ub4) sess_mode
            );
        }

  #endif

        if (NULL != dbstr_name)
        {
            pool->name = OcilibStringDuplicateFromDBString(pool->env, dbstr_name, dbcharcount(dbsize_name));

            CHECK(NULL != pool->name);
        }
    }

#endif

    /* on success, we allocate internal OCI connection objects for pool
       minimum size */

#if OCI_VERSION_COMPILE >= OCI_9_0

    /* retrieve statement cache size */

    OcilibPoolGetStatementCacheSize(pool);

    /* for connection pools that do not handle the statement cache
       attribute, let's set the value with documented default cache size */

    if (pool->cache_size == 0)
    {
        CHECK(OcilibPoolSetStatementCacheSize(pool, OCI_DEFAUT_STMT_CACHE_SIZE));
    }

#endif

    CLEANUP_AND_EXIT_FUNC
    (

        if (FAILURE && NULL != pool)
        {
            /* pool may be NULL when validation failed before allocation:
               OcilibPoolFree would raise a null pointer error overwriting
               the original validation error */

            OcilibPoolFree(pool);
            pool = NULL;
        }

        if (pool)
        {
            OCILIB_LOG(OCI_LOG_CAT_LIB, OCI_LOG_LEVEL_INFO,
                       OCI_TEXT("pool created (min=%u, max=%u, incr=%u)"),
                       (OCI_UInt32) pool->min,
                       (OCI_UInt32) pool->max,
                       (OCI_UInt32) pool->incr);
        }

        SET_RETVAL(pool);
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibPoolFree
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibPoolFree
(
    OCI_Pool *pool
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_POOL, pool
    );

    CHECK_PTR(OCI_IPC_POOL, pool);

    /* the environment is owned by the pool: single source of truth,
       no mismatch possible at destruction time */

    LIST_ATOMIC_REMOVE(pool->env->pools, pool, OcilibPoolDispose);

    FREE(pool);

    OCILIB_LOG(OCI_LOG_CAT_LIB, OCI_LOG_LEVEL_INFO, OCI_TEXT("pool freed"));

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibPoolGetConnection
 * --------------------------------------------------------------------------------------------- */

OCI_Connection * OcilibPoolGetConnection
(
    OCI_Pool           *pool,
    const OCI_Char     *tag,
    OCI_AuthInfo *auth
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Connection*, NULL,
        /* context */ OCI_IPC_POOL, pool
    );

    CHECK_PTR(OCI_IPC_POOL, pool);

    CHECK(OcilibAuthInfoValidate(pool->env, auth));

    if (NULL != auth)
    {
        /* the authentication handle must belong to the pool environment */

        if (auth->env != pool->env)
        {
            THROW(OcilibExceptionInvalidCombination,
                  OCI_TEXT("authentication information handle belongs to another environment"));
        }

#if OCI_VERSION_COMPILE >= OCI_9_2

        /* connection pools are homogeneous: per connection credentials
           overrides are only meaningful for session pools */

        if (OCI_HTYPE_SPOOL != pool->kind &&
            (NULL != auth->user || NULL != auth->password))
        {
            THROW(OcilibExceptionInvalidCombination,
                  OCI_TEXT(
                      "credential overrides cannot be used with connection pools: they are homogeneous, use a session pool for heterogeneous acquisition"));
        }

        /* pooled sessions share the pool session mode: a per acquisition mode
           would be silently meaningless */

        if (OCI_SESSION_DEFAULT != auth->mode)
        {
            THROW(OcilibExceptionInvalidCombination,
                  OCI_TEXT("a session mode cannot be set per acquired connection: it is a pool wide property supplied at pool creation"));
        }

        /* homogeneous session pools ignore the authentication information of
           acquired sessions: overriding credentials would silently connect as
           the pool base user instead of the supplied one. Heterogeneous
           acquisition requires a pool created without base credentials */

        if (pool->homogeneous &&
            (NULL != auth->user || NULL != auth->password))
        {
            THROW(OcilibExceptionInvalidCombination,
                  OCI_TEXT(
                      "credential overrides cannot be used with homogeneous session pools: they are silently ignored, create the pool without base credentials for heterogeneous acquisition"));
        }

        /* token material is pool wide: supplied at pool creation */

        if (OcilibAuthInfoHasTokenMaterial(auth))
        {
            THROW(OcilibExceptionInvalidCombination,
                  OCI_TEXT("token authentication material cannot be supplied per acquired connection: it is set at pool creation"));
        }

        /* OCI does not support proxy sessions from homogeneous session pools
           (ORA-24419): proxy acquisition requires a heterogeneous pool and
           application server credentials per acquisition */

        if (pool->homogeneous && OcilibAuthInfoHasProxyIdentity(auth))
        {
            THROW(OcilibExceptionInvalidCombination,
                  OCI_TEXT(
                      "proxy client identities cannot be used with homogeneous session pools: create the pool without base credentials and supply application server credentials per acquisition"));
        }

#endif

        /* shared n-tier client sessions cannot be acquired from a pool:
           they are multiplexed on their proxy connection physical connection */

        if (NULL != auth->proxy_connection)
        {
            THROW(OcilibExceptionInvalidCombination,
                  OCI_TEXT("shared sessions cannot be acquired from pools: they are bound to their proxy connection"));
        }
    }

    /* merge per connection authentication material over pool credentials */

    OCI_AuthInfo merged;
    memset(&merged, 0, sizeof(merged));

    if (NULL != auth)
    {
        /* shallow copy is safe: the material is only read during the
           connection creation call below */

        merged = *auth;
    }

    /* the environment is required even when no per acquisition authentication
       material is supplied: the zeroed struct carries none otherwise. Set it
       after the shallow copy as the copy could overwrite it */

    merged.env = pool->env;

    /* pooled sessions share the pool session mode (per acquisition modes
       are rejected above) */

    merged.mode = pool->mode;

    if (NULL == merged.user && IS_STRING_VALID(pool->user))
    {
        merged.user = pool->user;
    }

    if (NULL == merged.password && IS_STRING_VALID(pool->pwd))
    {
        merged.password = pool->pwd;
    }

    OCI_Connection *con = OcilibConnectionCreate(&merged, pool, pool->db, tag);
    CHECK_NULL(con);

    /* for regular connection pool, set the statement cache size to
       retrieved connection */

#if OCI_VERSION_COMPILE >= OCI_10_1

    const OCI_UInt32 cache_size = OcilibPoolGetStatementCacheSize(pool);

    CHECK(OcilibConnectionSetStatementCacheSize(con, cache_size));

#endif

    OCILIB_LOG(OCI_LOG_CAT_LIB, OCI_LOG_LEVEL_INFO,
               OCI_TEXT("connection acquired from pool: %s/%s"),
               con->user ? con->user : OCI_TEXT(""),
               con->db ? con->db : OCI_TEXT(""));

    SET_RETVAL(con);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibPoolGetTimeout
 * --------------------------------------------------------------------------------------------- */

OCI_UInt32 OcilibPoolGetTimeout
(
    OCI_Pool *pool
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_UInt32, 0,
        /* context */ OCI_IPC_POOL, pool
    );

    ub4 value = 0;

    CHECK_PTR(OCI_IPC_POOL, pool);

#if OCI_VERSION_COMPILE >= OCI_9_0

    if (pool->env->version_runtime >= OCI_9_0)
    {
        ub4 attr = 0;

        if (OCI_HTYPE_CPOOL == pool->kind)
        {
            attr = OCI_ATTR_CONN_TIMEOUT;
        }

  #if OCI_VERSION_COMPILE >= OCI_9_2

        else
        {
            attr = OCI_ATTR_SPOOL_TIMEOUT;
        }

  #endif

        CHECK_ATTRIB_GET
        (
            pool->kind, attr,
            pool->handle, &value, NULL,
            pool->err
        );
    }

#endif

    SET_RETVAL((OCI_UInt32)value);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibPoolSetTimeout
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibPoolSetTimeout
(
    OCI_Pool  *pool,
    OCI_UInt32 value
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_POOL, pool
    );

    CHECK_PTR(OCI_IPC_POOL, pool);

#if OCI_VERSION_COMPILE >= OCI_9_0

    if (pool->env->version_runtime >= OCI_9_0)
    {
        ub4 timeout = value;
        ub4 attr    = 0;

        if (OCI_HTYPE_CPOOL == pool->kind)
        {
            attr = OCI_ATTR_CONN_TIMEOUT;
        }

  #if OCI_VERSION_COMPILE >= OCI_9_2

        else
        {
            attr = OCI_ATTR_SPOOL_TIMEOUT;
        }

  #endif

        CHECK_ATTRIB_SET
        (
            pool->kind, attr, pool->handle,
            &timeout, sizeof(timeout),
            pool->err
        );
    }

#endif

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibPoolGetNoWait
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibPoolGetNoWait
(
    OCI_Pool *pool
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_POOL, pool
    );

    ub1 value = 0;

    CHECK_PTR(OCI_IPC_POOL, pool);

#if OCI_VERSION_COMPILE >= OCI_9_0

    if (pool->env->version_runtime >= OCI_9_0)
    {
        ub4 attr = 0;

        if (OCI_HTYPE_CPOOL == pool->kind)
        {
            attr = OCI_ATTR_CONN_NOWAIT;
        }

  #if OCI_VERSION_COMPILE >= OCI_9_2

        else
        {
            attr = OCI_ATTR_SPOOL_GETMODE;

        }

  #endif

        CHECK_ATTRIB_GET
        (
            pool->kind, attr,
            pool->handle, &value, NULL,
            pool->err
        );
    }

#endif

    SET_RETVAL((OCI_Boolean)value);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibPoolSetNoWait
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibPoolSetNoWait
(
    OCI_Pool   *pool,
    OCI_Boolean value
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_POOL, pool
    );

    CHECK_PTR(OCI_IPC_POOL, pool);

#if OCI_VERSION_COMPILE >= OCI_9_0

    if (pool->env->version_runtime >= OCI_9_0)
    {
        ub1 nowait = (ub1) value;
        ub4 attr   = 0;

        if (OCI_HTYPE_CPOOL == pool->kind)
        {
            attr = OCI_ATTR_CONN_NOWAIT;
        }

  #if OCI_VERSION_COMPILE >= OCI_9_2

        else
        {
            attr = OCI_ATTR_SPOOL_GETMODE;

            nowait = (ub1) (value ? OCI_SPOOL_ATTRVAL_NOWAIT : OCI_SPOOL_ATTRVAL_WAIT);

        }

  #endif

        CHECK_ATTRIB_SET
        (
            pool->kind, attr,
            pool->handle, &nowait, sizeof(nowait),
            pool->err
        );
    }

#endif

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibPoolGetBusyCount
 * --------------------------------------------------------------------------------------------- */

OCI_UInt32 OcilibPoolGetBusyCount
(
    OCI_Pool *pool
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_UInt32, 0,
        /* context */ OCI_IPC_POOL, pool
    );

    ub4 value = 0;

    CHECK_PTR(OCI_IPC_POOL, pool);

#if OCI_VERSION_COMPILE >= OCI_9_0

    if (pool->env->version_runtime >= OCI_9_0)
    {
        ub4 attr = 0;

        if (OCI_HTYPE_CPOOL == pool->kind)
        {
            attr = (ub4) OCI_ATTR_CONN_BUSY_COUNT;
        }

  #if OCI_VERSION_COMPILE >= OCI_9_2

        else
        {
            attr = (ub4) OCI_ATTR_SPOOL_BUSY_COUNT;
        }

  #endif

        CHECK_ATTRIB_GET
        (
            pool->kind, attr,
            pool->handle, &value, NULL,
            pool->err
        );
    }

#endif

    SET_RETVAL(value);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibPoolGetOpenedCount
 * --------------------------------------------------------------------------------------------- */

OCI_UInt32 OcilibPoolGetOpenedCount
(
    OCI_Pool *pool
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_UInt32, 0,
        /* context */ OCI_IPC_POOL, pool
    );

    ub4 value = 0;

    CHECK_PTR(OCI_IPC_POOL, pool);

#if OCI_VERSION_COMPILE >= OCI_9_0

    if (pool->env->version_runtime >= OCI_9_0)
    {
        ub4 attr = 0;

        if (OCI_HTYPE_CPOOL == pool->kind)
        {
            attr = OCI_ATTR_CONN_OPEN_COUNT;
        }

  #if OCI_VERSION_COMPILE >= OCI_9_2

        else
        {
            attr = OCI_ATTR_SPOOL_OPEN_COUNT;
        }

  #endif

        CHECK_ATTRIB_GET
        (
            pool->kind, attr,
            pool->handle, &value, NULL,
            pool->err
        );
    }

#endif

    SET_RETVAL(value);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibPoolGetMin
 * --------------------------------------------------------------------------------------------- */

OCI_UInt32 OcilibPoolGetMin
(
    OCI_Pool *pool
)
{
    GET_PROP
    (
        OCI_UInt32, 0,
        OCI_IPC_POOL, pool,
        min
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibPoolGetMax
 * --------------------------------------------------------------------------------------------- */

OCI_UInt32 OcilibPoolGetMax
(
    OCI_Pool *pool
)
{
    GET_PROP
    (
        OCI_UInt32, 0,
        OCI_IPC_POOL, pool,
        max
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibPoolGetIncrement
 * --------------------------------------------------------------------------------------------- */

OCI_UInt32 OcilibPoolGetIncrement
(
    OCI_Pool *pool
)
{
    GET_PROP
    (
        OCI_UInt32, 0,
        OCI_IPC_POOL, pool,
        incr
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibPoolSetStatementCacheSize
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibPoolSetStatementCacheSize
(
    OCI_Pool  *pool,
    OCI_UInt32 value
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_POOL, pool
    );

    ub4 cache_size = value;

    CHECK_PTR(OCI_IPC_POOL, pool);

#if OCI_VERSION_COMPILE >= OCI_10_1

    if (pool->env->version_runtime >= OCI_10_1)
    {
        if (OCI_HTYPE_SPOOL == pool->kind)
        {
            CHECK_ATTRIB_SET
            (
                pool->kind, OCI_ATTR_SPOOL_STMTCACHESIZE,
                pool->handle, &cache_size, sizeof(cache_size),
                pool->err
            );
        }
    }

#endif

    pool->cache_size = cache_size;

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibPoolGetStatementCacheSize
 * --------------------------------------------------------------------------------------------- */

OCI_UInt32 OcilibPoolGetStatementCacheSize
(
    OCI_Pool *pool
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_UInt32, 0,
        /* context */ OCI_IPC_POOL, pool
    );
    ub4 cache_size = 0;

    CHECK_PTR(OCI_IPC_POOL, pool);

#if OCI_VERSION_COMPILE >= OCI_10_1

    if (pool->env->version_runtime >= OCI_10_1)
    {
        if (OCI_HTYPE_SPOOL == pool->kind)
        {
            CHECK_ATTRIB_GET
            (
                pool->kind, OCI_ATTR_SPOOL_STMTCACHESIZE,
                pool->handle, &cache_size, NULL,
                pool->err
            );
        }
        else
        {
            cache_size = pool->cache_size;
        }

        pool->cache_size = cache_size;
    }

#else

    OCI_NOT_USED(cache_size);

#endif

    SET_RETVAL(pool->cache_size);

    EXIT_FUNC();
}
