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

#include "database.h"

#include "array.h"
#include "authinfo.h"
#include "connection.h"
#include "error.h"
#include "macros.h"
#include "statement.h"
#include "stringutils.h"
#include "transaction.h"

/* --------------------------------------------------------------------------------------------- *
 * OcilibDatabaseValidateAdminAuth
 * --------------------------------------------------------------------------------------------- */

static OCI_Boolean OcilibDatabaseValidateAdminAuth
(
    OCI_Environment    *env,
    const OCI_AuthInfo *auth
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_ENVIRONMENT, env
    );

    CHECK_PTR(OCI_IPC_AUTH_INFO, auth);

    /* the authentication handle must belong to the operation environment */

    if (auth->env != env)
    {
        THROW(OcilibExceptionInvalidCombination,
              OCI_TEXT("authentication information handle belongs to another environment"));
    }

    /* the only valid database administration session modes are SYSDBA or
       SYSOPER combined with explicit preliminary authentication.
       Preliminary authentication is normalized internally for the phases
       where Oracle does not use it */

    if (auth->mode != (OCI_SESSION_SYSDBA  | OCI_SESSION_PRELIM_AUTH) &&
        auth->mode != (OCI_SESSION_SYSOPER | OCI_SESSION_PRELIM_AUTH))
    {
        THROW(OcilibExceptionInvalidCombination,
              OCI_TEXT("database administration requires OCI_SESSION_SYSDBA or OCI_SESSION_SYSOPER combined with OCI_SESSION_PRELIM_AUTH"));
    }

    /* n-tier proxy authentication is meaningless for a dedicated privileged
       server connection */

    if (OcilibAuthInfoHasProxyIdentity(auth) || NULL != auth->proxy_connection)
    {
        THROW(OcilibExceptionInvalidCombination,
              OCI_TEXT("database administration does not support proxy authentication"));
    }

    /* shard routing is irrelevant to instance administration */

    if (NULL != auth->sharding_key || NULL != auth->sharding_super_key)
    {
        THROW(OcilibExceptionInvalidCombination,
              OCI_TEXT("database administration does not support sharding keys"));
    }

    /* token based administrative startup/shutdown is not a validated Oracle
       use case */

    if (OcilibAuthInfoHasTokenMaterial(auth) || NULL != auth->token_callback)
    {
        THROW(OcilibExceptionInvalidCombination,
              OCI_TEXT("database administration does not support token authentication"));
    }

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibDatabaseStartup
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibDatabaseStartup
(
    OCI_Environment      *env,
    const OCI_AuthInfo   *auth,
    const OCI_Char       *db,
    OCI_DatabaseStartMode start_mode,
    OCI_DatabaseStartFlag start_flag,
    const OCI_Char       *spfile
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_ENVIRONMENT, env
    );

    OCI_Connection *con  = NULL;
    OCI_Statement  *stmt = NULL;
    OCI_AuthInfo   *copy = NULL;

#if OCI_VERSION_COMPILE >= OCI_10_2

    OCIAdmin* adm = NULL;

#endif

    CHECK_PTR(OCI_IPC_ENVIRONMENT, env);
    CHECK_REMOTE_DBS_CONTROL_ENABLED();
    CHECK(OcilibDatabaseValidateAdminAuth(env, auth));

