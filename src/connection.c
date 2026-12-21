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

#include "connection.h"

#include "authinfo.h"
#include "bind.h"
#include "callback.h"
#include "error.h"
#include "format.h"
#include "list.h"
#include "macros.h"
#include "shardingkey.h"
#include "statement.h"
#include "stringutils.h"
#include "timestamp.h"
#include "transaction.h"
#include "typeinfo.h"

static const OCI_UInt32 TraceTypeValues[] =
{
    OCI_TRC_IDENTITY,
    OCI_TRC_MODULE,
    OCI_TRC_ACTION,
    OCI_TRC_DETAIL,
    OCI_TRC_OPERATION
};

static const OCI_UInt32 TimeoutTypeValues[] =
{
    OCI_NTO_SEND,
    OCI_NTO_RECEIVE,
    OCI_NTO_CALL
};

#define SET_TRACE(prop)                                                     \
                                                                            \
        con->trace->prop[0] = 0;                                            \
        if (value)                                                          \
        {                                                                   \
            ostrncat(con->trace->prop, value, osizeof(con->trace->prop)-1); \
            str = con->trace->prop;                                         \
        }

#define GET_TRACE(prop) \
                        \
        value = con->trace->prop[0] ? con->trace->prop : NULL;

/* accumulate teardown step status, keep disposing remaining resources on failure */

#define CONN_DISPOSE_STEP(expr, name)                                \
                                                                     \
        do                                                           \
        {                                                            \
            if (!(expr))                                             \
            {                                                        \
                res = FALSE;                                         \
                OCILIB_LOG(OCI_LOG_CAT_LIB, OCI_LOG_LEVEL_WARN,      \
                           OCI_TEXT("OCI_Connection %p: %s failed"), \
                           (void *)con, name);                       \
            }                                                        \
        }                                                            \
        while (0)

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionDetachSubscriptions
 * --------------------------------------------------------------------------------------------- */

