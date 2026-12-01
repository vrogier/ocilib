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

#include "authinfo.h"

#include "error.h"
#include "list.h"
#include "macros.h"
#include "shardingkey.h"
#include "stringutils.h"

/* --------------------------------------------------------------------------------------------- *
 * OcilibAuthInfoCreate
 * --------------------------------------------------------------------------------------------- */

OCI_AuthInfo * OcilibAuthInfoCreate
(
    OCI_Environment *env
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_AuthInfo*, NULL,
        /* context */ OCI_IPC_ENVIRONMENT, env
    );

    OCI_AuthInfo *auth = NULL;

    CHECK_PTR(OCI_IPC_ENVIRONMENT, env);

    ALLOC_HANDLE(OCI_IPC_AUTH_INFO, auth);

    CLEANUP_AND_EXIT_FUNC
    (
        if (FAILURE && NULL != auth)
        {
            OcilibAuthInfoFree(auth);
            auth = NULL;
        }

        SET_RETVAL(auth);
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibAuthInfoFree
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibAuthInfoFree
(
    OCI_AuthInfo *auth
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_AUTH_INFO, auth
    );

    CHECK_PTR(OCI_IPC_AUTH_INFO, auth);

    FREE(auth->user);
    OcilibStringSecureFree(auth->env, auth->password);
    FREE(auth->proxy_client_name);
    FREE(auth->proxy_distinguished_name);
    FREE(auth->proxy_certificate);
    OcilibStringSecureFree(auth->env, auth->token);
    OcilibStringSecureFree(auth->env, auth->token_iam_private_key);

    if (NULL != auth->proxy_initial_roles)
    {
        for (OCI_UInt32 i = 0; i < auth->proxy_initial_role_count; i++)
        {
            FREE(auth->proxy_initial_roles[i]);
        }

        FREE(auth->proxy_initial_roles);
    }

    OcilibErrorResetSource(NULL, auth);

    FREE(auth);

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibAuthInfoSetCredentials
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibAuthInfoSetCredentials
(
    OCI_AuthInfo   *auth,
    const OCI_Char *user,
    const OCI_Char *pwd
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_AUTH_INFO, auth
    );

    CHECK_PTR(OCI_IPC_AUTH_INFO, auth);

    FREE(auth->user);
    OcilibStringSecureFree(auth->env, auth->password);

    /* empty strings are normalized to NULL: validation tests presence with
       NULL while logon tests it with IS_STRING_VALID — an empty string must
       not mean both "present" and "absent" depending on the consumer. This
       is also the only way for C++ callers (whose strings are never NULL)
       to clear a value */

    auth->user     = IS_STRING_VALID(user) ? OcilibStringDuplicate(auth->env, user, 0) : NULL;
    auth->password = IS_STRING_VALID(pwd)  ? OcilibStringDuplicate(auth->env, pwd, 0)  : NULL;

    /* allocation failure check (NULL is a legal value here, so test the source) */

    if (IS_STRING_VALID(user)) CHECK_NULL(auth->user);
    if (IS_STRING_VALID(pwd))  CHECK_NULL(auth->password);

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibAuthInfoSetProxyClientName
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibAuthInfoSetProxyClientName
(
    OCI_AuthInfo   *auth,
    const OCI_Char *name
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_AUTH_INFO, auth
    );

    CHECK_PTR(OCI_IPC_AUTH_INFO, auth);

    FREE(auth->proxy_client_name);
    auth->proxy_client_name = IS_STRING_VALID(name) ? OcilibStringDuplicate(auth->env, name, 0) : NULL;

    if (IS_STRING_VALID(name)) CHECK_NULL(auth->proxy_client_name);

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibAuthInfoSetProxyDistinguishedName
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibAuthInfoSetProxyDistinguishedName
(
    OCI_AuthInfo   *auth,
    const OCI_Char *name
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_AUTH_INFO, auth
    );

    CHECK_PTR(OCI_IPC_AUTH_INFO, auth);

    FREE(auth->proxy_distinguished_name);
    auth->proxy_distinguished_name = IS_STRING_VALID(name) ? OcilibStringDuplicate(auth->env, name, 0) : NULL;

    if (IS_STRING_VALID(name)) CHECK_NULL(auth->proxy_distinguished_name);

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibAuthInfoSetProxyCertificate
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibAuthInfoSetProxyCertificate
(
    OCI_AuthInfo        *auth,
    const unsigned char *data,
    OCI_UInt32           size
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_AUTH_INFO, auth
    );

    CHECK_PTR(OCI_IPC_AUTH_INFO, auth);

    FREE(auth->proxy_certificate);
    auth->proxy_certificate      = NULL;
    auth->proxy_certificate_size = 0;

    if (NULL != data && size > 0)
    {
        auth->proxy_certificate = (unsigned char *) OcilibMemoryAlloc(auth->env, OCI_IPC_VOID, size, 1, TRUE);
        CHECK_NULL(auth->proxy_certificate);

        memcpy(auth->proxy_certificate, data, size);
        auth->proxy_certificate_size = size;
    }

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibAuthInfoSetProxyInitialRoles
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibAuthInfoSetProxyInitialRoles
(
    OCI_AuthInfo    *auth,
    const OCI_Char **roles,
    OCI_UInt32       count
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_AUTH_INFO, auth
    );

    CHECK_PTR(OCI_IPC_AUTH_INFO, auth);

    if (NULL != auth->proxy_initial_roles)
    {
        for (OCI_UInt32 i = 0; i < auth->proxy_initial_role_count; i++)
        {
            FREE(auth->proxy_initial_roles[i]);
        }

        FREE(auth->proxy_initial_roles);
        auth->proxy_initial_roles      = NULL;
        auth->proxy_initial_role_count = 0;
    }

    if (NULL != roles && count > 0)
    {
        auth->proxy_initial_roles = (OCI_Char **) OcilibMemoryAlloc(auth->env, OCI_IPC_VOID, sizeof(OCI_Char *), count, TRUE);
        CHECK_NULL(auth->proxy_initial_roles);

        auth->proxy_initial_role_count = count;

        for (OCI_UInt32 i = 0; i < count; i++)
        {
            auth->proxy_initial_roles[i] = OcilibStringDuplicate(auth->env, NULL != roles[i] ? roles[i] : OCI_TEXT(""), 0);
            CHECK_NULL(auth->proxy_initial_roles[i]);
        }
    }

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibAuthInfoSetProxyConnection
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibAuthInfoSetProxyConnection
(
    OCI_AuthInfo   *auth,
    OCI_Connection *con
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_AUTH_INFO, auth
    );

    CHECK_PTR(OCI_IPC_AUTH_INFO, auth);

    /* retained borrowed reference: the proxy connection is not owned by the
       authentication handle and must outlive all sessions derived from it */

    auth->proxy_connection = con;

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibAuthInfoSetShardingKeys
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibAuthInfoSetShardingKeys
(
    OCI_AuthInfo    *auth,
    OCI_ShardingKey *skey,
    OCI_ShardingKey *sskey
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_AUTH_INFO, auth
    );

    CHECK_PTR(OCI_IPC_AUTH_INFO, auth);

    /* retained borrowed references: sharding keys are not owned by the handle */

    auth->sharding_key       = skey;
    auth->sharding_super_key = sskey;

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibAuthInfoSetSessionMode
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibAuthInfoSetSessionMode
(
    OCI_AuthInfo   *auth,
    OCI_SessionMode mode
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_AUTH_INFO, auth
    );

    CHECK_PTR(OCI_IPC_AUTH_INFO, auth);

    /* administrative privileges are mutually exclusive */

    const OCI_UInt32 admin = (OCI_UInt32) mode &
                             (OCI_SESSION_SYSDBA | OCI_SESSION_SYSOPER | OCI_SESSION_SYSASM |
                                 OCI_SESSION_SYSBKP | OCI_SESSION_SYSDGD | OCI_SESSION_SYSKMT |
                                 OCI_SESSION_SYSRAC);

    if (0 != (admin & (admin - 1)))
    {
        THROW(OcilibExceptionInvalidCombination,
              OCI_TEXT("administrative session privileges are mutually exclusive"));
    }

    /* preliminary authentication is only meaningful for database
       startup/shutdown through SYSDBA or SYSOPER */

    if ((mode & OCI_SESSION_PRELIM_AUTH) &&
        !(mode & (OCI_SESSION_SYSDBA | OCI_SESSION_SYSOPER)))
    {
        THROW(OcilibExceptionInvalidCombination,
              OCI_TEXT("preliminary authentication requires SYSDBA or SYSOPER"));
    }

    /* reject bits outside the known session mode mask */

    const OCI_UInt32 known = (OCI_UInt32)
                             (OCI_SESSION_SYSDBA | OCI_SESSION_SYSOPER | OCI_SESSION_SYSASM |
                                 OCI_SESSION_SYSBKP | OCI_SESSION_SYSDGD | OCI_SESSION_SYSKMT |
                                 OCI_SESSION_SYSRAC | OCI_SESSION_PRELIM_AUTH);

    if (((OCI_UInt32) mode & ~known) != 0)
    {
        THROW(OcilibExceptionArgInvalidValue, OCI_TEXT("mode"), mode);
    }

    auth->mode = mode;

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibAuthInfoHasProxyIdentity
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibAuthInfoHasProxyIdentity
(
    const OCI_AuthInfo *auth
)
{
    return NULL != auth &&
           (NULL != auth->proxy_client_name        ||
               NULL != auth->proxy_distinguished_name  ||
               NULL != auth->proxy_certificate         ||
               NULL != auth->proxy_initial_roles);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibAuthInfoHasTokenMaterial
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibAuthInfoHasTokenMaterial
(
    const OCI_AuthInfo *auth
)
{
    return NULL != auth &&
           (NULL != auth->token                 ||
               NULL != auth->token_callback        ||
               NULL != auth->token_iam_private_key);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibAuthInfoNormalizePrivateKey
 * --------------------------------------------------------------------------------------------- */

void OcilibAuthInfoNormalizePrivateKey
(
    OCI_Char *key
)
{
    /* OCI expects the base64 body of the PKCS#8 key: strip the PEM armor
       ("-----BEGIN PRIVATE KEY-----" / "-----END PRIVATE KEY-----") and
       whitespaces. Base64 never contains '-' */

    if (NULL != key)
    {
        const OCI_Char *src = key;
        OCI_Char       *dst = key;

        while (0 != *src)
        {
            if ('-' == *src)
            {
                /* skip the armor label up to and including its closing dashes */

                while ('-' == *src)
                {
                    src++;
                }

                while (0 != *src && '-' != *src)
                {
                    src++;
                }

                while ('-' == *src)
                {
                    src++;
                }
            }
            else if (' ' == *src || '\t' == *src || '\r' == *src || '\n' == *src)
            {
                src++;
            }
            else
            {
                *dst++ = *src++;
            }
        }

        *dst = 0;
    }
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibAuthInfoSetTokenMaterial (file local helper)
 * --------------------------------------------------------------------------------------------- */

static OCI_Boolean OcilibAuthInfoSetTokenMaterial
(
    OCI_AuthInfo   *auth,
    const OCI_Char *token,
    OCI_Boolean     is_bearer,
    const OCI_Char *iam_private_key
)
{
    /* file local helper without its own call context:
       memory primitives are invoked directly instead of the FREE() macro.
       Empty strings are normalized to NULL — see OcilibAuthInfoSetCredentials() */

    OcilibStringSecureFree(auth->env, auth->token);
    OcilibStringSecureFree(auth->env, auth->token_iam_private_key);

    auth->token                 = IS_STRING_VALID(token)           ? OcilibStringDuplicate(auth->env, token, 0)           : NULL;
    auth->token_iam_private_key = IS_STRING_VALID(iam_private_key) ? OcilibStringDuplicate(auth->env, iam_private_key, 0) : NULL;
    auth->token_is_bearer       = is_bearer;

    OcilibAuthInfoNormalizePrivateKey(auth->token_iam_private_key);

    /* allocation failure check: NULL is a legal value, so test the source */

    OCI_Boolean res = TRUE;

    if ((IS_STRING_VALID(token)           && NULL == auth->token) ||
        (IS_STRING_VALID(iam_private_key) && NULL == auth->token_iam_private_key))
    {
        res = FALSE;
    }

    return res;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibAuthInfoSetBearerToken
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibAuthInfoSetBearerToken
(
    OCI_AuthInfo   *auth,
    const OCI_Char *token
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_AUTH_INFO, auth
    );

    CHECK_PTR(OCI_IPC_AUTH_INFO, auth);
    CHECK_PTR(OCI_IPC_STRING, token);

    CHECK(OcilibAuthInfoSetTokenMaterial(auth, token, TRUE, NULL));

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibAuthInfoSetIAMToken
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibAuthInfoSetIAMToken
(
    OCI_AuthInfo   *auth,
    const OCI_Char *token,
    const OCI_Char *iam_private_key
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_AUTH_INFO, auth
    );

    CHECK_PTR(OCI_IPC_AUTH_INFO, auth);
    CHECK_PTR(OCI_IPC_STRING, token);
    CHECK_PTR(OCI_IPC_STRING, iam_private_key);

    CHECK(OcilibAuthInfoSetTokenMaterial(auth, token, FALSE, iam_private_key));

    if (NULL == auth->token_iam_private_key || 0 == auth->token_iam_private_key[0])
    {
        OcilibAuthInfoSetTokenMaterial(auth, NULL, FALSE, NULL);

        THROW(OcilibExceptionInvalidCombination,
              OCI_TEXT("the IAM private key is empty once its PEM armor is removed"));
    }

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibAuthInfoSetTokenCallback
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibAuthInfoSetTokenCallback
(
    OCI_AuthInfo         *auth,
    OCI_AuthTokenCallback callback,
    void                 *ctx
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_AUTH_INFO, auth
    );

    CHECK_PTR(OCI_IPC_AUTH_INFO, auth);

    auth->token_callback     = callback;
    auth->token_callback_ctx = ctx;

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibAuthInfoClone
 * --------------------------------------------------------------------------------------------- */

OCI_AuthInfo * OcilibAuthInfoClone
(
    const OCI_AuthInfo *auth
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_AuthInfo*, NULL,
        /* context */ OCI_IPC_ENVIRONMENT, NULL != auth ? auth->env : NULL
    );

    OCI_AuthInfo *copy = NULL;

    CHECK_PTR(OCI_IPC_AUTH_INFO, auth);

    copy = OcilibAuthInfoCreate(auth->env);
    CHECK_NULL(copy);

    /* scalar material is retained as independent copies through the setters
       (single source of truth for the copy logic). proxy_connection and
       sharding keys are retained borrowed references: copied as-is, they must
       outlive the copy. The token callback and its context are retained as-is:
       token renewal remains functional on sessions derived from the copy */

    CHECK(OcilibAuthInfoSetCredentials(copy, auth->user, auth->password));
    CHECK(OcilibAuthInfoSetProxyClientName(copy, auth->proxy_client_name));
    CHECK(OcilibAuthInfoSetProxyDistinguishedName(copy, auth->proxy_distinguished_name));
    CHECK(OcilibAuthInfoSetProxyCertificate(copy, auth->proxy_certificate, auth->proxy_certificate_size));
    CHECK(OcilibAuthInfoSetProxyInitialRoles(copy, (const OCI_Char **) auth->proxy_initial_roles, auth->proxy_initial_role_count));
    CHECK(OcilibAuthInfoSetProxyConnection(copy, auth->proxy_connection));
    CHECK(OcilibAuthInfoSetShardingKeys(copy, auth->sharding_key, auth->sharding_super_key));
    CHECK(OcilibAuthInfoSetTokenCallback(copy, auth->token_callback, auth->token_callback_ctx));

    CHECK(OcilibAuthInfoSetTokenMaterial(copy, auth->token, auth->token_is_bearer, auth->token_iam_private_key));

    copy->mode = auth->mode;

    CLEANUP_AND_EXIT_FUNC
    (
        if (FAILURE && NULL != copy)
        {
            OcilibAuthInfoFree(copy);
            copy = NULL;
        }

        SET_RETVAL(copy);
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibAuthInfoStripBorrowedReferences
 * --------------------------------------------------------------------------------------------- */

void OcilibAuthInfoStripBorrowedReferences
(
    OCI_AuthInfo *auth
)
{
    if (NULL != auth)
    {
        auth->token_callback      = NULL;
        auth->token_callback_ctx  = NULL;
        auth->proxy_connection    = NULL;
        auth->sharding_key        = NULL;
        auth->sharding_super_key  = NULL;
    }
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibAuthInfoValidate
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibAuthInfoValidate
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

    if (NULL != auth)
    {
        /* token based authentication rules */

        if (OcilibAuthInfoHasTokenMaterial(auth))
        {
#if OCI_VERSION_COMPILE >= OCI_19_13

            /* runtime feature availability is token type dependent and Oracle
               version line dependent (Oracle OCI Programmer's Guide and
               Database Security Guide):
               - IAM proof-of-possession tokens : 19.13+, 21.5+ (limited) or 23ai+
               - OAuth2 bearer tokens           : 19.16+ or 23ai+ (not 21c) */

            {
                const OCI_UInt32 ver = env->version_runtime;
                const OCI_UInt32 maj = OCI_VER_MAJ(ver);

                /* bearer tokens : 19.16+ or 23ai+ (never supported on 21c)
                   IAM tokens    : 19.13+, 21.5+ (limited) or 23ai+ */

                const OCI_Boolean bearer_supported = (19 == maj && ver >= OCI_VER_MAKE(19, 16, 0)) || maj >= 23;
                const OCI_Boolean iam_supported    = (19 == maj && ver >= OCI_VER_MAKE(19, 13, 0)) ||
                                                     (21 == maj && ver >= OCI_VER_MAKE(21,  5, 0)) || maj >= 23;

                const OCI_Boolean supported = auth->token_is_bearer ? bearer_supported : iam_supported;

                if (!supported)
                {
                    THROW(OcilibExceptionNotAvailable, OCI_FEATURE_TOKEN_AUTH);
                }
            }

            /* tokens are an external credential: the token carries the
               identity (external authentication is required) */

            if (NULL != auth->user || NULL != auth->password)
            {
                THROW(OcilibExceptionInvalidCombination,
                      OCI_TEXT("token-based authentication cannot be combined with user/password credentials"));
            }

            if (NULL != auth->token_callback && NULL == auth->token)
            {
                THROW(OcilibExceptionInvalidCombination,
                      OCI_TEXT("a token renewal callback requires an initial token"));
            }

            if (NULL != auth->token_iam_private_key && NULL == auth->token && NULL == auth->token_callback)
            {
                THROW(OcilibExceptionInvalidCombination,
                      OCI_TEXT("an IAM private key requires a token or a token renewal callback"));
            }

            if (NULL != auth->token && !auth->token_is_bearer && NULL == auth->token_iam_private_key)
            {
                THROW(OcilibExceptionInvalidCombination,
                      OCI_TEXT("an IAM private key is mandatory for non-bearer (proof-of-possession) tokens"));
            }

            if (NULL != auth->token && OcilibStringDBSize(auth->token) > OCI_TOKEN_BUFFER_SIZE)
            {
                THROW(OcilibExceptionInvalidCombination,
                      OCI_TEXT("token exceeds the maximum size of 16K bytes"));
            }

#else

            THROW(OcilibExceptionNotAvailable, OCI_FEATURE_TOKEN_AUTH);

#endif
        }

        /* sharding keys and token authentication material can only be carried
           through the OCISessionGet() logon path: they cannot be combined with
           session modes that force the legacy path (any mode other than plain
           SYSDBA: preliminary authentication, SYSOPER and other administrative
           modes) */

        const OCI_Boolean forces_legacy_path = ((auth->mode & ~(OCI_UInt32) OCI_SESSION_SYSDBA) != 0);

        if (forces_legacy_path)
        {
            if (NULL != auth->sharding_key || NULL != auth->sharding_super_key)
            {
                THROW(OcilibExceptionInvalidCombination,
                      OCI_TEXT("sharding keys cannot be combined with preliminary authentication or administrative modes other than SYSDBA"));
            }

            if (NULL != auth->token || NULL != auth->token_callback)
            {
                THROW(OcilibExceptionInvalidCombination,
                      OCI_TEXT("token authentication cannot be combined with preliminary authentication or administrative modes other than SYSDBA"));
            }
        }

        /* n-tier shared sessions: the client session is multiplexed on the
           application server (proxy) connection physical connection.
           It cannot carry its own credentials, tokens or shard routing */

        if (NULL != auth->proxy_connection)
        {
            if (NULL != auth->user || NULL != auth->password)
            {
                THROW(OcilibExceptionInvalidCombination,
                      OCI_TEXT("shared sessions cannot carry credentials: they are multiplexed on the proxy connection"));
            }

            if (NULL != auth->token || NULL != auth->token_callback)
            {
                THROW(OcilibExceptionInvalidCombination,
                      OCI_TEXT("shared sessions cannot carry token authentication material"));
            }

            if (NULL != auth->sharding_key || NULL != auth->sharding_super_key)
            {
                THROW(OcilibExceptionInvalidCombination,
                      OCI_TEXT("shared sessions cannot carry sharding keys"));
            }

            /* the proxy connection must be a regular standalone connection:
               neither a pooled connection nor itself a shared client session */

            if (NULL != auth->proxy_connection->pool || auth->proxy_connection->shared_server)
            {
                THROW(OcilibExceptionInvalidCombination,
                      OCI_TEXT("the proxy connection must be a regular standalone connection (not pooled, not itself shared)"));
            }

            /* the proxy connection must be logged on: its server handle is
               borrowed as the physical connection of the shared session.
               Checked here, upfront, rather than after the connection
               allocation and authentication material copies */

            if (NULL == auth->proxy_connection->svr)
            {
                THROW(OcilibExceptionInvalidCombination,
                      OCI_TEXT("the proxy connection is not connected"));
            }

            /* a shared session must carry at least one client identity
               element: OCI_CRED_PROXY with no identity reaches OCISessionBegin()
               and surfaces as a raw ORA error instead of a clean rejection */

            if (!OcilibAuthInfoHasProxyIdentity(auth))
            {
                THROW(OcilibExceptionInvalidCombination,
                      OCI_TEXT("shared sessions require a client identity: a client name, a distinguished name, a certificate or initial roles"));
            }
        }

        /* certificate data and size must be consistent */

        if ((NULL != auth->proxy_certificate) != (0 != auth->proxy_certificate_size))
        {
            THROW(OcilibExceptionInvalidCombination,
                  OCI_TEXT("proxy certificate data and size are inconsistent"));
        }

        if ((NULL != auth->proxy_initial_roles) != (0 != auth->proxy_initial_role_count))
        {
            THROW(OcilibExceptionInvalidCombination,
                  OCI_TEXT("proxy initial roles array and count are inconsistent"));
        }

        /* the application server account required by a proxy client identity
           is checked at connection creation: it is merged from the pool base
           credentials for pooled sessions */
    }

    SET_SUCCESS();

    EXIT_FUNC();
}