#if OCI_VERSION_COMPILE >= OCI_10_2

    if (start_mode & OCI_DB_SPM_START)
    {
        /* connect with the caller supplied preliminary authentication mode.
           The authentication material is passed directly: the connection
           retains its own copy internally — only the second leg below needs
           a copy, to mask out the preliminary authentication mode */

        con = OcilibConnectionCreate(auth, NULL, db, NULL);
        CHECK_NULL(con);

        if (IS_STRING_VALID(spfile))
        {
            /* allocate administration handle */

            CHECK(OcilibMemoryAllocHandle(env, env->handle, (dvoid **) (void *) &adm, OCI_HTYPE_ADMIN));

            /* set client file if provided */

            CHECK_ATTRIB_SET
            (
                OCI_HTYPE_ADMIN, OCI_ATTR_ADMIN_PFILE,
                adm, (dbtext *) (spfile), OcilibStringDBSize(spfile),
                env->err
            );
        }

        /* startup DB */

        CHECK_OCI
        (
            con->err,
            OCIDBStartup,
            con->handle, con->err,
            (OCIAdmin *) adm, OCI_DEFAULT,
            start_flag
        );

        OcilibConnectionFree(con);
        con = NULL;
    }

    /* connect in regular privileged mode: preliminary authentication is only
       used for the startup phase and masked out here because Oracle does not
       use it for mount/open stages */

    copy = OcilibAuthInfoClone(auth);
    CHECK_NULL(copy);

    copy->mode &= ~(OCI_UInt32) OCI_SESSION_PRELIM_AUTH;

    con = OcilibConnectionCreate(copy, NULL, db, NULL);
    CHECK_NULL(con);

    OcilibAuthInfoFree(copy);
    copy = NULL;

    /* alter database */

    stmt = OcilibStatementCreate(con);
    CHECK_NULL(stmt);

    /* mount database */

    if (start_mode & OCI_DB_SPM_MOUNT)
    {
        CHECK(OcilibStatementExecute(stmt, OCI_TEXT("ALTER DATABASE MOUNT")));
    }

    /* open database */

    if (start_mode & OCI_DB_SPM_OPEN)
    {
        CHECK(OcilibStatementExecute(stmt, OCI_TEXT("ALTER DATABASE OPEN")));
    }

    SET_SUCCESS();

    CLEANUP_AND_EXIT_FUNC
    (

        if (NULL != copy)
        {
            OcilibAuthInfoFree(copy);
        }

        if (NULL != stmt)
        {
            OcilibStatementFree(stmt);
        }

        if (NULL != con)
        {
            OcilibConnectionFree(con);
        }

        if (NULL != adm)
        {
            OcilibMemoryFreeHandle(env, adm, OCI_HTYPE_ADMIN);
        }
    );

#else

    OCI_NOT_USED(env);
    OCI_NOT_USED(auth);
    OCI_NOT_USED(db);
    OCI_NOT_USED(start_mode);
    OCI_NOT_USED(start_flag);
    OCI_NOT_USED(spfile);
    OCI_NOT_USED(con);
    OCI_NOT_USED(stmt);
    OCI_NOT_USED(copy);

    CHECK(FALSE);

    EXIT_FUNC();

#endif

}

