#include "ocilib_tests.h"
#include "TestFeatures.h"

/* Validation matrix tests for OCI_AuthInfo. These exercise the client side
   validation performed before any network round trip: invalid combinations
   must make connection creation fail. Valid credential cases are covered by
   the whole test suite through the regular creation API. */

namespace TestCApi
{
    TEST(TestAuthInfo, CreateFree_Lifecycle)
    {
        auto env = GetEnvironment(nullptr);

        OCI_AuthInfo* auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);
        ASSERT_TRUE(OCI_AuthInfoFree(auth));
    }

    TEST(TestAuthInfo, NullAuth_ReturnsNull)
    {
        GetEnvironment(nullptr);

        /* the authentication information handle is mandatory: it owns the
           environment the connection is created in */
        ASSERT_EQ(nullptr, OCI_ConnectionCreate(nullptr, DBS));
    }

    TEST(TestAuthInfo, EmptyAuth_UsesExternalCredentials)
    {
        auto env = GetEnvironment(nullptr);

        /* an authentication information handle without credentials means external
           credentials: connection creation is attempted and fails only at logon
           level on databases without external auth */
        OCI_AuthInfo* auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);

        OCI_Connection* con = OCI_ConnectionCreate(auth, DBS);
        if (con)
        {
            ASSERT_TRUE(OCI_ConnectionFree(con));
        }

        ASSERT_TRUE(OCI_AuthInfoFree(auth));
    }

    TEST(TestAuthInfo, TokenWithPassword_FailsValidation)
    {
        auto env = GetEnvironment(nullptr);

        OCI_AuthInfo* auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);
        ASSERT_TRUE(OCI_AuthInfoSetCredentials(auth, USR, PWD));
        ASSERT_TRUE(OCI_AuthInfoSetBearerToken(auth, OCI_TEXT("sometoken")));

        OCI_Connection* con = OCI_ConnectionCreate(auth, DBS);
        ASSERT_EQ(nullptr, con);

        ASSERT_TRUE(OCI_AuthInfoFree(auth));
    }

    TEST(TestAuthInfo, IamTokenWithoutKey_SetterFails)
    {
        auto env = GetEnvironment(nullptr);

        /* the split setters make invalid token combinations unconstructable:
           the IAM private key is a mandatory parameter, enforced at the
           setter boundary instead of connection time validation */

        OCI_AuthInfo* auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);

        ASSERT_FALSE(OCI_AuthInfoSetIAMToken(auth, OCI_TEXT("sometoken"), nullptr));
        ASSERT_FALSE(OCI_AuthInfoSetIAMToken(auth, nullptr, OCI_TEXT("somekey")));
        ASSERT_FALSE(OCI_AuthInfoSetBearerToken(auth, nullptr));

        ASSERT_TRUE(OCI_AuthInfoFree(auth));
    }

    TEST(TestAuthInfo, ProxyIdentityWithoutUser_FailsValidation)
    {
        auto env = GetEnvironment(nullptr);

        OCI_AuthInfo* auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);
        ASSERT_TRUE(OCI_AuthInfoSetProxyClientName(auth, OCI_TEXT("enduser")));

        OCI_Connection* con = OCI_ConnectionCreate(auth, DBS);
        ASSERT_EQ(nullptr, con);

        ASSERT_TRUE(OCI_AuthInfoFree(auth));
    }

    TEST(TestAuthInfo, CredentialsOnly_Connects)
    {
        auto env = GetEnvironment(nullptr);

        OCI_AuthInfo* auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);
        ASSERT_TRUE(OCI_AuthInfoSetCredentials(auth, USR, PWD));

        OCI_Connection* con = OCI_ConnectionCreate(auth, DBS);
        ASSERT_NE(nullptr, con);
        ASSERT_TRUE(OCI_ConnectionFree(con));

        ASSERT_TRUE(OCI_AuthInfoFree(auth));
    }

    TEST(TestAuthInfo, CloneCreatesIndependentAuthenticationMaterial)
    {
        auto env = GetEnvironment(nullptr);

        OCI_AuthInfo* auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);
        ASSERT_TRUE(OCI_AuthInfoSetCredentials(auth, USR, PWD));

        OCI_AuthInfo* clone = OCI_AuthInfoClone(auth);
        ASSERT_NE(nullptr, clone);
        ASSERT_NE(auth, clone);

        /* adding token material to the clone must not affect the source:
           token/password combination is invalid for the clone only */

        ASSERT_TRUE(OCI_AuthInfoSetBearerToken(clone, OCI_TEXT("sometoken")));
        ASSERT_EQ(nullptr, OCI_ConnectionCreate(clone, DBS));

        OCI_Connection* con = OCI_ConnectionCreate(auth, DBS);
        ASSERT_NE(nullptr, con);
        ASSERT_TRUE(OCI_ConnectionFree(con));

        ASSERT_TRUE(OCI_AuthInfoFree(clone));
        ASSERT_TRUE(OCI_AuthInfoFree(auth));
    }

    TEST(TestAuthInfo, CloneOutlivesSource)
    {
        auto env = GetEnvironment(nullptr);

        OCI_AuthInfo* clone = nullptr;

        {
            OCI_AuthInfo* auth = OCI_AuthInfoCreate(env);
            ASSERT_NE(nullptr, auth);
            ASSERT_TRUE(OCI_AuthInfoSetCredentials(auth, USR, PWD));

            clone = OCI_AuthInfoClone(auth);
            ASSERT_NE(nullptr, clone);

            ASSERT_TRUE(OCI_AuthInfoFree(auth));
        }

        OCI_Connection* con = OCI_ConnectionCreate(clone, DBS);
        ASSERT_NE(nullptr, con);
        ASSERT_TRUE(OCI_ConnectionFree(con));

        ASSERT_TRUE(OCI_AuthInfoFree(clone));
    }

    TEST(TestAuthInfo, ValuesCopiedBySetters)
    {
        auto env = GetEnvironment(nullptr);

        OCI_AuthInfo* auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);

        /* setter copies the values: local buffers can go away before the
           connection creation call */

        {
            OCI_Char user[32];
            OCI_Char pwd[32];
            memcpy(user, USR, (ostrlen(USR) + 1) * sizeof(OCI_Char));
            memcpy(pwd, PWD, (ostrlen(PWD) + 1) * sizeof(OCI_Char));

            ASSERT_TRUE(OCI_AuthInfoSetCredentials(auth, user, pwd));
        }

        OCI_Connection* con = OCI_ConnectionCreate(auth, DBS);
        ASSERT_NE(nullptr, con);
        ASSERT_TRUE(OCI_ConnectionFree(con));

        ASSERT_TRUE(OCI_AuthInfoFree(auth));
    }

    TEST(TestAuthInfo, PoolCreateWithShardingKey_FailsValidation)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_SHARDING);
        auto env = GetEnvironment(nullptr);

        OCI_ShardingKey* skey = OCI_ShardingKeyCreate(env);
        ASSERT_NE(nullptr, skey);

        OCI_AuthInfo* auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);
        ASSERT_TRUE(OCI_AuthInfoSetCredentials(auth, USR, PWD));
        ASSERT_TRUE(OCI_AuthInfoSetShardingKeys(auth, skey, NULL));

        OCI_Pool* pool = OCI_PoolCreate(auth, DBS, OCI_POOL_SESSION, 1, 2, 1);
        ASSERT_EQ(nullptr, pool);

        ASSERT_TRUE(OCI_AuthInfoFree(auth));
        ASSERT_TRUE(OCI_ShardingKeyFree(skey));
    }

    TEST(TestAuthInfo, ProxyConnectionWithCredentials_FailsValidation)
    {
        auto env = GetEnvironment(nullptr);

        OCI_Connection* proxy = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, proxy);

        /* user/password cannot be combined with a proxy connection */

        OCI_AuthInfo* auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);
        ASSERT_TRUE(OCI_AuthInfoSetCredentials(auth, USR, PWD));
        ASSERT_TRUE(OCI_AuthInfoSetProxyConnection(auth, proxy));

        OCI_Connection* con = OCI_ConnectionCreate(auth, DBS);
        ASSERT_EQ(nullptr, con);

        ASSERT_TRUE(OCI_AuthInfoFree(auth));
        ASSERT_TRUE(OCI_ConnectionFree(proxy));
    }

    TEST(TestAuthInfo, ProxyConnectionWithShardingKey_FailsValidation)
    {
        auto env = GetEnvironment(nullptr);

        OCI_Connection* proxy = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, proxy);

        OCI_ShardingKey* skey = OCI_ShardingKeyCreate(env);

        OCI_AuthInfo* auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);
        ASSERT_TRUE(OCI_AuthInfoSetProxyConnection(auth, proxy));
        ASSERT_TRUE(OCI_AuthInfoSetShardingKeys(auth, skey, NULL));

        OCI_Connection* con = OCI_ConnectionCreate(auth, DBS);
        ASSERT_EQ(nullptr, con);

        ASSERT_TRUE(OCI_AuthInfoFree(auth));
        ASSERT_TRUE(OCI_ShardingKeyFree(skey));
        ASSERT_TRUE(OCI_ConnectionFree(proxy));
    }

    TEST(TestAuthInfo, PooledProxyConnection_FailsValidation)
    {
        auto env = GetEnvironment(nullptr);

        OCI_Pool* pool = OCI_PoolCreate(GetAuthInfo(), DBS, OCI_POOL_SESSION, 1, 2, 1);
        ASSERT_NE(nullptr, pool);

        OCI_Connection* pooled = OCI_PoolGetConnection(pool, nullptr, nullptr);
        ASSERT_NE(nullptr, pooled);

        /* a pooled connection cannot act as a proxy connection */

        OCI_AuthInfo* auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);
        ASSERT_TRUE(OCI_AuthInfoSetProxyConnection(auth, pooled));

        OCI_Connection* con = OCI_ConnectionCreate(auth, DBS);
        ASSERT_EQ(nullptr, con);

        ASSERT_TRUE(OCI_AuthInfoFree(auth));
        ASSERT_TRUE(OCI_ConnectionFree(pooled));
        ASSERT_TRUE(OCI_PoolFree(pool));
    }

    TEST(TestAuthInfo, ProxyConnectionFromForeignEnvironment_FailsValidation)
    {
        /* connection creation transplants the proxy server handle into sessions
           of the auth environment: a foreign proxy must be rejected, not transplanted */

        const auto env  = GetEnvironment(nullptr);
        const auto env2 = OCI_EnvironmentCreate(nullptr, nullptr, nullptr, OCI_ENV_DEFAULT);
        ASSERT_NE(nullptr, env2);

        OCI_AuthInfo* auth2 = OCI_AuthInfoCreate(env2);
        ASSERT_NE(nullptr, auth2);
        ASSERT_TRUE(OCI_AuthInfoSetCredentials(auth2, USR, PWD));
        OCI_Connection* proxy = OCI_ConnectionCreate(auth2, DBS);
        ASSERT_NE(nullptr, proxy);

        OCI_AuthInfo* auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);
        ASSERT_TRUE(OCI_AuthInfoSetProxyConnection(auth, proxy));
        ASSERT_TRUE(OCI_AuthInfoSetProxyClientName(auth, OCI_TEXT("enduser")));

        ASSERT_EQ(nullptr, OCI_ConnectionCreate(auth, DBS));
        const auto err = OCI_GetLastError();
        ASSERT_NE(nullptr, err);
        ASSERT_EQ(OCI_ERR_INVALID_COMBINATION, OCI_ErrorGetCode(err));

        ASSERT_TRUE(OCI_AuthInfoFree(auth));
        ASSERT_TRUE(OCI_ConnectionFree(proxy));
        ASSERT_TRUE(OCI_AuthInfoFree(auth2));
        ASSERT_TRUE(OCI_EnvironmentFree(env2));
    }

    TEST(TestAuthInfo, ShardingKeyFromForeignEnvironment_FailsValidation)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_SHARDING);

        const auto env  = GetEnvironment(nullptr);
        const auto env2 = OCI_EnvironmentCreate(nullptr, nullptr, nullptr, OCI_ENV_DEFAULT);
        ASSERT_NE(nullptr, env2);

        OCI_ShardingKey* skey  = OCI_ShardingKeyCreate(env2);
        OCI_ShardingKey* sskey = OCI_ShardingKeyCreate(env2);
        ASSERT_NE(nullptr, skey);
        ASSERT_NE(nullptr, sskey);

        OCI_AuthInfo* auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);
        ASSERT_TRUE(OCI_AuthInfoSetCredentials(auth, USR, PWD));
        ASSERT_TRUE(OCI_AuthInfoSetShardingKeys(auth, skey, sskey));

        ASSERT_EQ(nullptr, OCI_ConnectionCreate(auth, DBS));
        const auto err = OCI_GetLastError();
        ASSERT_NE(nullptr, err);
        ASSERT_EQ(OCI_ERR_INVALID_COMBINATION, OCI_ErrorGetCode(err));

        ASSERT_TRUE(OCI_AuthInfoFree(auth));
        ASSERT_TRUE(OCI_ShardingKeyFree(sskey));
        ASSERT_TRUE(OCI_ShardingKeyFree(skey));
        ASSERT_TRUE(OCI_EnvironmentFree(env2));
    }

    TEST(TestAuthInfo, TokenPoolInvalidCombinations_FailsValidation)
    {
        /* token pools are homogeneous session pools without user/password */

        auto env = GetEnvironment(nullptr);

        OCI_AuthInfo* auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);
        ASSERT_TRUE(OCI_AuthInfoSetBearerToken(auth, OCI_TEXT("sometoken")));

        ASSERT_EQ(nullptr, OCI_PoolCreate(auth, DBS, OCI_POOL_CONNECTION, 0, 2, 1));
        ASSERT_EQ(OCI_ERR_CAT_LIB, OCI_ErrorGetCategory(OCI_GetLastError()));
        ASSERT_EQ(OCI_ERR_INVALID_COMBINATION, OCI_ErrorGetCode(OCI_GetLastError()));

        ASSERT_TRUE(OCI_AuthInfoSetCredentials(auth, USR, nullptr));
        ASSERT_EQ(nullptr, OCI_PoolCreate(auth, DBS, OCI_POOL_SESSION, 0, 2, 1));
        ASSERT_EQ(OCI_ERR_CAT_LIB, OCI_ErrorGetCategory(OCI_GetLastError()));
        ASSERT_EQ(OCI_ERR_INVALID_COMBINATION, OCI_ErrorGetCode(OCI_GetLastError()));

        ASSERT_TRUE(OCI_AuthInfoFree(auth));
    }

    TEST(TestAuthInfo, HomogeneousPoolCredentialOverride_FailsValidation)
    {
        /* a pool created with base credentials is homogeneous: Oracle ignores
           the authentication information of acquired sessions, so credential
           overrides would silently connect as the pool base user — rejected
           upfront */

        auto env = GetEnvironment(nullptr);

        OCI_Pool* pool = OCI_PoolCreate(GetAuthInfo(), DBS, OCI_POOL_SESSION, 1, 2, 1);
        ASSERT_NE(nullptr, pool);

        OCI_AuthInfo* auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);
        ASSERT_TRUE(OCI_AuthInfoSetCredentials(auth, USR, PWD));

        OCI_Connection* con = OCI_PoolGetConnection(pool, nullptr, auth);
        ASSERT_EQ(nullptr, con);
        ASSERT_EQ(OCI_ERR_INVALID_COMBINATION, OCI_ErrorGetCode(OCI_GetLastError()));

        ASSERT_TRUE(OCI_AuthInfoFree(auth));
        ASSERT_TRUE(OCI_PoolFree(pool));
    }

    TEST(TestAuthInfo, HeterogeneousPoolCredentialOverride_Connects)
    {
        /* a pool created without base credentials is heterogeneous:
           per-acquire credentials are meaningful and actually used */

        auto env = GetEnvironment(nullptr);

        OCI_AuthInfo* pool_auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, pool_auth);

        OCI_Pool* pool = OCI_PoolCreate(pool_auth, DBS, OCI_POOL_SESSION, 0, 2, 1);
        ASSERT_TRUE(OCI_AuthInfoFree(pool_auth));
        ASSERT_NE(nullptr, pool);

        OCI_AuthInfo* auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);
        ASSERT_TRUE(OCI_AuthInfoSetCredentials(auth, USR, PWD));

        OCI_Connection* con = OCI_PoolGetConnection(pool, nullptr, auth);
        ASSERT_NE(nullptr, con);
        ASSERT_TRUE(OCI_ConnectionPing(con));

        ASSERT_TRUE(OCI_ConnectionFree(con));
        ASSERT_TRUE(OCI_AuthInfoFree(auth));
        ASSERT_TRUE(OCI_PoolFree(pool));
    }

    TEST(TestAuthInfo, TokenVersionGating_GranularPerVersionLine)
    {
        /* token runtime availability is token type dependent and Oracle
           version line dependent:
             IAM proof-of-possession tokens : 19.13+, 21.5+ or 23ai+
             OAuth2 bearer tokens           : 19.16+ or 23ai+ (not 21c)
           A rejected gate raises ocilib's own OCI_ERR_NOT_AVAILABLE; once
           the gate passes, validation succeeds and the failure comes from
           Oracle rejecting the fake token material instead */

        struct Case
        {
            OCI_UInt32 version;
            bool       iam_gated;
            bool       bearer_gated;
        };

        const Case cases[] =
        {
            { OCI_VER_MAKE(19, 12, 0), true,  true  },
            { OCI_VER_MAKE(19, 13, 0), false, true  },
            { OCI_VER_MAKE(19, 15, 0), false, true  },
            { OCI_VER_MAKE(19, 16, 0), false, false },
            { OCI_VER_MAKE(21,  4, 0), true,  true  },
            { OCI_VER_MAKE(21,  5, 0), false, true  },
            { OCI_VER_MAKE(21, 18, 0), false, true  },
            { OCI_VER_MAKE(23,  4, 0), false, false },
        };

        for (const auto& c : cases)
        {
            const auto env = GetSpecificEnvironment(nullptr, c.version);
            ASSERT_NE(nullptr, env);

            /* IAM token */

            OCI_AuthInfo* auth = CreateAuthInfo(env);
            ASSERT_NE(nullptr, auth);
            ASSERT_TRUE(OCI_AuthInfoSetIAMToken(auth, OCI_TEXT("sometoken"), OCI_TEXT("somekey")));

            ASSERT_EQ(nullptr, OCI_ConnectionCreate(auth, DBS));
            if (c.iam_gated)
            {
                ASSERT_EQ(OCI_ERR_NOT_AVAILABLE, OCI_ErrorGetCode(OCI_GetLastError()));
            }
            else
            {
                ASSERT_NE(OCI_ERR_NOT_AVAILABLE, OCI_ErrorGetCode(OCI_GetLastError()));
            }
            ASSERT_TRUE(OCI_AuthInfoFree(auth));

            /* OAuth bearer token */

            auth = CreateAuthInfo(env);
            ASSERT_NE(nullptr, auth);
            ASSERT_TRUE(OCI_AuthInfoSetBearerToken(auth, OCI_TEXT("sometoken")));

            ASSERT_EQ(nullptr, OCI_ConnectionCreate(auth, DBS));
            if (c.bearer_gated)
            {
                ASSERT_EQ(OCI_ERR_NOT_AVAILABLE, OCI_ErrorGetCode(OCI_GetLastError()));
            }
            else
            {
                ASSERT_NE(OCI_ERR_NOT_AVAILABLE, OCI_ErrorGetCode(OCI_GetLastError()));
            }
            ASSERT_TRUE(OCI_AuthInfoFree(auth));

            ASSERT_TRUE(OCI_EnvironmentFree(env));
        }
    }

    TEST(TestAuthInfo, SetSessionMode_ValidationRules)
    {
        auto env = GetEnvironment(nullptr);

        OCI_AuthInfo* auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);

        /* valid standalone modes */

        ASSERT_TRUE(OCI_AuthInfoSetSessionMode(auth, OCI_SESSION_DEFAULT));
        ASSERT_TRUE(OCI_AuthInfoSetSessionMode(auth, OCI_SESSION_SYSDBA));
        ASSERT_TRUE(OCI_AuthInfoSetSessionMode(auth, OCI_SESSION_SYSOPER));
        ASSERT_TRUE(OCI_AuthInfoSetSessionMode(auth, (OCI_SessionMode)(OCI_SESSION_SYSDBA | OCI_SESSION_PRELIM_AUTH)));
        ASSERT_TRUE(OCI_AuthInfoSetSessionMode(auth, (OCI_SessionMode)(OCI_SESSION_SYSOPER | OCI_SESSION_PRELIM_AUTH)));

        /* administrative privileges are mutually exclusive */

        ASSERT_FALSE(OCI_AuthInfoSetSessionMode(auth, (OCI_SessionMode)(OCI_SESSION_SYSDBA | OCI_SESSION_SYSOPER)));
        ASSERT_EQ(OCI_ERR_INVALID_COMBINATION, OCI_ErrorGetCode(OCI_GetLastError()));

        ASSERT_FALSE(OCI_AuthInfoSetSessionMode(auth, (OCI_SessionMode)(OCI_SESSION_SYSDBA | OCI_SESSION_SYSASM)));

        /* preliminary authentication requires SYSDBA or SYSOPER */

        ASSERT_FALSE(OCI_AuthInfoSetSessionMode(auth, OCI_SESSION_PRELIM_AUTH));
        ASSERT_EQ(OCI_ERR_INVALID_COMBINATION, OCI_ErrorGetCode(OCI_GetLastError()));

        ASSERT_FALSE(OCI_AuthInfoSetSessionMode(auth, (OCI_SessionMode)(OCI_SESSION_SYSASM | OCI_SESSION_PRELIM_AUTH)));

        /* bits outside the known mask are rejected */

        ASSERT_FALSE(OCI_AuthInfoSetSessionMode(auth, (OCI_SessionMode)0x40000000));
        ASSERT_EQ(OCI_ERR_ARG_INVALID_VALUE, OCI_ErrorGetCode(OCI_GetLastError()));

        ASSERT_TRUE(OCI_AuthInfoFree(auth));
    }

    TEST(TestAuthInfo, SysdbaConnection_Connects)
    {
        /* the session mode is carried by the authentication information
           handle end to end: a SYSDBA connection established through it
           must hold the administrative privilege */

        auto env = GetEnvironment(nullptr);

        OCI_AuthInfo* auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);
        ASSERT_TRUE(OCI_AuthInfoSetCredentials(auth, SYS_USR, SYS_PWD));
        ASSERT_TRUE(OCI_AuthInfoSetSessionMode(auth, OCI_SESSION_SYSDBA));

        OCI_Connection* con = OCI_ConnectionCreate(auth, DBS);
        ASSERT_NE(nullptr, con);

        ASSERT_EQ((OCI_SessionMode) OCI_SESSION_SYSDBA, OCI_ConnectionGetSessionMode(con));

        ASSERT_TRUE(OCI_ConnectionFree(con));
        ASSERT_TRUE(OCI_AuthInfoFree(auth));
    }

    TEST(TestAuthInfo, PoolAcquireWithSessionMode_FailsValidation)
    {
        /* pooled sessions share the pool session mode: a per acquisition
           mode would be silently meaningless — rejected upfront */

        auto env = GetEnvironment(nullptr);

        OCI_Pool* pool = OCI_PoolCreate(GetAuthInfo(), DBS, OCI_POOL_SESSION, 1, 2, 1);
        ASSERT_NE(nullptr, pool);

        OCI_AuthInfo* auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);
        ASSERT_TRUE(OCI_AuthInfoSetSessionMode(auth, OCI_SESSION_SYSDBA));

        OCI_Connection* con = OCI_PoolGetConnection(pool, nullptr, auth);
        ASSERT_EQ(nullptr, con);
        ASSERT_EQ(OCI_ERR_INVALID_COMBINATION, OCI_ErrorGetCode(OCI_GetLastError()));

        ASSERT_TRUE(OCI_AuthInfoFree(auth));
        ASSERT_TRUE(OCI_PoolFree(pool));
    }

    namespace
    {
        /* OCI_TOKEN_BUFFER_SIZE: 16K bytes in the OCI environment charset
           (UTF-16 for wide builds) */

        String TokenOfMaxSize(size_t extra_chars)
        {
            const size_t max_chars = 16384 / (sizeof(otext) == 1 ? 1 : 2);

            return String(max_chars + extra_chars, OTEXT('a'));
        }

        /* JWT shaped token, expired: {"alg":"RS256","typ":"JWT"}.{"exp":1000000000}.sig */

        const otext* EXPIRED_JWT = OTEXT("eyJhbGciOiJSUzI1NiIsInR5cCI6IkpXVCJ9.eyJleHAiOjEwMDAwMDAwMDB9.c2ln");

        void CountingTokenCallback(void* ctx, OCI_AuthTokenRenewal*)
        {
            ++*static_cast<int*>(ctx);
        }

        void AssertConnectionFailsWithOracleError(OCI_AuthInfo* auth)
        {
            /* client side validation passed: the token material reached OCI
               and the logon was rejected by Oracle */

            ASSERT_EQ(nullptr, OCI_ConnectionCreate(auth, DBS));
            ASSERT_EQ(OCI_ERR_CAT_OCI, OCI_ErrorGetCategory(OCI_GetLastError()));
        }
    }

    TEST(TestAuthInfo, TokenSize_16KBoundary)
    {
        auto env = GetEnvironment(nullptr);

        OCI_AuthInfo* auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);

        ASSERT_TRUE(OCI_AuthInfoSetBearerToken(auth, TokenOfMaxSize(0).c_str()));
        AssertConnectionFailsWithOracleError(auth);

        ASSERT_TRUE(OCI_AuthInfoSetBearerToken(auth, TokenOfMaxSize(1).c_str()));
        ASSERT_EQ(nullptr, OCI_ConnectionCreate(auth, DBS));
        ASSERT_EQ(OCI_ERR_CAT_LIB, OCI_ErrorGetCategory(OCI_GetLastError()));
        ASSERT_EQ(OCI_ERR_INVALID_COMBINATION, OCI_ErrorGetCode(OCI_GetLastError()));

        ASSERT_TRUE(OCI_AuthInfoFree(auth));
    }

    TEST(TestAuthInfo, FakeBearerToken_ReachesOracle)
    {
        auto env = GetEnvironment(nullptr);

        OCI_AuthInfo* auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);
        ASSERT_TRUE(OCI_AuthInfoSetBearerToken(auth, EXPIRED_JWT));

        AssertConnectionFailsWithOracleError(auth);

        ASSERT_TRUE(OCI_AuthInfoFree(auth));
    }

    TEST(TestAuthInfo, FakeIamToken_ReachesOracle)
    {
        auto env = GetEnvironment(nullptr);

        OCI_AuthInfo* auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);
        ASSERT_TRUE(OCI_AuthInfoSetIAMToken(auth, EXPIRED_JWT, OTEXT("-----BEGIN PRIVATE KEY-----\nAAAA\n-----END PRIVATE KEY-----")));

        AssertConnectionFailsWithOracleError(auth);

        ASSERT_TRUE(OCI_AuthInfoFree(auth));
    }

    TEST(TestAuthInfo, FakeIamTokenBase64Body_ReachesOracle)
    {
        auto env = GetEnvironment(nullptr);

        OCI_AuthInfo* auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);
        ASSERT_TRUE(OCI_AuthInfoSetIAMToken(auth, EXPIRED_JWT, OTEXT("AAAA")));

        AssertConnectionFailsWithOracleError(auth);

        ASSERT_TRUE(OCI_AuthInfoFree(auth));
    }

    TEST(TestAuthInfo, IamTokenPemArmorOnly_SetterFails)
    {
        auto env = GetEnvironment(nullptr);

        /* the PEM armor and whitespaces are stripped: nothing is left */

        OCI_AuthInfo* auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);

        ASSERT_FALSE(OCI_AuthInfoSetIAMToken(auth, EXPIRED_JWT, OTEXT("-----BEGIN PRIVATE KEY-----\r\n\r\n-----END PRIVATE KEY-----\r\n")));
        ASSERT_EQ(OCI_ERR_CAT_LIB, OCI_ErrorGetCategory(OCI_GetLastError()));
        ASSERT_EQ(OCI_ERR_INVALID_COMBINATION, OCI_ErrorGetCode(OCI_GetLastError()));

        ASSERT_FALSE(OCI_AuthInfoSetIAMToken(auth, EXPIRED_JWT, OTEXT(" \n ")));

        /* single line PEM and CRLF PEM are accepted */

        ASSERT_TRUE(OCI_AuthInfoSetIAMToken(auth, EXPIRED_JWT, OTEXT("-----BEGIN PRIVATE KEY-----AAAA-----END PRIVATE KEY-----")));
        ASSERT_TRUE(OCI_AuthInfoSetIAMToken(auth, EXPIRED_JWT, OTEXT("-----BEGIN PRIVATE KEY-----\r\nAA\r\nAA\r\n-----END PRIVATE KEY-----\r\n")));

        ASSERT_TRUE(OCI_AuthInfoFree(auth));
    }

    TEST(TestAuthInfo, TokenCallbackWithoutToken_FailsValidation)
    {
        auto env = GetEnvironment(nullptr);

        int calls = 0;

        OCI_AuthInfo* auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);
        ASSERT_TRUE(OCI_AuthInfoSetTokenCallback(auth, CountingTokenCallback, &calls));

        ASSERT_EQ(nullptr, OCI_ConnectionCreate(auth, DBS));
        ASSERT_EQ(OCI_ERR_CAT_LIB, OCI_ErrorGetCategory(OCI_GetLastError()));
        ASSERT_EQ(OCI_ERR_INVALID_COMBINATION, OCI_ErrorGetCode(OCI_GetLastError()));
        ASSERT_EQ(0, calls);

        ASSERT_TRUE(OCI_AuthInfoFree(auth));
    }

    TEST(TestAuthInfo, TokenCallbackStandalone_FailsValidation)
    {
        /* OCI only invokes the renewal callback for session pools */

        auto env = GetEnvironment(nullptr);

        int calls = 0;

        OCI_AuthInfo* auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);
        ASSERT_TRUE(OCI_AuthInfoSetBearerToken(auth, EXPIRED_JWT));
        ASSERT_TRUE(OCI_AuthInfoSetTokenCallback(auth, CountingTokenCallback, &calls));

        ASSERT_EQ(nullptr, OCI_ConnectionCreate(auth, DBS));
        ASSERT_EQ(OCI_ERR_CAT_LIB, OCI_ErrorGetCategory(OCI_GetLastError()));
        ASSERT_EQ(OCI_ERR_INVALID_COMBINATION, OCI_ErrorGetCode(OCI_GetLastError()));
        ASSERT_EQ(0, calls);

        ASSERT_TRUE(OCI_AuthInfoFree(auth));
    }

    TEST(TestAuthInfo, TokenWithUser_FailsValidation)
    {
        auto env = GetEnvironment(nullptr);

        OCI_AuthInfo* auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);
        ASSERT_TRUE(OCI_AuthInfoSetCredentials(auth, USR, nullptr));
        ASSERT_TRUE(OCI_AuthInfoSetBearerToken(auth, EXPIRED_JWT));

        ASSERT_EQ(nullptr, OCI_ConnectionCreate(auth, DBS));
        ASSERT_EQ(OCI_ERR_CAT_LIB, OCI_ErrorGetCategory(OCI_GetLastError()));
        ASSERT_EQ(OCI_ERR_INVALID_COMBINATION, OCI_ErrorGetCode(OCI_GetLastError()));

        ASSERT_TRUE(OCI_AuthInfoFree(auth));
    }

    TEST(TestAuthInfo, TokenWithSysoper_FailsValidation)
    {
        auto env = GetEnvironment(nullptr);

        OCI_AuthInfo* auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);
        ASSERT_TRUE(OCI_AuthInfoSetBearerToken(auth, EXPIRED_JWT));
        ASSERT_TRUE(OCI_AuthInfoSetSessionMode(auth, OCI_SESSION_SYSOPER));

        ASSERT_EQ(nullptr, OCI_ConnectionCreate(auth, DBS));
        ASSERT_EQ(OCI_ERR_INVALID_COMBINATION, OCI_ErrorGetCode(OCI_GetLastError()));

        ASSERT_TRUE(OCI_AuthInfoFree(auth));
    }

    TEST(TestAuthInfo, PoolCreateWithTokenCallback_FailsValidation)
    {
        auto env = GetEnvironment(nullptr);

        int calls = 0;

        OCI_AuthInfo* auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);
        ASSERT_TRUE(OCI_AuthInfoSetTokenCallback(auth, CountingTokenCallback, &calls));

        ASSERT_EQ(nullptr, OCI_PoolCreate(auth, DBS, OCI_POOL_SESSION, 1, 2, 1));
        ASSERT_EQ(OCI_ERR_INVALID_COMBINATION, OCI_ErrorGetCode(OCI_GetLastError()));
        ASSERT_EQ(0, calls);

        ASSERT_TRUE(OCI_AuthInfoFree(auth));
    }

    namespace
    {
        struct RenewalContext
        {
            int calls = 0;
        };

        void RenewingTokenCallback(void* ctx, OCI_AuthTokenRenewal* renewal)
        {
            ++static_cast<RenewalContext*>(ctx)->calls;

            /* size left to 0: computed by the library */

            renewal->token = EXPIRED_JWT;
        }
    }

    TEST(TestAuthInfo, TokenPoolWithMinSessions_ReachesOracle)
    {
        /* pool creation opens min sessions with the pool token material */

        auto env = GetEnvironment(nullptr);

        OCI_AuthInfo* auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);
        ASSERT_TRUE(OCI_AuthInfoSetBearerToken(auth, EXPIRED_JWT));

        ASSERT_EQ(nullptr, OCI_PoolCreate(auth, DBS, OCI_POOL_SESSION, 1, 2, 1));
        ASSERT_EQ(OCI_ERR_CAT_OCI, OCI_ErrorGetCategory(OCI_GetLastError()));

        ASSERT_TRUE(OCI_AuthInfoFree(auth));
    }

    TEST(TestAuthInfo, TokenPoolBearer_AcquireReachesOracle)
    {
        auto env = GetEnvironment(nullptr);

        RenewalContext ctx;

        OCI_AuthInfo* auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);
        ASSERT_TRUE(OCI_AuthInfoSetBearerToken(auth, EXPIRED_JWT));
        ASSERT_TRUE(OCI_AuthInfoSetTokenCallback(auth, RenewingTokenCallback, &ctx));

        OCI_Pool* pool = OCI_PoolCreate(auth, DBS, OCI_POOL_SESSION, 0, 2, 1);

        /* the pool keeps its own token material and callback bridge */

        ASSERT_TRUE(OCI_AuthInfoFree(auth));
        ASSERT_NE(nullptr, pool);

        ASSERT_EQ(nullptr, OCI_PoolGetConnection(pool, nullptr, nullptr));
        ASSERT_EQ(OCI_ERR_CAT_OCI, OCI_ErrorGetCategory(OCI_GetLastError()));

        std::cout << "[   INFO   ] token pool callback calls: " << ctx.calls << std::endl;

        ASSERT_TRUE(OCI_PoolFree(pool));
    }

    TEST(TestAuthInfo, TokenPoolIam_AcquireReachesOracle)
    {
        auto env = GetEnvironment(nullptr);

        OCI_AuthInfo* auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);
        ASSERT_TRUE(OCI_AuthInfoSetIAMToken(auth, EXPIRED_JWT, OTEXT("-----BEGIN PRIVATE KEY-----\nAAAA\n-----END PRIVATE KEY-----")));

        OCI_Pool* pool = OCI_PoolCreate(auth, DBS, OCI_POOL_SESSION, 0, 2, 1);
        ASSERT_TRUE(OCI_AuthInfoFree(auth));
        ASSERT_NE(nullptr, pool);

        ASSERT_EQ(nullptr, OCI_PoolGetConnection(pool, nullptr, nullptr));
        ASSERT_EQ(OCI_ERR_CAT_OCI, OCI_ErrorGetCategory(OCI_GetLastError()));

        ASSERT_TRUE(OCI_PoolFree(pool));
    }

    TEST(TestAuthInfo, TokenPoolAcquireWithToken_FailsValidation)
    {
        auto env = GetEnvironment(nullptr);

        OCI_AuthInfo* auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);
        ASSERT_TRUE(OCI_AuthInfoSetBearerToken(auth, EXPIRED_JWT));

        OCI_Pool* pool = OCI_PoolCreate(auth, DBS, OCI_POOL_SESSION, 0, 2, 1);
        ASSERT_NE(nullptr, pool);

        ASSERT_EQ(nullptr, OCI_PoolGetConnection(pool, nullptr, auth));
        ASSERT_EQ(OCI_ERR_CAT_LIB, OCI_ErrorGetCategory(OCI_GetLastError()));
        ASSERT_EQ(OCI_ERR_INVALID_COMBINATION, OCI_ErrorGetCode(OCI_GetLastError()));

        ASSERT_TRUE(OCI_PoolFree(pool));
        ASSERT_TRUE(OCI_AuthInfoFree(auth));
    }
}