static void OcilibConnectionDetachSubscriptions
(
    OCI_Subscription *sub,
    OCI_Connection   *con
)
{
    ENTER_VOID
    (
        /* context */ OCI_IPC_CONNECTION, con
    );

    CHECK_PTR(OCI_IPC_NOTIFY,     sub);
    CHECK_PTR(OCI_IPC_CONNECTION, con);

    if (NULL != sub && (sub->con == con))
    {
        sub->con = NULL;

        sub->saved_db = OcilibStringDuplicate(con->env, con->db, 0);

        if (NULL != con->auth)
        {
            sub->saved_auth = OcilibAuthInfoClone(con->auth);

            /* strip the token renewal callback: pool-wide material, invalid on a standalone reconnection */

            /* strip borrowed proxy/sharding references: caller-owned, possibly dead at reconnection,
               unneeded for unregister */

            OcilibAuthInfoStripBorrowedReferences(sub->saved_auth);
        }
    }

    EXIT_VOID();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionAllocate
 * --------------------------------------------------------------------------------------------- */

OCI_Connection * OcilibConnectionAllocate
(
    OCI_Environment *env,
    OCI_Pool        *pool,
    const OCI_Char  *db,
    const OCI_Char  *user,
    const OCI_Char  *pwd,
    OCI_SessionMode  mode
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Connection*, NULL,
        /* context */ OCI_IPC_ENVIRONMENT, env
    )

    /* must be initialized before any validation failure can jump to the
       cleanup section, which references it */

    OCI_Connection* con = NULL;

    CHECK_PTR(OCI_IPC_ENVIRONMENT, env);

    /* create connection object */

    LIST_ATOMIC_ADD(env->cons, con);

    CHECK_NULL(con);

    con->env   = env;
    con->htype = OCI_IPC_CONNECTION;

#if OCI_VERSION_COMPILE >= OCI_9_2

    /* manual handle ownership only when OCISessionGet() cannot establish the session: non-SYSDBA
       administrative modes (incl. password change at logon, sharing the OCI_PRELIM_AUTH bit)
       or pre-9.2 runtime clients */

    con->alloc_handles = ((mode & ~(OCI_UInt32) OCI_SESSION_SYSDBA) != 0) ||
                         (env->version_runtime < OCI_9_2);

#else

    con->alloc_handles = TRUE;

#endif

    /* create internal lists */

    con->stmts = OcilibListCreate(env, OCI_IPC_STATEMENT);
    CHECK_NULL(con->stmts);

    con->tinfs = OcilibListCreate(env, OCI_IPC_TYPE_INFO);
    CHECK_NULL(con->tinfs);

    con->trsns = OcilibListCreate(env, OCI_IPC_TRANSACTION);
    CHECK_NULL(con->trsns);

    /* set attributes */

    con->mode     = mode;
    con->pool     = pool;
    con->sess_tag = NULL;

    /* always retain copies: uniform ownership for every connection kind, safe password replacement */

    con->db   = OcilibStringDuplicate(env, db   ? db   : OCI_TEXT(""), 0);
    con->user = OcilibStringDuplicate(env, user ? user : OCI_TEXT(""), 0);
    con->pwd  = OcilibStringDuplicate(env, pwd  ? pwd  : OCI_TEXT(""), 0);

    con->env->handle = env->handle;
    con->env         = env;

    /* private error handle in shared threaded mode, aliased to the environment handle (not owned) otherwise */

    if (OCI_ETM_SHARED == env->threading_mode)
    {
        CHECK
        (
            OcilibMemoryAllocHandle
            (
                env,
                con->env->handle,
                (dvoid **)(void *)&con->err,
                OCI_HTYPE_ERROR
            )
        );
    }
    else
    {
        con->err = env->err;
    }

    /* update internal status */

    con->cstate = OCI_CONN_ALLOCATED;

    CLEANUP_AND_EXIT_FUNC
    (
        if (FAILURE && NULL != con)
        {
            OcilibConnectionFree(con);
            con = NULL;
        }

        SET_RETVAL(con);
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionDeallocate
 * --------------------------------------------------------------------------------------------- */

static OCI_Boolean OcilibConnectionDeallocate
(
    OCI_Connection *con
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_CONNECTION, con
    );

    CHECK_PTR(OCI_IPC_CONNECTION, con);

    /* free OCI child handles that may survive a failed dispose or halfway login */

    if (con->alloc_handles)
    {
        if (NULL != con->handle)
        {
            OcilibMemoryFreeHandle(con->env, (dvoid*)con->handle, OCI_HTYPE_SVCCTX);
            con->handle = NULL;
        }

        if (NULL != con->ses)
        {
            OcilibMemoryFreeHandle(con->env, (dvoid*)con->ses, OCI_HTYPE_SESSION);
            con->ses = NULL;
        }

        if (NULL != con->svr)
        {
            OcilibMemoryFreeHandle(con->env, (dvoid*)con->svr, OCI_HTYPE_SERVER);
            con->svr = NULL;
        }
    }

#if OCI_VERSION_COMPILE >= OCI_9_2

    else if (NULL != con->handle && con->env->version_runtime >= OCI_9_2)
    {
        /* OCISessionGet() sessions are OCI-owned: a non NULL service context here means halfway
           failure - release it best effort or it leaks permanently */

        sword rel_ret;

        OCI_CALL(rel_ret, OCISessionRelease, con->handle, CTX_ERR, NULL, 0, (ub4) OCI_DEFAULT);

        con->handle = NULL;
        con->ses    = NULL;
        con->svr    = NULL;
    }

#endif

    if (NULL != con->err && con->err != con->env->err)
    {
        OcilibMemoryFreeHandle(con->env, (dvoid*)con->err, OCI_HTYPE_ERROR);
    }
    con->err = NULL;

    /* retained copy of the creation authentication material */

    if (NULL != con->auth)
    {
        OcilibAuthInfoFree(con->auth);
        con->auth = NULL;
    }

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionAttach
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibConnectionAttach
(
    OCI_Connection *con
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_CONNECTION, con
    );

    dbtext  * dbstr  = NULL;
    OCI_Int32 dbsize = -1;

    CHECK_PTR(OCI_IPC_CONNECTION, con);
    CHECK_CON_STATUS(con, OCI_CONN_ALLOCATED);

    /* allocate server handle unless a shared n-tier session reuses the proxy one */

    if (con->alloc_handles && !con->shared_server)
    {
        ub4 cmode = OCI_DEFAULT;

        CHECK(OcilibMemoryAllocHandle(con->env, con->env->handle, (dvoid **) (void *) &con->svr, OCI_HTYPE_SERVER));

        /* attach server handle to service name */

#if OCI_VERSION_COMPILE >= OCI_9_0

        if (con->env->version_runtime >= OCI_9_0 && con->pool)
        {
            dbstr  = (dbtext *) (con->pool->name);
            dbsize = OcilibStringDBSize(con->pool->name);
            cmode  = OCI_CPOOL;
        }
        else

#endif

        {
            dbstr  = (dbtext *) (con->db);
            dbsize = OcilibStringDBSize(con->db);
        }

        CHECK_OCI
        (
            OCIServerAttach,
            con->svr, CTX_ERR,
            (OraText *)dbstr, (sb4)dbsize, cmode
        );
    }

    /* update internal status */

    con->cstate = OCI_CONN_ATTACHED;

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionDetach
 * --------------------------------------------------------------------------------------------- */

static OCI_Boolean OcilibConnectionDetach
(
    OCI_Connection *con
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_CONNECTION, con
    );

    CHECK_PTR(OCI_IPC_CONNECTION, con);

    if (con->shared_server)
    {
        /* borrowed server handle (shared n-tier session): drop the reference,
           the proxy connection remains its owner */

        con->svr = NULL;
    }
    else if (con->alloc_handles && NULL != con->svr)
    {
        /* detach from the oracle server */

        CHECK_OCI
        (
            OCIServerDetach,
            con->svr, CTX_ERR, OCI_DEFAULT
        );

        /* close server handle */

        OcilibMemoryFreeHandle(con->env, (dvoid*)con->svr, OCI_HTYPE_SERVER);

        con->svr = NULL;
    }

    /* update internal status */

    con->cstate = OCI_CONN_ALLOCATED;

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionMakeProxyUser
 *
 * Build the user[client] proxy logon user name: OCI_ATTR_PROXY_CLIENT is not
 * an authentication handle attribute (ORA-24315)
 * --------------------------------------------------------------------------------------------- */

static OCI_Char * OcilibConnectionMakeProxyUser
(
    OCI_Connection *con,
    const OCI_Char *client
)
{
    const size_t usr_len = ostrlen(con->user);
    const size_t cli_len = ostrlen(client);

    OCI_Char *str = (OCI_Char *) OcilibMemoryAlloc(con->env, OCI_IPC_STRING, sizeof(OCI_Char), usr_len + cli_len + 3, TRUE);

    if (NULL != str)
    {
        memcpy(str, con->user, usr_len * sizeof(OCI_Char));
        str[usr_len] = (OCI_Char) '[';
        memcpy(str + usr_len + 1, client, cli_len * sizeof(OCI_Char));
        str[usr_len + cli_len + 1] = (OCI_Char) ']';
    }

    return str;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionApplyClientIdentity
 * --------------------------------------------------------------------------------------------- */

static OCI_Boolean OcilibConnectionApplyClientIdentity
(
    OCI_Connection *con,
    void           *handle,
    ub4             htype,
    ub4             client_attr,
    OCI_AuthInfo   *auth
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_CONNECTION, con
    );

    if (NULL != auth)
    {
        /* the client name attribute depends on the logon path */

        if (NULL != auth->proxy_client_name && 0 != client_attr)
        {
            CHECK_ATTRIB_SET
            (
                htype, client_attr,
                handle, auth->proxy_client_name, OcilibStringDBSize(auth->proxy_client_name)
            );
        }

        if (NULL != auth->proxy_distinguished_name)
        {
            CHECK_ATTRIB_SET
            (
                htype, OCI_ATTR_DISTINGUISHED_NAME,
                handle, auth->proxy_distinguished_name, OcilibStringDBSize(auth->proxy_distinguished_name)
            );
        }

        if (NULL != auth->proxy_certificate)
        {
            CHECK_ATTRIB_SET
            (
                htype, OCI_ATTR_CERTIFICATE,
                handle, (void *) auth->proxy_certificate, auth->proxy_certificate_size
            );
        }

#if OCI_VERSION_COMPILE >= OCI_19_13

        if (NULL != auth->token)
        {
            CHECK_ATTRIB_SET
            (
                htype, OCI_ATTR_TOKEN,
                handle, auth->token, OcilibStringDBSize(auth->token)
            );
        }

        if (NULL != auth->token && auth->token_is_bearer)
        {
            boolean is_bearer = TRUE;

            CHECK_ATTRIB_SET
            (
                htype, OCI_ATTR_TOKEN_ISBEARER,
                handle, &is_bearer, sizeof(is_bearer)
            );
        }

        if (NULL != auth->token_iam_private_key)
        {
            CHECK_ATTRIB_SET
            (
                htype, OCI_ATTR_IAM_PRIVKEY,
                handle, auth->token_iam_private_key, OcilibStringDBSize(auth->token_iam_private_key)
            );
        }

#endif

        if (NULL != auth->proxy_initial_roles && auth->proxy_initial_role_count > 0)
        {
            /* OCI copies the array at set time: a transient pointer array is sufficient */

            const oratext **roles = (const oratext **) OcilibMemoryAlloc(con->env, OCI_IPC_VOID, sizeof(oratext *), auth->proxy_initial_role_count, TRUE);

            if (NULL == roles)
            {
                CHECK(FALSE);
            }

            for (OCI_UInt32 i = 0; i < auth->proxy_initial_role_count; i++)
            {
                roles[i] = (const oratext *) auth->proxy_initial_roles[i];
            }

            sword ret = OCI_SUCCESS;

            OCI_CALL
            (
                ret, OCIAttrSet,
                (void *) handle, (ub4) htype,
                (void *) roles, (ub4) auth->proxy_initial_role_count,
                (ub4) OCI_ATTR_INITIAL_CLIENT_ROLES, CTX_ERR
            );

            OcilibMemoryFree(con->env, roles);

            if (OCI_FAILURE(ret))
            {
                OcilibExceptionOCI(&ocilib_call_context, ret);
                CHECK(OCI_SUCCESS_WITH_INFO == ret);
            }
        }
    }

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionSetDriverName
 *
 * Set the OCILIB driver layer name attribute (visible in V$SESSION) on the given
 * session or authentication handle, using the driver version string cached in
 * the environment at creation time. No-op when the runtime client does not
 * support the attribute (< 11.1).
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibConnectionSetDriverName
(
    OCI_Environment *env,
    void            *handle,
    ub4              htype
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_ENVIRONMENT, env
    );

#if OCI_VERSION_COMPILE >= OCI_11_1

    if (env->version_runtime >= OCI_11_1)
    {
        CHECK_ATTRIB_SET
        (
            htype, OCI_ATTR_DRIVER_NAME,
            handle, (dbtext *) (env->driver_version), OcilibStringDBSize(env->driver_version)
        );
    }

#endif

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionLogonLegacy
 * --------------------------------------------------------------------------------------------- */

static OCI_Boolean OcilibConnectionLogonLegacy
(
    OCI_Connection *con,
    const OCI_Char *new_pwd,
    OCI_AuthInfo   *auth
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_CONNECTION, con
    );

    OCI_Int32 dbsize1 = -1;
    OCI_Int32 dbsize2 = -1;
    OCI_Int32 dbsize3 = -1;

    dbtext* dbstr1 = NULL;
    dbtext* dbstr2 = NULL;
    dbtext* dbstr3 = NULL;

    OCI_Char *proxy_usr = NULL;

    CHECK_PTR(OCI_IPC_CONNECTION, con);

    /* allocate session handle */

    CHECK(OcilibMemoryAllocHandle(con->env, con->env->handle, (dvoid **)(void *)&con->ses, OCI_HTYPE_SESSION));

    /* allocate context handle */

    CHECK(OcilibMemoryAllocHandle(con->env, con->env->handle, (dvoid **)(void *)&con->handle, OCI_HTYPE_SVCCTX));

    /* set context server attribute */

    CHECK_ATTRIB_SET
    (
        OCI_HTYPE_SVCCTX, OCI_ATTR_SERVER,
        con->handle, con->svr, sizeof(con->svr)
    );

    /* modify user password if needed */

    if (IS_STRING_VALID(new_pwd))
    {
        dbstr1  = (dbtext *) (con->user);
        dbsize1 = OcilibStringDBSize(con->user);
        dbstr2  = (dbtext *) (con->pwd);
        dbsize2 = OcilibStringDBSize(con->pwd);
        dbstr3  = (dbtext *) (new_pwd);
        dbsize3 = OcilibStringDBSize(new_pwd);

        CHECK_ATTRIB_SET
        (
            OCI_HTYPE_SVCCTX, OCI_ATTR_SESSION,
            con->handle, con->ses,
            sizeof(con->ses)
        );

        CHECK_OCI
        (
            OCIPasswordChange,
            con->handle, CTX_ERR,
            (OraText *)dbstr1, (ub4)dbsize1,
            (OraText *)dbstr2, (ub4)dbsize2,
            (OraText *)dbstr3, (ub4)dbsize3,
            OCI_AUTH
        );

        /* replace password in the connection and in the retained auth copy */

        OcilibStringSecureFree(con->env, con->pwd);
        con->pwd = OcilibStringDuplicate(con->env, new_pwd, 0);

        if (NULL != con->auth)
        {
            CHECK(OcilibAuthInfoSetCredentials(con->auth, con->user, new_pwd));
        }
    }
    else
    {
        ub4 credt = OCI_CRED_RDBMS;
        ub4 mode  = con->mode;

        /* set session login attribute */

        if (IS_STRING_VALID(con->user))
        {
            dbstr1  = (dbtext *) (con->user);
            dbsize1 = OcilibStringDBSize(con->user);

            CHECK_ATTRIB_SET
            (
                OCI_HTYPE_SESSION, OCI_ATTR_USERNAME,
                con->ses, dbstr1, dbsize1
            );
        }

        /* set session password attribute */

        if (IS_STRING_VALID(con->pwd))
        {
            dbstr2  = (dbtext *) (con->pwd);
            dbsize2 = OcilibStringDBSize(con->pwd);

            CHECK_ATTRIB_SET
            (
                OCI_HTYPE_SESSION, OCI_ATTR_PASSWORD,
                con->ses, dbstr2, dbsize2
            );
        }

        /* set OCILIB driver layer name attribute */

        CHECK(OcilibConnectionSetDriverName(con->env, con->ses, OCI_HTYPE_SESSION));

        /* start session */

        if (!IS_STRING_VALID(con->user) && !IS_STRING_VALID(con->pwd))
        {
            credt = OCI_CRED_EXT;
        }

#if OCI_VERSION_COMPILE >= OCI_9_2

        /* activate statement cache if the OCI version supports it */

        if (con->env->version_runtime >= OCI_9_2)
        {
            mode |= OCI_STMT_CACHE;
        }

#endif


        if (NULL != auth && NULL != auth->proxy_connection)
        {
            credt = OCI_CRED_PROXY;

            /* link to the proxy session: no new authentication round trip */

            CHECK_ATTRIB_SET
            (
                OCI_HTYPE_SESSION, OCI_ATTR_PROXY_CREDENTIALS,
                con->ses, auth->proxy_connection->ses, 0
            );

            /* the client session user is the proxy client */

            CHECK(OcilibConnectionApplyClientIdentity(con, con->ses, OCI_HTYPE_SESSION, OCI_ATTR_USERNAME, auth));
        }
        else if (NULL != auth && IS_STRING_VALID(auth->proxy_client_name) && IS_STRING_VALID(con->user))
        {
            /* standalone proxy session: user[client] logon */

            proxy_usr = OcilibConnectionMakeProxyUser(con, auth->proxy_client_name);
            CHECK_NULL(proxy_usr);

            CHECK_ATTRIB_SET
            (
                OCI_HTYPE_SESSION, OCI_ATTR_USERNAME,
                con->ses, proxy_usr, OcilibStringDBSize(proxy_usr)
            );

            CHECK(OcilibConnectionApplyClientIdentity(con, con->ses, OCI_HTYPE_SESSION, 0, auth));
        }
        else if (OcilibAuthInfoHasProxyIdentity(auth))
        {
            credt = OCI_CRED_PROXY;

            CHECK(OcilibConnectionApplyClientIdentity(con, con->ses, OCI_HTYPE_SESSION, OCI_ATTR_PROXY_CLIENT, auth));
        }

        /* start session */

        CHECK_OCI
        (
            OCISessionBegin,
            con->handle, CTX_ERR, con->ses,
            credt, mode
        );

        CHECK_ATTRIB_SET
        (
            OCI_HTYPE_SVCCTX, OCI_ATTR_SESSION,
            con->handle, con->ses, sizeof(con->ses)
        );

        if (!(con->mode & OCI_PRELIM_AUTH))
        {
            /* create default transaction object */

            OCI_Transaction* trs = OcilibTransactionCreate(con, 1, OCI_TRANS_READWRITE, NULL);
            CHECK_NULL(trs);

            /* start transaction */

            CHECK(OcilibConnectionSetTransaction(con, trs));
            CHECK(OcilibTransactionStart( trs));
        }
    }

    SET_SUCCESS();

    CLEANUP_AND_EXIT_FUNC
    (
        if (NULL != proxy_usr)
        {
            OcilibMemoryFree(con->env, proxy_usr);
        }

        if (FAILURE && NULL != con)
        {
            /* could not start session, must free the session and context handles.
               Free the service context first as it holds references to the session */

            OcilibMemoryFreeHandle(con->env, (dvoid*)con->handle, OCI_HTYPE_SVCCTX);
            OcilibMemoryFreeHandle(con->env, (dvoid*)con->ses, OCI_HTYPE_SESSION);

            con->handle = NULL;
            con->ses    = NULL;
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionReleaseFailedSessionGet (file local helper)
 *
 * Best effort release of a session acquired by OCISessionGet() whose logon
 * failed at a later step: the service context is OCI-owned and can only go
 * through OCISessionRelease() - without it the context leaks (and a pooled
 * server side session is permanently lost). No transaction was ever started
 * at this point, so the release carries no transaction outcome.
 * --------------------------------------------------------------------------------------------- */

static void OcilibConnectionReleaseFailedSessionGet
(
    OCI_Connection *con
)
{
    /* best effort only: errors cannot surface through a failing logon */

#if OCI_VERSION_COMPILE >= OCI_9_2

    sword release_ret = con->env->api->OCISessionRelease
                        (
                            con->handle, con->err,
                            (OraText *) NULL, (ub4) 0,
                            (ub4) OCI_DEFAULT
                        );

    if (OCI_FAILURE(release_ret))
    {
        OCILIB_LOG(OCI_LOG_CAT_LIB, OCI_LOG_LEVEL_WARN,
                   OCI_TEXT("OCI_Connection %p: session release on failed logon failed"), (void *) con);
    }

#endif

    /* detach the handles owned by the released service context */

    con->handle = NULL;
    con->ses    = NULL;
    con->svr    = NULL;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionLogonSessionGet
 *
 * Universal logon path for all connections except the legacy cases handled by
 * OcilibConnectionLogonLegacy(). Covers standalone (dbName), session pool
 * (OCI_SESSGET_SPOOL) and connection pool (OCI_SESSGET_CPOOL) connections.
 * authp is allocated only when the session carries specific material; it stays
 * NULL for pooled sessions using the pool base credentials.
 * --------------------------------------------------------------------------------------------- */

static OCI_Boolean OcilibConnectionLogonSessionGet
(
    OCI_Connection *con,
    const OCI_Char *tag,
    OCI_AuthInfo   *auth
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_CONNECTION, con
    );

    void     *authp     = NULL;
    ub4       sess_mode = OCI_DEFAULT;
    OCI_Int32 dbsize    = -1;
    dbtext   *dbstr     = NULL;
    OCI_Int32 dbtagsize = 0;
    dbtext   *dbtag     = NULL;
    OraText  *dbret     = NULL;
    ub4       dbretsize = 0;
    boolean   found     = FALSE;
    OCI_Char *proxy_usr = NULL;

    CHECK_PTR(OCI_IPC_CONNECTION, con);

#if OCI_VERSION_COMPILE >= OCI_9_2

    /* allocate authp only when the session carries specific material (standalone, proxy, sharding,
       token or credential overrides); NULL means regular pool logon. Overrides compare by value:
       an intended override identical to the pool credentials is benignly treated as none */

    const OCI_Boolean is_standalone     = (NULL == con->pool);
    const OCI_Boolean has_sharding_keys = (NULL != auth &&
        (NULL != auth->sharding_key || NULL != auth->sharding_super_key));
    const OCI_Boolean has_proxy_identity = OcilibAuthInfoHasProxyIdentity(auth);
    const OCI_Boolean has_token_material = (NULL != auth && OcilibAuthInfoHasTokenMaterial(auth));
    const OCI_Boolean is_connection_pool = (NULL != con->pool && OCI_HTYPE_CPOOL == con->pool->kind);

    OCI_Boolean has_credential_override = FALSE;

    if (NULL != con->pool && !con->pool->token_auth)
    {
        const OCI_Char *pool_user = NULL != con->pool->user ? con->pool->user : OCI_TEXT("");
        const OCI_Char *pool_pwd  = NULL != con->pool->pwd  ? con->pool->pwd  : OCI_TEXT("");
        const OCI_Char *con_user  = NULL != con->user       ? con->user       : OCI_TEXT("");
        const OCI_Char *con_pwd   = NULL != con->pwd        ? con->pwd        : OCI_TEXT("");

        has_credential_override = (0 != ostrcmp(con_user, pool_user) ||
            0 != ostrcmp(con_pwd,  pool_pwd));
    }

    if (is_standalone || has_sharding_keys || has_proxy_identity || has_token_material ||
        has_credential_override || is_connection_pool)
    {
        CHECK(OcilibMemoryAllocHandle(con->env, con->env->handle, (dvoid **)(void *)&authp, OCI_HTYPE_AUTHINFO));
    }

    /* proxy client name combined with a password selects the enterprise user proxy flow */

    if (NULL != authp && NULL != auth)
    {
        CHECK(OcilibConnectionApplyClientIdentity(con, authp, OCI_HTYPE_AUTHINFO, 0, auth));
    }

#if OCI_VERSION_COMPILE >= OCI_12_2

    /* sharding keys imply compile and runtime 12.2+ (enforced at key creation) */

    OCI_ShardingKey *skey  = NULL != auth ? auth->sharding_key       : NULL;
    OCI_ShardingKey *sskey = NULL != auth ? auth->sharding_super_key : NULL;

    if (NULL != skey)
    {
        CHECK_ATTRIB_SET
        (
            OCI_HTYPE_AUTHINFO, OCI_ATTR_SHARDING_KEY,
            authp, skey->handle, 0
        );
    }

    if (NULL != sskey)
    {
        CHECK_ATTRIB_SET
        (
            OCI_HTYPE_AUTHINFO, OCI_ATTR_SUPER_SHARDING_KEY,
            authp, sskey->handle, 0
        );
    }

#endif

    if (NULL != authp)
    {
        /* set credentials on the authentication handle */

        if (NULL != auth && IS_STRING_VALID(auth->proxy_client_name) && IS_STRING_VALID(con->user))
        {
            proxy_usr = OcilibConnectionMakeProxyUser(con, auth->proxy_client_name);
            CHECK_NULL(proxy_usr);

            CHECK_ATTRIB_SET
            (
                OCI_HTYPE_AUTHINFO, OCI_ATTR_USERNAME,
                authp, proxy_usr, OcilibStringDBSize(proxy_usr)
            );
        }
        else if (IS_STRING_VALID(con->user))
        {
            CHECK_ATTRIB_SET
            (
                OCI_HTYPE_AUTHINFO, OCI_ATTR_USERNAME,
                authp, (con->user), OcilibStringDBSize(con->user)
            );
        }

        if (IS_STRING_VALID(con->pwd))
        {
            CHECK_ATTRIB_SET
            (
                OCI_HTYPE_AUTHINFO, OCI_ATTR_PASSWORD,
                authp, (con->pwd), OcilibStringDBSize(con->pwd)
            );
        }

        /* OCI_ATTR_DRIVER_NAME cannot be set on authp for session pools (ORA-24427):
           it is set once on the pool auth handle at creation time instead */

        if (!(NULL != con->pool && OCI_HTYPE_SPOOL == con->pool->kind))
        {
            CHECK(OcilibConnectionSetDriverName(con->env, authp, OCI_HTYPE_AUTHINFO));
        }
    }

    /* session get mode and connect string */

    if (con->mode & OCI_SESSION_SYSDBA)
    {
        sess_mode |= OCI_SESSGET_SYSDBA;
    }

    /* token session pools authenticate with the pool token material (no external
       credential mode on acquisition) */

    if (!IS_STRING_VALID(con->user) && !IS_STRING_VALID(con->pwd) &&
        !(NULL != con->pool && con->pool->token_auth))
    {
        sess_mode |= OCI_SESSGET_CREDEXT;
    }

    /* proxy authentication: base credentials authenticate, proxy client is the session user */

    if (OcilibAuthInfoHasProxyIdentity(auth) && NULL == proxy_usr)
    {
        sess_mode |= OCI_SESSGET_CREDPROXY;
    }

    if (NULL != con->pool)
    {
        dbstr  = (dbtext *) (con->pool->name);
        dbsize = OcilibStringDBSize(con->pool->name);

        if (OCI_HTYPE_SPOOL == con->pool->kind)
        {
            sess_mode |= OCI_SESSGET_SPOOL;

            if (IS_STRING_VALID(tag))
            {
                dbtag     = (dbtext *) (tag);
                dbtagsize = OcilibStringDBSize(tag);
            }
        }
        else
        {
            sess_mode |= OCI_SESSGET_CPOOL;
        }
    }
    else
    {
        /* OCI_SESSGET_STMTCACHE enables the statement cache (9.2+) */

        if (con->env->version_runtime >= OCI_9_2)
        {
            sess_mode |= OCI_SESSGET_STMTCACHE;
        }

        dbstr  = (dbtext *) (con->db);
        dbsize = OcilibStringDBSize(con->db);
    }

    CHECK_OCI
    (
        OCISessionGet,
        con->env->handle, CTX_ERR, &con->handle,
        authp,
        (OraText  *)dbstr, (ub4)dbsize,
        (OraText  *)dbtag, (ub4)dbtagsize,
        (OraText **)&dbret, &dbretsize,
        (boolean*) &found, sess_mode
    );

    CHECK_ATTRIB_GET
    (
        OCI_HTYPE_SVCCTX, OCI_ATTR_SERVER,
        con->handle, &con->svr, NULL
    );

    CHECK_ATTRIB_GET
    (
        OCI_HTYPE_SVCCTX, OCI_ATTR_SESSION,
        con->handle, &con->ses, NULL
    );

    /* found=TRUE: pooled session already carries the tag - inherit it. found=FALSE: untagged,
       tagging becomes the application responsibility (Oracle session pool tagging model) */

    if (found)
    {
        CHECK(OcilibConnectionSetSessionTag(con, tag));
    }

    /* transaction APIs rely on the default transaction handle on the service context */

    OCI_Transaction* trs = OcilibTransactionCreate(con, 1, OCI_TRANS_READWRITE, NULL);
    CHECK_NULL(trs);

    CHECK(OcilibConnectionSetTransaction(con, trs));
    CHECK(OcilibTransactionStart(trs));

    SET_SUCCESS();

#else

    OCI_NOT_USED(tag);

    CHECK(FALSE);

#endif

    CLEANUP_AND_EXIT_FUNC
    (

        if (FAILURE && NULL != con->handle)
        {
            OcilibConnectionReleaseFailedSessionGet(con);
        }

        if (NULL != authp)
        {
            OcilibMemoryFreeHandle(con->env, (dvoid *)authp, OCI_HTYPE_AUTHINFO);
        }

        if (NULL != proxy_usr)
        {
            OcilibMemoryFree(con->env, proxy_usr);
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionLogon
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibConnectionLogon
(
    OCI_Connection *con,
    const OCI_Char *new_pwd,
    const OCI_Char *tag,
    OCI_AuthInfo   *auth
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_CONNECTION, con
    );

    CHECK_PTR(OCI_IPC_CONNECTION, con);

#if OCI_VERSION_COMPILE < OCI_9_2

    OCI_NOT_USED(tag);

#endif

    /* legacy path: preliminary auth, non-SYSDBA admin modes, password change, pre-9.2 clients */

    if (con->alloc_handles)
    {
        CHECK(OcilibConnectionLogonLegacy(con, new_pwd, auth));
    }

#if OCI_VERSION_COMPILE >= OCI_9_2

    /* unified path — the norm: all other connections are established
       through OCISessionGet() */

    else if (con->env->version_runtime >= OCI_9_2)
    {
        CHECK(OcilibConnectionLogonSessionGet(con, tag, auth));
    }

#endif

    /* get server version */

    OcilibConnectionGetServerVersionString(con);

    /* update internal status */

    con->cstate = OCI_CONN_LOGGED;

    /* fail now on logon warning/error: CLEANUP disposes the partial connection */
    OCI_Error *err = OcilibErrorGet(con->env, FALSE, FALSE);

    if (NULL != err && OCI_UNKNOWN != err->code)
    {
        CHECK(FALSE);
    }

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionLogoffLegacy
 * --------------------------------------------------------------------------------------------- */

static OCI_Boolean OcilibConnectionLogoffLegacy
(
    OCI_Connection *con
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_CONNECTION, con
    );

    CHECK_PTR(OCI_IPC_CONNECTION, con);

    /* close any server files not explicitly closed - no check of return code */

    if (NULL != con->handle && NULL != con->err && NULL != con->ses)
    {
        CHECK_OCI
        (
            OCISessionEnd,
            con->handle, CTX_ERR, con->ses,
            (ub4)OCI_DEFAULT
        );

        /* close session handle */

        if (con->ses)
        {
            OcilibMemoryFreeHandle(con->env, (dvoid*)con->ses, OCI_HTYPE_SESSION);
            con->ses = NULL;
        }

        /* close context handle */

        if (con->handle)
        {
            OcilibMemoryFreeHandle(con->env, (dvoid*)con->handle, OCI_HTYPE_SVCCTX);
            con->handle = NULL;
        }
    }

    SET_SUCCESS();

    EXIT_FUNC();

}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionLogoffSessionGet
 * --------------------------------------------------------------------------------------------- */

static OCI_Boolean OcilibConnectionLogoffSessionGet
(
    OCI_Connection *con
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_CONNECTION, con
    );

    dbtext  * dbstr  = NULL;
    OCI_Int32 dbsize = 0;

    CHECK_PTR(OCI_IPC_CONNECTION, con);

    /* settle work performed outside any started transaction object (the default transaction
       already settled itself above); no-op when nothing is pending */

    if (con->autocom)
    {
        OcilibConnectionCommit(con);
    }
    else
    {
        OcilibConnectionRollback(con);
    }

#if OCI_VERSION_COMPILE >= OCI_9_2

    if (con->env->version_runtime >= OCI_9_2)
    {
        ub4 mode = OCI_DEFAULT;

        /* Clear session tag if connection was retrieved from session pool */

        if (NULL != con->pool && NULL != con->sess_tag && ( OCI_HTYPE_SPOOL == con->pool->kind))
        {
            dbstr  = (dbtext *) (con->sess_tag);
            dbsize = OcilibStringDBSize(con->sess_tag);
            mode   = OCI_SESSRLS_RETAG;
        }

        CHECK_OCI
        (
            OCISessionRelease,
            con->handle, CTX_ERR,
            (OraText*)dbstr, (ub4)dbsize,
            mode
        );

        con->handle = NULL;
        con->ses    = NULL;
        con->svr    = NULL;
    }

#endif

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionLogOff
 * --------------------------------------------------------------------------------------------- */

static OCI_Boolean OcilibConnectionLogOff
(
    OCI_Connection *con
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_CONNECTION, con
    );

    OCI_Boolean res = TRUE;

    CHECK_PTR(OCI_IPC_CONNECTION, con);
    CHECK_CON_STATUS(con, OCI_CONN_LOGGED);

    /* close opened files */

    if (con->nb_files > 0)
    {
        sword ret;

        OCI_CALL(ret, OCILobFileCloseAll, con->handle, CTX_ERR);
    }

    /* dissociate connection from existing subscriptions */

    LIST_ATOMIC_FOREACH_WITH_PARAM(con->env->subs, con, OcilibConnectionDetachSubscriptions);

    /* free all child lists */

    LIST_ATOMIC_REMOVE_ALL(con->stmts, OcilibStatementDispose);
    LIST_ATOMIC_REMOVE_ALL(con->tinfs, OcilibTypeInfoDispose);
    LIST_ATOMIC_REMOVE_ALL(con->trsns, OcilibTransactionDispose);

    /* legacy path connections: end the session and free the manually
       allocated OCI handles */

    if (con->alloc_handles)
    {
        CONN_DISPOSE_STEP(OcilibConnectionLogoffLegacy(con), OCI_TEXT("Legacy"));
    }

#if OCI_VERSION_COMPILE >= OCI_9_2

    /* unified path connections: release the session through OCISessionRelease() */

    else if (con->env->version_runtime >= OCI_9_2)
    {
        CONN_DISPOSE_STEP(OcilibConnectionLogoffSessionGet(con), OCI_TEXT("SessionGet"));
    }

#endif

    /* update internal status */

    con->cstate = OCI_CONN_ATTACHED;

    OCILIB_LOG(OCI_LOG_CAT_LIB, OCI_LOG_LEVEL_INFO, OCI_TEXT("handle=[%p] disconnected"), con);

    SET_RETVAL(res);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionDispose
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibConnectionDispose
(
    OCI_Connection *con
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_CONNECTION, con
    );

    OCI_Boolean res = TRUE;

    CHECK_PTR(OCI_IPC_CONNECTION, con);

    /* clear server output resources */

    CONN_DISPOSE_STEP(OcilibConnectionDisableServerOutput(con), OCI_TEXT("DisableServerOutput"));

    /* log off and detach form server */

    CONN_DISPOSE_STEP(OcilibConnectionLogOff(con),     OCI_TEXT("LogOff"));
    CONN_DISPOSE_STEP(OcilibConnectionDetach(con),     OCI_TEXT("Detach"));
    CONN_DISPOSE_STEP(OcilibConnectionDeallocate(con), OCI_TEXT("Deallocate"));

    /* free internal lists */

    OcilibListFree(con->stmts);
    OcilibListFree(con->trsns);
    OcilibListFree(con->tinfs);

    /* free strings */

    FREE(con->ver_str);
    FREE(con->sess_tag);
    FREE(con->db_name);
    FREE(con->inst_name);
    FREE(con->service_name);
    FREE(con->server_name);
    FREE(con->db_name);
    FREE(con->domain_name);
    FREE(con->trace);

    FREE(con->db);
    FREE(con->user);
    OcilibStringSecureFree(con->env, con->pwd);

    if (NULL != con->inst_startup)
    {
        /* server-handle-owned descriptor: free the wrapper only */
        FREE(con->inst_startup);
    }

    con->stmts = NULL;
    con->trsns = NULL;
    con->tinfs = NULL;

    OcilibErrorResetSource(NULL, con);

    SET_RETVAL(res);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionCreate
 * --------------------------------------------------------------------------------------------- */

OCI_Connection * OcilibConnectionCreate
(
    OCI_AuthInfo   *auth,
    OCI_Pool       *pool,
    const OCI_Char *db,
    const OCI_Char *tag
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Connection*, NULL,
        /* context */ OCI_IPC_ENVIRONMENT, NULL != auth ? auth->env : NULL
    )

    /* must be initialized before any validation failure can jump to the
       cleanup section, which references it */

    OCI_Connection *con = NULL;

    CHECK_PTR(OCI_IPC_AUTH_INFO, auth);


    OCI_Environment *env = auth->env;

    CHECK_PTR(OCI_IPC_ENVIRONMENT, env);

    CHECK(OcilibAuthInfoValidate(env, auth));

    /* proxy client identity requires an application server account */

    if ((NULL != auth->proxy_client_name        ||
         NULL != auth->proxy_distinguished_name  ||
         NULL != auth->proxy_certificate)        &&
        NULL == auth->user && NULL == auth->proxy_connection)
    {
        THROW(OcilibExceptionInvalidCombination,
              OCI_TEXT("a proxy client identity requires application server credentials"));
    }

    /* OCI only invokes the token renewal callback for session pools */

    if (NULL != auth->token_callback && NULL == pool)
    {
        THROW(OcilibExceptionInvalidCombination,
              OCI_TEXT("a token renewal callback is only supported for session pools"));
    }

    /* initial client roles are only honored for proxy-linked sessions */

    if (NULL != auth->proxy_initial_roles && NULL == auth->proxy_connection)
    {
        THROW(OcilibExceptionInvalidCombination,
              OCI_TEXT("proxy initial client roles require a proxy connection (n-tier shared session)"));
    }

    const OCI_Char *user = auth->user;
    const OCI_Char *pwd  = auth->password;

    /* create Connection */

    con = OcilibConnectionAllocate(env, pool, db, user, pwd, auth->mode);
    CHECK_NULL(con);

    /* retain a copy of the auth material: subscriptions need it to unregister after
       the connection is gone */

    con->auth = OcilibAuthInfoClone(auth);
    CHECK_NULL(con->auth);

    /* borrowed references must never be kept in this long-lived copy */

    OcilibAuthInfoStripBorrowedReferences(con->auth);

    /* shared session: borrow the proxy connection server handle. Legacy OCISessionBegin() path -
       migration to OCI_SESSGET_CREDPROXY deferred until validated against a live database */

    if (NULL != auth->proxy_connection)
    {
        con->shared_server = TRUE;
        con->svr           = auth->proxy_connection->svr;
        con->alloc_handles = TRUE;
    }

    CHECK(OcilibConnectionAttach(con));
    CHECK(OcilibConnectionLogon(con, NULL, tag, auth));

    OCILIB_LOG(OCI_LOG_CAT_LIB, OCI_LOG_LEVEL_INFO,
               OCI_TEXT("handle=[%p] connected db=[%s] user=[%s] tag =[%s]"),
               con,
               db ? db : OCI_TEXT(""),
               user ? user : OCI_TEXT(""),
               tag ? tag : OCI_TEXT(""));

    CLEANUP_AND_EXIT_FUNC
    (
        if (FAILURE && NULL != con)
        {
            OcilibConnectionFree(con);
            con = NULL;
        }

        SET_RETVAL(con);
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionGetMinSupportedVersion
 * --------------------------------------------------------------------------------------------- */

OCI_UInt32 OcilibConnectionGetMinSupportedVersion
(
    OCI_Connection *con
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_UInt32, OCI_UNKNOWN,
        /* context */ OCI_IPC_CONNECTION, con
    );

    CHECK_PTR(OCI_IPC_CONNECTION, con);

    SET_RETVAL((con->env->version_runtime > con->ver_num) ? con->ver_num : con->env->version_runtime);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionIsVersionSupported
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibConnectionIsVersionSupported
(
    OCI_Connection *con,
    OCI_UInt32      version
)
{
    return OcilibConnectionGetMinSupportedVersion(con) >= version;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionFree
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibConnectionFree
(
    OCI_Connection *con
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_CONNECTION, con
    );

    CHECK_PTR(OCI_IPC_CONNECTION, con);

    LIST_ATOMIC_REMOVE(con->env->cons, con, OcilibConnectionDispose);

    FREE(con);

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionCommit
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibConnectionCommit
(
    OCI_Connection *con
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_CONNECTION, con
    );

    CHECK_PTR(OCI_IPC_CONNECTION, con);

    CHECK_OCI
    (
        OCITransCommit,
        con->handle, CTX_ERR, (ub4)OCI_DEFAULT
    );

    OCILIB_LOG(OCI_LOG_CAT_LIB, OCI_LOG_LEVEL_DEBUG, OCI_TEXT("handle=[%p] Commit"), con);

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionRollback
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibConnectionRollback
(
    OCI_Connection *con
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_CONNECTION, con
    );

    CHECK_PTR(OCI_IPC_CONNECTION, con);

    CHECK_OCI
    (
        OCITransRollback,
        con->handle, CTX_ERR, (ub4)OCI_DEFAULT
    );

    OCILIB_LOG(OCI_LOG_CAT_LIB, OCI_LOG_LEVEL_DEBUG, OCI_TEXT("handle=[%p] Rollback"), con);

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionSetAutoCommit
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibConnectionSetAutoCommit
(
    OCI_Connection *con,
    OCI_Boolean     enable
)
{
    SET_PROP
    (
        /* handle */ OCI_IPC_CONNECTION, con,
        /* member */ autocom, OCI_Boolean,
        /* value  */ enable
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionGetAutoCommit
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibConnectionGetAutoCommit
(
    OCI_Connection *con
)
{
    GET_PROP
    (
        /* result */ OCI_Boolean, FALSE,
        /* handle */ OCI_IPC_CONNECTION, con,
        /* member */ autocom
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionIsAlive
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibConnectionIsAlive
(
    OCI_Connection *con
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_CONNECTION, con
    );

    ub4 status = 0;
    ub4 size   = (ub4) sizeof(status);

    CHECK_PTR(OCI_IPC_CONNECTION, con);

    CHECK_ATTRIB_GET
    (
        OCI_HTYPE_SERVER, OCI_ATTR_SERVER_STATUS,
        con->svr, &status, &size
    );

    SET_RETVAL(status == OCI_SERVER_NORMAL);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionSetSessionTag
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibConnectionSetSessionTag
(
    OCI_Connection *con,
    const OCI_Char *tag
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_CONNECTION, con
    );

    CHECK_PTR(OCI_IPC_CONNECTION, con);

    FREE(con->sess_tag);

#if OCI_VERSION_COMPILE >= OCI_9_2

    if (tag && con->pool && (OCI_HTYPE_SPOOL == con->pool->kind))
    {
        con->sess_tag = OcilibStringDuplicate(con->env, tag, 0);
        CHECK_NULL(con->sess_tag);
    }

#else

    OCI_NOT_USED(tag);

#endif

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionGetSessionTag
 * --------------------------------------------------------------------------------------------- */

const OCI_Char * OcilibConnectionGetSessionTag
(
    OCI_Connection *con
)
{
    GET_PROP
    (
        /* result */ const OCI_Char*, NULL,
        /* handle */ OCI_IPC_CONNECTION, con,
        /* member */ sess_tag
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionGetConnectionString
 * --------------------------------------------------------------------------------------------- */

const OCI_Char * OcilibConnectionGetConnectionString
(
    OCI_Connection *con
)
{
    GET_PROP
    (
        /* result */ const OCI_Char*, NULL,
        /* handle */ OCI_IPC_CONNECTION, con,
        /* member */ db
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionGetUserName
 * --------------------------------------------------------------------------------------------- */

const OCI_Char * OcilibConnectionGetUserName
(
    OCI_Connection *con
)
{
    GET_PROP
    (
        /* result */ const OCI_Char*, NULL,
        /* handle */ OCI_IPC_CONNECTION, con,
        /* member */ user
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionChangePassword
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibConnectionChangePassword
(
    OCI_Connection *con,
    const OCI_Char *password
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_CONNECTION, con
    );

    CHECK_PTR(OCI_IPC_CONNECTION, con);
    CHECK_PTR(OCI_IPC_STRING,     password);

    if (OCI_CONN_LOGGED != con->cstate)
    {
        CHECK(OcilibConnectionLogon(con, password, NULL, NULL));
    }
    else
    {
        CHECK_OCI
        (
            OCIPasswordChange,
            con->handle, CTX_ERR,
            (OraText *) (con->user), (ub4) OcilibStringDBSize(con->user),
            (OraText *) (con->pwd), (ub4) OcilibStringDBSize(con->pwd),
            (OraText *) (password), (ub4) OcilibStringDBSize(password),
            OCI_DEFAULT
        );

        /* replace password in the connection and in the retained auth copy */

        OcilibStringSecureFree(con->env, con->pwd);
        con->pwd = OcilibStringDuplicate(con->env, password, 0);

        if (NULL != con->auth)
        {
            CHECK(OcilibAuthInfoSetCredentials(con->auth, con->user, password));
        }
    }

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionGetSessionMode
 * --------------------------------------------------------------------------------------------- */

OCI_SessionMode OcilibConnectionGetSessionMode
(
    OCI_Connection *con
)
{
    GET_PROP
    (
        /* result */ OCI_SessionMode, OCI_UNKNOWN,
        /* handle */ OCI_IPC_CONNECTION, con,
        /* member */ mode
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionGetServerVersionString
 * --------------------------------------------------------------------------------------------- */

const OCI_Char * OcilibConnectionGetServerVersionString
(
    OCI_Connection *con
)
{
    ENTER_FUNC
    (
        /* returns */ const OCI_Char*, NULL,
        /* context */ OCI_IPC_CONNECTION, con
    );

    OCI_Int32 dbsize = OCI_SIZE_BUFFER * (OCI_Int32)sizeof(dbtext);
    dbtext  * dbstr  = NULL;

    CHECK_PTR(OCI_IPC_CONNECTION, con);

    /* no version available in preliminary authentication mode */

    if (!con->ver_str && (!(con->mode & OCI_PRELIM_AUTH)))
    {
        OCI_Int32 ver_maj = 0;
        OCI_Int32 ver_min = 0;
        OCI_Int32 ver_rev = 0;

        ALLOC_DATA(OCI_IPC_STRING, con->ver_str, OCI_SIZE_BUFFER + 1);

        dbstr = (dbtext *) (con->ver_str);

#if OCI_VERSION_COMPILE >= OCI_18_1

        ub4 version = 0;

        if (con->env->version_runtime >= OCI_18_1)
        {
            CHECK_OCI
            (
                OCIServerRelease2,
                (dvoid *)con->handle, CTX_ERR, (OraText *)dbstr, (ub4)dbsize,
                (ub1)OCI_HTYPE_SVCCTX, &version, OCI_DEFAULT
            );
        }
        else

#endif

        {
            CHECK_OCI
            (
                OCIServerVersion,
                (dvoid *)con->handle, CTX_ERR,
                (OraText *)dbstr, (ub4)dbsize,
                (ub1)OCI_HTYPE_SVCCTX
            );
        }

#if OCI_VERSION_COMPILE >= OCI_18_1

        if (con->env->version_runtime >= OCI_18_1)
        {
            ver_maj = OCI_SERVER_RELEASE_REL(version);
            ver_min = OCI_SERVER_RELEASE_REL_UPD(version);
            ver_rev = OCI_SERVER_RELEASE_REL_UPD_REV(version);

            con->ver_num = (OCI_UInt32) OCI_VER_MAKE(ver_maj, ver_min, ver_rev);
        }
        else

#endif

        {
            OCI_Char* p = NULL;

            con->ver_str[(OCI_Size) ocharcount(dbsize)] = 0;

            /* parse server version string to find the version information
                **/

            for (p = con->ver_str; p && *p; p++)
            {
                if (oisdigit((unsigned char)*p) &&
                    (*(p + (OCI_Size)1) != 0) &&
                    (*(p + (OCI_Size)1) == OCI_TEXT('.') || (*(p + (OCI_Size)2) == OCI_TEXT('.'))))
                {
                    if (NB_ARG_VERSION == osscanf(p, OCI_TEXT("%d.%d.%d"),
                                                  (OCI_Int32*)&ver_maj,
                                                  (OCI_Int32*)&ver_min,
                                                  (OCI_Int32*)&ver_rev))
                    {
                        con->ver_num = (OCI_UInt32) OCI_VER_MAKE(ver_maj, ver_min, ver_rev);
                    }

                    break;
                }
            }
        }
    }

    SET_RETVAL((const OCI_Char*)con->ver_str);

    CLEANUP_AND_EXIT_FUNC
    (

        if (FAILURE)
        {
            FREE(con->ver_str);
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionGetServerMajorVersion
 * --------------------------------------------------------------------------------------------- */

OCI_UInt32 OcilibConnectionGetServerMajorVersion
(
    OCI_Connection *con
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_UInt32, OCI_UNKNOWN,
        /* context */ OCI_IPC_CONNECTION, con
    );

    CHECK_PTR(OCI_IPC_CONNECTION, con);

    if (OCI_UNKNOWN == con->ver_num)
    {
        OcilibConnectionGetServerVersionString(con);
    }

    SET_RETVAL((OCI_UInt32) OCI_VER_MAJ(con->ver_num));

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionGetServerMinorVersion
 * --------------------------------------------------------------------------------------------- */

OCI_UInt32 OcilibConnectionGetServerMinorVersion
(
    OCI_Connection *con
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_UInt32, OCI_UNKNOWN,
        /* context */ OCI_IPC_CONNECTION, con
    );

    CHECK_PTR(OCI_IPC_CONNECTION, con);

    if (OCI_UNKNOWN == con->ver_num)
    {
        OcilibConnectionGetServerVersionString(con);
    }

    SET_RETVAL((OCI_UInt32) OCI_VER_MIN(con->ver_num));

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionGetServerRevisionVersion
 * --------------------------------------------------------------------------------------------- */

OCI_UInt32 OcilibConnectionGetServerRevisionVersion
(
    OCI_Connection *con
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_UInt32, OCI_UNKNOWN,
        /* context */ OCI_IPC_CONNECTION, con
    );

    CHECK_PTR(OCI_IPC_CONNECTION, con);

    if (OCI_UNKNOWN == con->ver_num)
    {
        OcilibConnectionGetServerVersionString(con);
    }

    SET_RETVAL((OCI_UInt32) OCI_VER_REV(con->ver_num));

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionGetTransaction
 * --------------------------------------------------------------------------------------------- */

OCI_Transaction * OcilibConnectionGetTransaction
(
    OCI_Connection *con
)
{
    GET_PROP
    (
        /* result */ OCI_Transaction*, NULL,
        /* handle */ OCI_IPC_CONNECTION, con,
        /* member */ trs
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionSetTransaction
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibConnectionSetTransaction
(
    OCI_Connection  *con,
    OCI_Transaction *trans
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_CONNECTION, con
    );

    CHECK_PTR(OCI_IPC_CONNECTION,  con);
    CHECK_PTR(OCI_IPC_TRANSACTION, trans);

    if (NULL != con->trs)
    {
        CHECK(OcilibTransactionStop( con->trs));
    }

    CHECK_ATTRIB_SET
    (
        OCI_HTYPE_SVCCTX, OCI_ATTR_TRANS,
        con->handle, trans->handle, sizeof(trans->handle)
    );

    con->trs = trans;

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionGetVersion
 * --------------------------------------------------------------------------------------------- */

OCI_UInt32 OcilibConnectionGetVersion
(
    OCI_Connection *con
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_UInt32, OCI_UNKNOWN,
        /* context */ OCI_IPC_CONNECTION, con
    );

    CHECK_PTR(OCI_IPC_CONNECTION, con);

    /* return the minimum supported version */

    SET_RETVAL(OcilibConnectionGetMinSupportedVersion(con));

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionBreak
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibConnectionBreak
(
    OCI_Connection *con
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_CONNECTION, con
    );

    CHECK_PTR(OCI_IPC_CONNECTION, con);

    /* another thread may be blocked in OCI on this same connection holding con->err:
       lease a private error handle for the break */

    if (OCI_ETM_SHARED == ocilib_call_context.env->threading_mode)
    {
        /* acquisition failure: pass NULL rather than sharing con->err with the blocked operation;
           OCI tolerates NULL, the break still executes */

        OCIError *lease = OcilibErrorPoolAcquire(ocilib_call_context.env->err_pool);

        ocilib_call_context.err        = lease;
        ocilib_call_context.err_leased = (NULL != lease);
    }

    CHECK_OCI
    (
        OCIBreak,
        (dvoid*)con->handle, CTX_ERR
    );

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionEnableServerOutput
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibConnectionEnableServerOutput
(
    OCI_Connection *con,
    OCI_UInt32      bufsize,
    OCI_UInt32      arrsize,
    OCI_UInt32      lnsize
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_CONNECTION, con
    );

    CHECK_PTR(OCI_IPC_CONNECTION, con);

    /* initialize the output buffer on server side */

    ALLOC_DATA(OCI_IPC_SERVER_OUTPUT, con->svopt, 1);

    /* allocation internal buffer if needed */

    if (NULL == con->svopt->arrbuf)
    {
        const OCI_UInt32 charsize = sizeof(OCI_Char);

        const OCI_UInt32 max_lnsize = (con->ver_num >= OCI_10_2) ? OCI_OUPUT_LSIZE_10G : OCI_OUPUT_LSIZE;

        /* check parameter ranges (Oracle 10g increased the size of output line) */

        if (lnsize > max_lnsize)
        {
            lnsize = max_lnsize;
        }

        con->svopt->arrsize = arrsize;
        con->svopt->lnsize  = lnsize;

        /* allocate internal string (line) array */

        ALLOC_BUFFER(OCI_IPC_STRING, con->svopt->arrbuf, (con->svopt->lnsize + 1) * charsize, con->svopt->arrsize);
    }

    if (NULL == con->svopt->stmt)
    {
        con->svopt->stmt = OcilibStatementCreate(con);
        CHECK_NULL(con->svopt->stmt);
    }

    /* enable server output */

    CHECK(OcilibStatementPrepare(con->svopt->stmt, OCI_TEXT("BEGIN DBMS_OUTPUT.ENABLE(:n); END;")));
    CHECK_NULL(OcilibStatementBindUInt32(con->svopt->stmt, OCI_TEXT(":n"), &bufsize, OCI_BDM_IN));

    if (0 == bufsize)
    {
        OCI_Bind* bnd = OcilibStatementGetBind(con->svopt->stmt, 0);
        CHECK_NULL(bnd);

        CHECK(OcilibBindSetNull(bnd));
    }

    CHECK(OcilibStatementExecutePrepared(con->svopt->stmt));

    /* prepare the retrieval statement call */

    con->svopt->cursize = con->svopt->arrsize;

    CHECK(OcilibStatementPrepare(con->svopt->stmt, OCI_TEXT("BEGIN DBMS_OUTPUT.GET_LINES(:s, :i); END;")));

    CHECK_NULL(OcilibStatementBindStringArray
               (
                   con->svopt->stmt, OCI_TEXT(":s"),
                   (OCI_Char *) con->svopt->arrbuf,
                   con->svopt->lnsize,
                   con->svopt->arrsize,
                   OCI_BDM_OUT
               )
               );

    CHECK_NULL(OcilibStatementBindUInt32
               (
                   con->svopt->stmt, OCI_TEXT(":i"),
                   &con->svopt->cursize,
                   OCI_BDM_IN_OUT
               )
               );

    SET_SUCCESS();

    CLEANUP_AND_EXIT_FUNC
    (
        if (FAILURE)
        {
            OcilibConnectionDisableServerOutput(con);
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionDisableServerOutput
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibConnectionDisableServerOutput
(
    OCI_Connection *con
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_CONNECTION, con
    );

    CHECK_PTR(OCI_IPC_CONNECTION, con);

    if (NULL != con->svopt)
    {
        OcilibStatementExecute(con->svopt->stmt, OCI_TEXT("BEGIN DBMS_OUTPUT.DISABLE(); END;"));

        if (NULL != con->svopt->stmt)
        {
            OcilibStatementFree(con->svopt->stmt);
            con->svopt->stmt = NULL;
        }

        FREE(con->svopt->arrbuf);
        FREE(con->svopt);
    }

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionGetServerOutput
 * --------------------------------------------------------------------------------------------- */

const OCI_Char * OcilibConnectionGetServerOutput
(
    OCI_Connection *con
)
{
    ENTER_FUNC
    (
        /* returns */ const OCI_Char*, NULL,
        /* context */ OCI_IPC_CONNECTION, con
    );

    CHECK_PTR(OCI_IPC_CONNECTION, con);

    const OCI_Char *line = NULL;

    if (NULL != con->svopt)
    {
        if (0 == con->svopt->curpos || con->svopt->curpos >= con->svopt->cursize)
        {
            con->svopt->cursize = con->svopt->arrsize;

            CHECK(OcilibStatementExecutePrepared(con->svopt->stmt));

            con->svopt->curpos = 0;
        }

        if (con->svopt->cursize > 0)
        {
            const OCI_UInt32 charsize = sizeof(OCI_Char);

            line = (const OCI_Char*)(con->svopt->arrbuf + (OCI_Size)(((con->svopt->lnsize + 1) * charsize) * con->svopt->curpos++));
        }
    }

    SET_RETVAL(line);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionSetTrace
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibConnectionSetTrace
(
    OCI_Connection *con,
    OCI_TraceType   trace,
    const OCI_Char *value
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_CONNECTION, con
    );

    dbtext  * dbstr  = NULL;
    OCI_Int32 dbsize = 0;

    ub4 attrib = OCI_UNKNOWN;

    const OCI_Char* str = NULL;

    CHECK_PTR(OCI_IPC_CONNECTION, con);
    CHECK_ENUM_VALUE(trace, TraceTypeValues, OCI_TEXT("Trace Type"));

    /* allocate trace info structure only if trace functions are used */

    ALLOC_DATA(OCI_IPC_TRACE_INFO, con->trace, 1);

    /* set trace properties */

    if (con->trace)
    {
        switch (trace)
        {
            case OCI_TRC_IDENTITY:
            {
#if OCI_VERSION_COMPILE >= OCI_10_1
                attrib = OCI_ATTR_CLIENT_IDENTIFIER;
#endif
                SET_TRACE(identifier);
                break;
            }
            case OCI_TRC_MODULE:
            {
#if OCI_VERSION_COMPILE >= OCI_10_1
                attrib = OCI_ATTR_MODULE;
#endif
                SET_TRACE(module);
                break;
            }
            case OCI_TRC_ACTION:
            {
#if OCI_VERSION_COMPILE >= OCI_10_1
                attrib = OCI_ATTR_ACTION;
#endif
                SET_TRACE(action);
                break;
            }
            case OCI_TRC_DETAIL:
            {
#if OCI_VERSION_COMPILE >= OCI_10_1
                attrib = OCI_ATTR_CLIENT_INFO;
#endif
                SET_TRACE(info);
                break;
            }
            case OCI_TRC_OPERATION:
            {
#if OCI_VERSION_COMPILE >= OCI_12_1
                attrib = OCI_ATTR_DBOP;
#endif
                SET_TRACE(operation);
                break;
            }
        }
    }

#if OCI_VERSION_COMPILE >= OCI_10_1

    /* On success, we give the value to Oracle to record it in system views */

    if (attrib != OCI_UNKNOWN)
    {
        if (NULL != str)
        {
            dbstr  = (dbtext *) (str);
            dbsize = OcilibStringDBSize(str);
        }

        CHECK_ATTRIB_SET
        (
            OCI_HTYPE_SESSION, attrib,
            con->ses, dbstr, dbsize
        );
    }

#endif

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionGetTrace
 * --------------------------------------------------------------------------------------------- */

const OCI_Char * OcilibConnectionGetTrace
(
    OCI_Connection *con,
    OCI_TraceType   trace
)
{
    ENTER_FUNC
    (
        /* returns */ const OCI_Char*, NULL,
        /* context */ OCI_IPC_CONNECTION, con
    );

    CHECK_PTR(OCI_IPC_CONNECTION, con);
    CHECK_ENUM_VALUE(trace, TraceTypeValues, OCI_TEXT("Trace Type"));

    const OCI_Char *value = NULL;

    if (con->trace)
    {
        switch (trace)
        {
            case OCI_TRC_IDENTITY:
            {
                GET_TRACE(identifier);
                break;
            }
            case OCI_TRC_MODULE:
            {
                GET_TRACE(module);
                break;
            }
            case OCI_TRC_ACTION:
            {
                GET_TRACE(action);
                break;
            }
            case OCI_TRC_DETAIL:
            {
                GET_TRACE(info);
                break;
            }
            case OCI_TRC_OPERATION:
            {
                GET_TRACE(operation);
                break;
            }
        }
    }

    SET_RETVAL(value);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionPing
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibConnectionPing
(
    OCI_Connection *con
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_CONNECTION, con
    );

    CHECK_PTR(OCI_IPC_CONNECTION, con);

#if OCI_VERSION_COMPILE >= OCI_10_2

    if (con->env->version_runtime >= OCI_10_2)
    {
        CHECK_OCI
        (
            OCIPing, con->handle, CTX_ERR,
            (ub4)OCI_DEFAULT
        );
    }

#endif

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionSetTimeout
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibConnectionSetTimeout
(
    OCI_Connection *con,
    OCI_TimeoutType type,
    OCI_UInt32      value
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_CONNECTION, con
    );

    CHECK_PTR(OCI_IPC_CONNECTION, con);
    CHECK_ENUM_VALUE(type, TimeoutTypeValues, OCI_TEXT("timeout type"));

    OCI_Boolean success = FALSE;

#if OCI_VERSION_COMPILE >= OCI_12_1

    ub4 timeout = value;

    if (con->env->version_runtime >= OCI_12_1)
    {
        switch (type)
        {
            case OCI_NTO_SEND:
            {
                CHECK_ATTRIB_SET
                (
                    OCI_HTYPE_SERVER, OCI_ATTR_SEND_TIMEOUT,
                    con->svr, &timeout, sizeof(timeout)
                );
                success = TRUE;
                break;
            }
            case OCI_NTO_RECEIVE:
            {
                CHECK_ATTRIB_SET
                (
                    OCI_HTYPE_SERVER, OCI_ATTR_RECEIVE_TIMEOUT,
                    con->svr, &timeout, sizeof(timeout)
                );
                success = TRUE;
                break;
            }

  #if OCI_VERSION_COMPILE >= OCI_18_1

            case OCI_NTO_CALL:
            {
                if (con->env->version_runtime >= OCI_18_1)
                {
                    CHECK_ATTRIB_SET
                    (
                        OCI_HTYPE_SVCCTX, OCI_ATTR_CALL_TIMEOUT,
                        con->handle, &timeout, sizeof(timeout)
                    );
                    success = TRUE;
                }
                break;
            }

  #endif

        }
    }

#endif

    SET_RETVAL(success);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionGetTimeout
 * --------------------------------------------------------------------------------------------- */

OCI_UInt32 OcilibConnectionGetTimeout
(
    OCI_Connection *con,
    OCI_TimeoutType type
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_UInt32, 0,
        /* context */ OCI_IPC_CONNECTION, con
    );

    ub4 timeout = 0;

    CHECK_PTR(OCI_IPC_CONNECTION, con);
    CHECK_ENUM_VALUE(type, TimeoutTypeValues, OCI_TEXT("timeout type"));

#if OCI_VERSION_COMPILE >= OCI_12_1

    if (con->env->version_runtime >= OCI_12_1)
    {
        switch (type)
        {
            case OCI_NTO_SEND:
            {
                CHECK_ATTRIB_GET
                (
                    OCI_HTYPE_SERVER, OCI_ATTR_SEND_TIMEOUT,
                    con->svr, &timeout, NULL
                );
                break;
            }
            case OCI_NTO_RECEIVE:
            {
                CHECK_ATTRIB_GET
                (
                    OCI_HTYPE_SERVER, OCI_ATTR_RECEIVE_TIMEOUT,
                    con->svr, &timeout, NULL
                );
                break;
            }

  #if OCI_VERSION_COMPILE >= OCI_18_1

            case OCI_NTO_CALL:
            {
                if (con->env->version_runtime >= OCI_18_3)
                {
                    CHECK_ATTRIB_GET
                    (
                        OCI_HTYPE_SVCCTX, OCI_ATTR_CALL_TIMEOUT,
                        con->handle, &timeout, NULL
                    );
                }
                break;
            }

  #endif

        }
    }

#endif

    SET_RETVAL(timeout);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionGetDatabaseName
 * --------------------------------------------------------------------------------------------- */

const OCI_Char * OcilibConnectionGetDatabaseName
(
    OCI_Connection *con
)
{
    ENTER_FUNC
    (
        /* returns */ const OCI_Char *, NULL,
        /* context */ OCI_IPC_CONNECTION, con
    );

    CHECK_PTR(OCI_IPC_CONNECTION, con);

#if OCI_VERSION_COMPILE >= OCI_10_2

    if (NULL == con->db_name)
    {
        OCI_UInt32 size = 0;

        CHECK(OcilibStringGetAttribute(con, con->svr, OCI_HTYPE_SERVER,
                                       OCI_ATTR_DBNAME, &con->db_name, &size));
    }

#endif

    SET_RETVAL((const OCI_Char *) con->db_name);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionGetInstanceName
 * --------------------------------------------------------------------------------------------- */

const OCI_Char * OcilibConnectionGetInstanceName
(
    OCI_Connection *con
)
{
    ENTER_FUNC
    (
        /* returns */ const OCI_Char*, NULL,
        /* context */ OCI_IPC_CONNECTION, con
    );
    CHECK_PTR(OCI_IPC_CONNECTION, con);

#if OCI_VERSION_COMPILE >= OCI_10_2

    if (NULL == con->inst_name)
    {
        OCI_UInt32 size = 0;

        CHECK(OcilibStringGetAttribute(con, con->svr, OCI_HTYPE_SERVER,
                                       OCI_ATTR_INSTNAME, &con->inst_name, &size));
    }

#endif

    SET_RETVAL((const OCI_Char *)con->inst_name);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionGetServiceName
 * --------------------------------------------------------------------------------------------- */

const OCI_Char * OcilibConnectionGetServiceName
(
    OCI_Connection *con
)
{
    ENTER_FUNC
    (
        /* returns */ const OCI_Char*, NULL,
        /* context */ OCI_IPC_CONNECTION, con
    );
    CHECK_PTR(OCI_IPC_CONNECTION, con);

#if OCI_VERSION_COMPILE >= OCI_10_2

    if (NULL == con->service_name)
    {
        OCI_UInt32 size = 0;

        CHECK(OcilibStringGetAttribute(con, con->svr, OCI_HTYPE_SERVER,
                                       OCI_ATTR_SERVICENAME, &con->service_name, &size));
    }

#endif

    SET_RETVAL((const OCI_Char *)con->service_name);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionGetServerName
 * --------------------------------------------------------------------------------------------- */

const OCI_Char * OcilibConnectionGetServerName
(
    OCI_Connection *con
)
{
    ENTER_FUNC
    (
        /* returns */ const OCI_Char*, NULL,
        /* context */ OCI_IPC_CONNECTION, con
    );

    CHECK_PTR(OCI_IPC_CONNECTION, con);

#if OCI_VERSION_COMPILE >= OCI_10_2

    if (NULL == con->server_name)
    {
        OCI_UInt32 size = 0;

        CHECK(OcilibStringGetAttribute(con, con->svr, OCI_HTYPE_SERVER,
                                       OCI_ATTR_HOSTNAME, &con->server_name, &size));
    }

#endif

    SET_RETVAL((const OCI_Char *)con->server_name);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionGetDomainName
 * --------------------------------------------------------------------------------------------- */

const OCI_Char * OcilibConnectionGetDomainName
(
    OCI_Connection *con
)
{
    ENTER_FUNC
    (
        /* returns */ const OCI_Char*, NULL,
        /* context */ OCI_IPC_CONNECTION, con
    );
    CHECK_PTR(OCI_IPC_CONNECTION, con);

#if OCI_VERSION_COMPILE >= OCI_10_2

    if (NULL == con->domain_name)
    {
        OCI_UInt32 size = 0;

        CHECK(OcilibStringGetAttribute(con, con->svr, OCI_HTYPE_SERVER,
                                       OCI_ATTR_DBDOMAIN, &con->domain_name, &size));
    }

#endif

    SET_RETVAL((const OCI_Char *)con->domain_name);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionGetInstanceStartTime
 * --------------------------------------------------------------------------------------------- */

OCI_Timestamp * OcilibConnectionGetInstanceStartTime
(
    OCI_Connection *con
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Timestamp*, NULL,
        /* context */ OCI_IPC_CONNECTION, con
    );

    CHECK_PTR(OCI_IPC_CONNECTION, con);

#if OCI_VERSION_COMPILE >= OCI_10_2

    if (NULL == con->inst_startup)
    {
        OCIDateTime *handle = NULL;

        CHECK_ATTRIB_GET
        (
            OCI_HTYPE_SERVER, OCI_ATTR_INSTSTARTTIME,
            con->svr, &handle, NULL
        );

        con->inst_startup = OcilibTimestampInitialize(con->env, con, NULL, handle, OCI_TIMESTAMP);
        CHECK_NULL(con->inst_startup);
    }

#endif

    SET_RETVAL(con->inst_startup);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionIsTAFCapable
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibConnectionIsTAFCapable
(
    OCI_Connection *con
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_CONNECTION, con
    );

    OCI_Boolean value = FALSE;

    CHECK_PTR(OCI_IPC_CONNECTION, con);

#if OCI_VERSION_COMPILE >= OCI_10_2

    if (con->env->version_runtime >= OCI_10_2)
    {
        CHECK_ATTRIB_GET
        (
            OCI_HTYPE_SERVER, OCI_ATTR_TAF_ENABLED,
            con->svr, &value, NULL
        );
    }

#endif

    SET_RETVAL(value);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionSetTAFHandler
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibConnectionSetTAFHandler
(
    OCI_Connection *con,
    OCI_TAFHandler  handler,
    void           *ctx
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_CONNECTION, con
    );

    CHECK_PTR(OCI_IPC_CONNECTION, con);

    CHECK(OcilibConnectionIsTAFCapable(con));

#if OCI_VERSION_COMPILE >= OCI_10_2

    if (con->env->version_runtime >= OCI_10_2)
    {
        OCIFocbkStruct fo_struct;

        memset(&fo_struct, 0, sizeof(fo_struct));

        con->taf_handler     = handler;
        con->taf_handler_ctx = ctx;

        if (con->taf_handler)
        {
            fo_struct.callback_function = (OCICallbackFailover)OcilibCallbackFailOver;
            fo_struct.fo_ctx            = (dvoid *) con;
        }

        CHECK_ATTRIB_SET
        (
            OCI_HTYPE_SERVER, OCI_ATTR_FOCBK,
            con->svr, &fo_struct, 0
        );
    }

#endif

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionGetStatementCacheSize
 * --------------------------------------------------------------------------------------------- */

OCI_UInt32 OcilibConnectionGetStatementCacheSize
(
    OCI_Connection *con
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_UInt32, 0,
        /* context */ OCI_IPC_CONNECTION, con
    );

    ub4 cache_size = 0;

    CHECK_PTR(OCI_IPC_CONNECTION, con);

#if OCI_VERSION_COMPILE >= OCI_9_2

    if (con->env->version_runtime >= OCI_9_2)
    {
        CHECK_ATTRIB_GET
        (
            OCI_HTYPE_SVCCTX, OCI_ATTR_STMTCACHESIZE,
            con->handle, &cache_size, NULL
        );
    }

#endif

    SET_RETVAL(cache_size);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionSetStatementCacheSize
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibConnectionSetStatementCacheSize
(
    OCI_Connection *con,
    OCI_UInt32      value
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_CONNECTION, con
    );

    ub4 cache_size = value;

    CHECK_PTR(OCI_IPC_CONNECTION, con);

#if OCI_VERSION_COMPILE >= OCI_9_2

    if (con->env->version_runtime >= OCI_9_2)
    {
        CHECK_ATTRIB_SET
        (
            OCI_HTYPE_SVCCTX, OCI_ATTR_STMTCACHESIZE,
            con->handle, &cache_size, sizeof(cache_size)
        );
    }

#else

    OCI_NOT_USED(cache_size);

#endif

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionGetDefaultLobPrefetchSize
 * --------------------------------------------------------------------------------------------- */

OCI_UInt32 OcilibConnectionGetDefaultLobPrefetchSize
(
    OCI_Connection *con
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_UInt32, 0,
        /* context */ OCI_IPC_CONNECTION, con
    );

    ub4 prefetch_size = 0;

    CHECK_PTR(OCI_IPC_CONNECTION, con);

#if OCI_VERSION_COMPILE >= OCI_11_1

    if (OcilibConnectionIsVersionSupported(con, OCI_11_1))
    {
        CHECK_ATTRIB_GET
        (
            OCI_HTYPE_SESSION, OCI_ATTR_DEFAULT_LOBPREFETCH_SIZE,
            con->ses, &prefetch_size, NULL
        );
    }

#endif

    SET_RETVAL(prefetch_size);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionSetDefaultLobPrefetchSize
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibConnectionSetDefaultLobPrefetchSize
(
    OCI_Connection *con,
    OCI_UInt32      value
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_CONNECTION, con
    );

    ub4 prefetch_size = value;

    OCI_Boolean success = FALSE;

    CHECK_PTR(OCI_IPC_CONNECTION, con);

#if OCI_VERSION_COMPILE >= OCI_11_1

    if (OcilibConnectionIsVersionSupported(con, OCI_11_1))
    {
        CHECK_ATTRIB_SET
        (
            OCI_HTYPE_SESSION, OCI_ATTR_DEFAULT_LOBPREFETCH_SIZE,
            con->ses, &prefetch_size, sizeof(prefetch_size)
        );

        success = TRUE;
    }

#else

    OCI_NOT_USED(prefetch_size);

#endif

    SET_RETVAL(success);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionGetMaxCursors
 * --------------------------------------------------------------------------------------------- */

OCI_UInt32 OcilibConnectionGetMaxCursors
(
    OCI_Connection *con
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_UInt32, 0,
        /* context */ OCI_IPC_CONNECTION, con
    );

    ub4 max_cursors = 0;

    CHECK_PTR(OCI_IPC_CONNECTION, con);

#if OCI_VERSION_COMPILE >= OCI_12_1

    if (OcilibConnectionIsVersionSupported(con, OCI_11_1))
    {
        CHECK_ATTRIB_GET
        (
            OCI_HTYPE_SESSION, OCI_ATTR_MAX_OPEN_CURSORS,
            con->ses, &max_cursors, NULL
        );
    }

#endif

    SET_RETVAL(max_cursors);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionImmediate
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibConnectionImmediate
(
    OCI_Connection *con,
    const OCI_Char *sql,
    va_list         args
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_CONNECTION, con
    );

    OCI_Statement *stmt = NULL;

    CHECK_PTR(OCI_IPC_CONNECTION, con);
    CHECK_PTR(OCI_IPC_STRING,     sql);

    /* create statement */

    stmt = OcilibStatementCreate(con);
    CHECK_NULL(stmt);

    /* First, execute SQL */

    CHECK(OcilibStatementExecute(stmt, sql));

    /* get resultset and set up variables */

    if (OCI_CST_SELECT == OcilibStatementGetType(stmt))
    {
        CHECK(OcilibStatementFetchIntoUserVariables(stmt, args));
    }

    SET_SUCCESS();

    CLEANUP_AND_EXIT_FUNC
    (
        if (NULL != stmt)
        {
            OcilibStatementFree(stmt);
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibConnectionImmediateFormat
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibConnectionImmediateFormat
(
    OCI_Connection *con,
    const OCI_Char *sql,
    va_list         args
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_CONNECTION, con
    );

    OCI_Statement *stmt    = NULL;
    OCI_Char     * sql_fmt = NULL;

    va_list first_pass_args;
    va_list second_pass_args;

    va_copy(first_pass_args,  args);
    va_copy(second_pass_args, args);

    CHECK_PTR(OCI_IPC_CONNECTION, con);
    CHECK_PTR(OCI_IPC_STRING,     sql);

    /* create statement */

    stmt = OcilibStatementCreate(con);
    CHECK_NULL(stmt);

    /* first, get buffer size */

    OCI_Int32 size = OcilibFormatParseSql(stmt, NULL, sql, &first_pass_args);
    CHECK(size > 0);

    /* allocate buffer */

    ALLOC_DATA(OCI_IPC_STRING, sql_fmt, size + 1);

    /* format buffer */

    size = OcilibFormatParseSql(stmt, sql_fmt, sql, &second_pass_args);
    CHECK(size > 0);

    /* prepare and execute SQL buffer */

    CHECK(OcilibStatementPrepareInternal(stmt, sql_fmt));
    CHECK(OcilibStatementExecuteInternal(stmt, OCI_DEFAULT));

    /* get resultset and set up variables */

    if (OCI_CST_SELECT == OcilibStatementGetType(stmt))
    {
        CHECK(OcilibStatementFetchIntoUserVariables(stmt, second_pass_args));
    }

    SET_SUCCESS();

    CLEANUP_AND_EXIT_FUNC
    (
        va_end(first_pass_args);
        va_end(second_pass_args);

        if (NULL != stmt)
        {
            OcilibStatementFree(stmt);
        }

        FREE(sql_fmt);
    );
}