/* --------------------------------------------------------------------------------------------- *
 * OcilibDatabaseShutdown
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibDatabaseShutdown
(
    OCI_Environment         *env,
    const OCI_AuthInfo      *auth,
    const OCI_Char          *db,
    OCI_DatabaseShutdownMode shut_mode,
    OCI_DatabaseShutdownFlag shut_flag
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_ENVIRONMENT, env
    );

    OCI_Connection *con  = NULL;
    OCI_Statement  *stmt = NULL;
    OCI_AuthInfo   *copy = NULL;

    CHECK_PTR(OCI_IPC_ENVIRONMENT, env);
    CHECK_REMOTE_DBS_CONTROL_ENABLED();
    CHECK(OcilibDatabaseValidateAdminAuth(env, auth));

#if OCI_VERSION_COMPILE >= OCI_10_2

    /* connect in regular privileged mode: Oracle requires an active regular
       SYSDBA/SYSOPER session for shutdown, so preliminary authentication is
       masked out even though the caller must supply it for uniformity with
       database startup */

    copy = OcilibAuthInfoClone(auth);
    CHECK_NULL(copy);

    copy->mode &= ~(OCI_UInt32) OCI_SESSION_PRELIM_AUTH;

    con = OcilibConnectionCreate(copy, NULL, db, NULL);
    CHECK_NULL(con);

    OcilibAuthInfoFree(copy);
    copy = NULL;

    /* delete current transaction before the abort */

    if (NULL != con->trs && (OCI_DB_SDF_ABORT == shut_flag))
    {
        OcilibTransactionFree(con->trs);
        con->trs = NULL;
    }

    /* start shutdown */

    if (shut_mode & OCI_DB_SDM_SHUTDOWN)
    {
        /* start shutdown process */

        CHECK_OCI
        (
            con->err,
            OCIDBShutdown,
            con->handle, con->err,
            (OCIAdmin *) NULL,
            shut_flag
        );
    }

    /* alter database if we are not in abort mode */

    if (OCI_DB_SDF_ABORT != shut_flag)
    {
        stmt = OcilibStatementCreate(con);
        CHECK_NULL(stmt);

        /* close database */

        if (shut_mode & OCI_DB_SDM_CLOSE)
        {
            CHECK(OcilibStatementExecute(stmt, OCI_TEXT("ALTER DATABASE CLOSE NORMAL")));
        }

        /* unmount database */

        if (shut_mode & OCI_DB_SDM_DISMOUNT)
        {
            CHECK(OcilibStatementExecute(stmt, OCI_TEXT("ALTER DATABASE DISMOUNT")));
        }

        OcilibStatementFree(stmt);
        stmt = NULL;

        /* delete current transaction before the shutdown */

        if (NULL != con->trs)
        {
            OcilibTransactionFree(con->trs);
            con->trs = NULL;
        }

        /* do the final shutdown if we are not in abort mode */

        CHECK_OCI
        (
            con->err,
            OCIDBShutdown,
            con->handle, con->err,
            (OCIAdmin *) 0,
            OCI_DBSHUTDOWN_FINAL
        );

        OcilibConnectionFree(con);
        con = NULL;
    }

    SET_SUCCESS();

#else

    OCI_NOT_USED(env);
    OCI_NOT_USED(auth);
    OCI_NOT_USED(db);
    OCI_NOT_USED(shut_mode);
    OCI_NOT_USED(shut_flag);
    OCI_NOT_USED(con);
    OCI_NOT_USED(stmt);
    OCI_NOT_USED(copy);

#endif

    CLEANUP_AND_EXIT_FUNC
    (
        if (NULL != copy)
        {
            OcilibAuthInfoFree(copy);
        }

        if (NULL != stmt)
        {
            OcilibStatementFree(stmt);
        }

        if (NULL != con)
        {
            OcilibConnectionFree(con);
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibDatabaseChangePassword
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibDatabaseChangePassword
(
    OCI_Environment    *env,
    const OCI_AuthInfo *auth,
    const OCI_Char     *db,
    const OCI_Char     *new_pwd
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_ENVIRONMENT, env
    );

    OCI_Connection* con = NULL;

    CHECK_PTR(OCI_IPC_ENVIRONMENT, env);
    CHECK_PTR(OCI_IPC_AUTH_INFO, auth);
    CHECK_PTR(OCI_IPC_STRING, new_pwd);

    if (auth->env != env)
    {
        THROW(OcilibExceptionInvalidCombination,
              OCI_TEXT("authentication information handle belongs to another environment"));
    }

    CHECK_PTR(OCI_IPC_STRING, auth->user);
    CHECK_PTR(OCI_IPC_STRING, auth->password);

    /* create a connection in auth mode */

    con = OcilibConnectionAllocate(env, NULL, db, auth->user, auth->password, OCI_AUTH);
    CHECK_NULL(con);

    /* ConnectionLogon() will reset the password  */

    CHECK(OcilibConnectionAttach(con));
    CHECK(OcilibConnectionLogon(con, new_pwd, NULL, NULL));

    SET_SUCCESS();

    CLEANUP_AND_EXIT_FUNC
    (
        if (NULL != con)
        {
            OcilibConnectionFree(con);
        }
    );
}