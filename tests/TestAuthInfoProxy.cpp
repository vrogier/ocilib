#include "ocilib_tests.h"
#include "TestFeatures.h"

/* Proxy authentication tests against a live database. They require the
   accounts created by scripts/test_proxy_auth_setup.sql, run once as SYSDBA
   with the OCILIB_TEST_USR user as argument. Skipped when they are missing */

namespace TestCApi
{
    namespace
    {
        const otext* PXY_CLIENT  = OTEXT("OCILIB_PXY_CLIENT");
        const otext* PXY_NOGRANT = OTEXT("OCILIB_PXY_NOGRANT");
        const otext* PXY_ROLE    = OTEXT("OCILIB_PXY_ROLE");
        const otext* PXY_ROLE2   = OTEXT("OCILIB_PXY_ROLE2");
        const otext* PXY_ROLE3   = OTEXT("OCILIB_PXY_ROLE3");

        String QueryString(OCI_Connection* con, const String& sql)
        {
            String value;

            OCI_Statement* stmt = OCI_StatementCreate(con);
            if (stmt)
            {
                if (OCI_StatementExecute(stmt, sql.c_str()))
                {
                    OCI_Resultset* rs = OCI_StatementGetResultset(stmt);
                    if (rs && OCI_ResultsetFetchNext(rs))
                    {
                        const otext* str = OCI_ResultsetGetString(rs, 0);
                        value = str ? str : OTEXT("");
                    }
                }

                OCI_StatementFree(stmt);
            }

            return value;
        }

        String SessionUser(OCI_Connection* con)
        {
            return QueryString(con, OTEXT("select sys_context('USERENV', 'SESSION_USER') from dual"));
        }

        String ProxyUser(OCI_Connection* con)
        {
            return QueryString(con, OTEXT("select sys_context('USERENV', 'PROXY_USER') from dual"));
        }

        String SessionId(OCI_Connection* con)
        {
            return QueryString(con, OTEXT("select sys_context('USERENV', 'SID') from dual"));
        }

        /* queried from the proxy session: proxy clients have no V$SESSION access */

        String PhysicalConnection(OCI_Connection* proxy, const String& sid)
        {
            return QueryString(proxy, String(OTEXT("select rawtohex(paddr) from v$session where sid = ")) + sid);
        }

        bool HasSessionRole(OCI_Connection* con, const otext* role)
        {
            return OTEXT("1") == QueryString(con, String(OTEXT("select count(*) from session_roles where role = '")) + role + OTEXT("'"));
        }

        bool ProxySetupAvailable()
        {
            OCI_Connection* con = OCI_ConnectionCreate(GetAuthInfo(), DBS);
            if (!con)
            {
                return false;
            }

            const bool available = OTEXT("2") == QueryString(con, OTEXT("select count(*) from all_users where username in ('OCILIB_PXY_CLIENT', 'OCILIB_PXY_NOGRANT')"));

            OCI_ConnectionFree(con);

            return available;
        }

        OCI_AuthInfo* CreateProxyAuthInfo(OCI_Environment* env, const otext* client)
        {
            OCI_AuthInfo* auth = OCI_AuthInfoCreate(env);
            if (auth)
            {
                OCI_AuthInfoSetCredentials(auth, USR, PWD);
                OCI_AuthInfoSetProxyClientName(auth, client);
            }

            return auth;
        }
    }

#define SKIP_UNLESS_PROXY_SETUP() \
    SKIP_UNLESS(ProxySetupAvailable(), "proxy test accounts missing: run scripts/test_proxy_auth_setup.sql")

    TEST(TestAuthInfoProxy, ClientName_SessionUserIsClient)
    {
        SKIP_UNLESS_PROXY_SETUP();

        auto env = GetEnvironment(nullptr);

        OCI_AuthInfo* auth = CreateProxyAuthInfo(env, PXY_CLIENT);
        ASSERT_NE(nullptr, auth);

        OCI_Connection* con = OCI_ConnectionCreate(auth, DBS);
        ASSERT_NE(nullptr, con);

        ASSERT_EQ(String(PXY_CLIENT), SessionUser(con));
        ASSERT_EQ(ToUpper(USR), ProxyUser(con));

        ASSERT_TRUE(OCI_ConnectionFree(con));
        ASSERT_TRUE(OCI_AuthInfoFree(auth));
    }

    TEST(TestAuthInfoProxy, StandaloneInitialRoles_FailsValidation)
    {
        /* initial client roles require a proxy connection (shared session):
           OCI silently ignores them on user[client] logons */

        auto env = GetEnvironment(nullptr);

        const otext* roles[] = { PXY_ROLE };

        OCI_AuthInfo* auth = CreateProxyAuthInfo(env, PXY_CLIENT);
        ASSERT_NE(nullptr, auth);
        ASSERT_TRUE(OCI_AuthInfoSetProxyInitialRoles(auth, roles, 1));

        ASSERT_EQ(nullptr, OCI_ConnectionCreate(auth, DBS));
        ASSERT_EQ(OCI_ERR_INVALID_COMBINATION, OCI_ErrorGetCode(OCI_GetLastError()));

        ASSERT_TRUE(OCI_AuthInfoFree(auth));
    }

    TEST(TestAuthInfoProxy, SharedSession_InitialRoles_UnauthorizedRole_OracleError)
    {
        SKIP_UNLESS_PROXY_SETUP();

        auto env = GetEnvironment(nullptr);

        /* OCILIB_PXY_ROLE2 is granted to the client but not authorized
           through the proxy (CONNECT THROUGH ... WITH ROLE OCILIB_PXY_ROLE) */

        const otext* roles[] = { PXY_ROLE2 };

        OCI_Connection* proxy = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, proxy);

        OCI_AuthInfo* auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);
        ASSERT_TRUE(OCI_AuthInfoSetProxyConnection(auth, proxy));
        ASSERT_TRUE(OCI_AuthInfoSetProxyClientName(auth, PXY_CLIENT));
        ASSERT_TRUE(OCI_AuthInfoSetProxyInitialRoles(auth, roles, 1));

        OCI_Connection* con = OCI_ConnectionCreate(auth, DBS);
        ASSERT_EQ(nullptr, con);

        /* ORA-28181: proxy failed to enable the initial roles for client */

        OCI_Error* err = OCI_GetLastError();
        ASSERT_EQ(OCI_ERR_CAT_OCI, OCI_ErrorGetCategory(err));
        ASSERT_EQ(28181, OCI_ErrorGetCode(err));

        ASSERT_TRUE(OCI_AuthInfoFree(auth));
        ASSERT_TRUE(OCI_ConnectionFree(proxy));
    }

    TEST(TestAuthInfoProxy, ClientWithoutGrant_OracleError)
    {
        SKIP_UNLESS_PROXY_SETUP();

        auto env = GetEnvironment(nullptr);

        OCI_AuthInfo* auth = CreateProxyAuthInfo(env, PXY_NOGRANT);
        ASSERT_NE(nullptr, auth);

        OCI_Connection* con = OCI_ConnectionCreate(auth, DBS);
        ASSERT_EQ(nullptr, con);

        /* ORA-28150 up to 21c, ORA-01017 from 23ai (no account disclosure) */

        OCI_Error* err = OCI_GetLastError();
        ASSERT_EQ(OCI_ERR_CAT_OCI, OCI_ErrorGetCategory(err));
        ASSERT_TRUE(1017 == OCI_ErrorGetCode(err) || 28150 == OCI_ErrorGetCode(err));

        ASSERT_TRUE(OCI_AuthInfoFree(auth));
    }

    TEST(TestAuthInfoProxy, SharedSession_SessionUserIsClientOnProxyPhysicalConnection)
    {
        SKIP_UNLESS_PROXY_SETUP();

        auto env = GetEnvironment(nullptr);

        OCI_Connection* proxy = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, proxy);

        OCI_AuthInfo* auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);
        ASSERT_TRUE(OCI_AuthInfoSetProxyConnection(auth, proxy));
        ASSERT_TRUE(OCI_AuthInfoSetProxyClientName(auth, PXY_CLIENT));

        OCI_Connection* con = OCI_ConnectionCreate(auth, DBS);
        ASSERT_NE(nullptr, con);

        ASSERT_EQ(String(PXY_CLIENT), SessionUser(con));
        ASSERT_EQ(ToUpper(USR), ProxyUser(con));

        /* lightweight session multiplexed on the proxy physical connection */

        const String paddr = PhysicalConnection(proxy, SessionId(proxy));
        ASSERT_FALSE(paddr.empty());
        ASSERT_EQ(paddr, PhysicalConnection(proxy, SessionId(con)));
        ASSERT_NE(SessionId(proxy), SessionId(con));

        ASSERT_TRUE(OCI_ConnectionFree(con));
        ASSERT_TRUE(OCI_AuthInfoFree(auth));
        ASSERT_TRUE(OCI_ConnectionFree(proxy));
    }

    TEST(TestAuthInfoProxy, SharedSession_InitialRoles_AuthorizedRoleEnabled)
    {
        SKIP_UNLESS_PROXY_SETUP();

        auto env = GetEnvironment(nullptr);

        const otext* roles[] = { PXY_ROLE };

        OCI_Connection* proxy = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, proxy);

        OCI_AuthInfo* auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);
        ASSERT_TRUE(OCI_AuthInfoSetProxyConnection(auth, proxy));
        ASSERT_TRUE(OCI_AuthInfoSetProxyClientName(auth, PXY_CLIENT));
        ASSERT_TRUE(OCI_AuthInfoSetProxyInitialRoles(auth, roles, 1));

        OCI_Connection* con = OCI_ConnectionCreate(auth, DBS);
        ASSERT_NE(nullptr, con);

        /* without initial roles, both authorized roles would be enabled */

        ASSERT_EQ(String(PXY_CLIENT), SessionUser(con));
        ASSERT_TRUE(HasSessionRole(con, PXY_ROLE));
        ASSERT_FALSE(HasSessionRole(con, PXY_ROLE2));
        ASSERT_FALSE(HasSessionRole(con, PXY_ROLE3));

        ASSERT_TRUE(OCI_ConnectionFree(con));
        ASSERT_TRUE(OCI_AuthInfoFree(auth));
        ASSERT_TRUE(OCI_ConnectionFree(proxy));
    }

    TEST(TestAuthInfoProxy, SharedSession_ProxyUsableAfterClientFree)
    {
        SKIP_UNLESS_PROXY_SETUP();

        auto env = GetEnvironment(nullptr);

        OCI_Connection* proxy = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, proxy);

        OCI_AuthInfo* auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);
        ASSERT_TRUE(OCI_AuthInfoSetProxyConnection(auth, proxy));
        ASSERT_TRUE(OCI_AuthInfoSetProxyClientName(auth, PXY_CLIENT));

        for (int i = 0; i < 2; i++)
        {
            OCI_Connection* con = OCI_ConnectionCreate(auth, DBS);
            ASSERT_NE(nullptr, con);
            ASSERT_EQ(String(PXY_CLIENT), SessionUser(con));
            ASSERT_TRUE(OCI_ConnectionFree(con));

            /* freeing the client session leaves the proxy session intact */

            ASSERT_EQ(ToUpper(USR), SessionUser(proxy));
            ASSERT_TRUE(OCI_ConnectionPing(proxy));
        }

        ASSERT_TRUE(OCI_AuthInfoFree(auth));
        ASSERT_TRUE(OCI_ConnectionFree(proxy));
    }

    TEST(TestAuthInfoProxy, PoolAcquireHomogeneous_FailsValidation)
    {
        /* OCI does not support proxy sessions from homogeneous session
           pools (ORA-24419): rejected upfront */

        auto env = GetEnvironment(nullptr);

        OCI_Pool* pool = OCI_PoolCreate(GetAuthInfo(), DBS, OCI_POOL_SESSION, 1, 2, 1);
        ASSERT_NE(nullptr, pool);

        OCI_AuthInfo* auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);
        ASSERT_TRUE(OCI_AuthInfoSetProxyClientName(auth, PXY_CLIENT));

        ASSERT_EQ(nullptr, OCI_PoolGetConnection(pool, nullptr, auth));
        ASSERT_EQ(OCI_ERR_INVALID_COMBINATION, OCI_ErrorGetCode(OCI_GetLastError()));

        ASSERT_TRUE(OCI_AuthInfoFree(auth));
        ASSERT_TRUE(OCI_PoolFree(pool));
    }

    TEST(TestAuthInfoProxy, PoolAcquireWithInitialRoles_FailsValidation)
    {
        auto env = GetEnvironment(nullptr);

        OCI_AuthInfo* pool_auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, pool_auth);

        OCI_Pool* pool = OCI_PoolCreate(pool_auth, DBS, OCI_POOL_SESSION, 0, 1, 1);
        ASSERT_TRUE(OCI_AuthInfoFree(pool_auth));
        ASSERT_NE(nullptr, pool);

        const otext* roles[] = { PXY_ROLE };

        OCI_AuthInfo* auth = CreateProxyAuthInfo(env, PXY_CLIENT);
        ASSERT_NE(nullptr, auth);
        ASSERT_TRUE(OCI_AuthInfoSetProxyInitialRoles(auth, roles, 1));

        ASSERT_EQ(nullptr, OCI_PoolGetConnection(pool, nullptr, auth));
        ASSERT_EQ(OCI_ERR_INVALID_COMBINATION, OCI_ErrorGetCode(OCI_GetLastError()));

        ASSERT_TRUE(OCI_AuthInfoFree(auth));
        ASSERT_TRUE(OCI_PoolFree(pool));
    }

    TEST(TestAuthInfoProxy, PoolAcquire_SessionUserIsClient)
    {
        SKIP_UNLESS_PROXY_SETUP();

        auto env = GetEnvironment(nullptr);

        /* heterogeneous pool: application server credentials per acquisition */

        OCI_AuthInfo* pool_auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, pool_auth);

        OCI_Pool* pool = OCI_PoolCreate(pool_auth, DBS, OCI_POOL_SESSION, 0, 2, 1);
        ASSERT_TRUE(OCI_AuthInfoFree(pool_auth));
        ASSERT_NE(nullptr, pool);

        OCI_AuthInfo* auth = CreateProxyAuthInfo(env, PXY_CLIENT);
        ASSERT_NE(nullptr, auth);

        OCI_Connection* con = OCI_PoolGetConnection(pool, nullptr, auth);
        ASSERT_NE(nullptr, con);

        ASSERT_EQ(String(PXY_CLIENT), SessionUser(con));
        ASSERT_EQ(ToUpper(USR), ProxyUser(con));

        ASSERT_TRUE(OCI_ConnectionFree(con));
        ASSERT_TRUE(OCI_AuthInfoFree(auth));
        ASSERT_TRUE(OCI_PoolFree(pool));
    }

    TEST(TestAuthInfoProxy, PoolAcquire_NoIdentityLeakToNextAcquisition)
    {
        SKIP_UNLESS_PROXY_SETUP();

        auto env = GetEnvironment(nullptr);

        /* single session heterogeneous pool: the next acquisition with the
           application server credentials only must not inherit the client
           identity of the released session */

        OCI_AuthInfo* pool_auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, pool_auth);

        OCI_Pool* pool = OCI_PoolCreate(pool_auth, DBS, OCI_POOL_SESSION, 0, 1, 1);
        ASSERT_TRUE(OCI_AuthInfoFree(pool_auth));
        ASSERT_NE(nullptr, pool);

        OCI_AuthInfo* auth = CreateProxyAuthInfo(env, PXY_CLIENT);
        ASSERT_NE(nullptr, auth);

        OCI_Connection* con = OCI_PoolGetConnection(pool, nullptr, auth);
        ASSERT_NE(nullptr, con);
        ASSERT_EQ(String(PXY_CLIENT), SessionUser(con));
        ASSERT_TRUE(OCI_ConnectionFree(con));

        OCI_AuthInfo* app_auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, app_auth);
        ASSERT_TRUE(OCI_AuthInfoSetCredentials(app_auth, USR, PWD));

        con = OCI_PoolGetConnection(pool, nullptr, app_auth);
        ASSERT_NE(nullptr, con);
        ASSERT_EQ(ToUpper(USR), SessionUser(con));
        ASSERT_EQ(String(), ProxyUser(con));
        ASSERT_TRUE(OCI_ConnectionFree(con));

        ASSERT_TRUE(OCI_AuthInfoFree(app_auth));
        ASSERT_TRUE(OCI_AuthInfoFree(auth));
        ASSERT_TRUE(OCI_PoolFree(pool));
    }

    TEST(TestAuthInfoProxy, PoolCreateWithClientIdentity_FailsValidation)
    {
        auto env = GetEnvironment(nullptr);

        OCI_AuthInfo* auth = CreateProxyAuthInfo(env, PXY_CLIENT);
        ASSERT_NE(nullptr, auth);

        ASSERT_EQ(nullptr, OCI_PoolCreate(auth, DBS, OCI_POOL_SESSION, 1, 2, 1));
        ASSERT_EQ(OCI_ERR_INVALID_COMBINATION, OCI_ErrorGetCode(OCI_GetLastError()));

        ASSERT_TRUE(OCI_AuthInfoFree(auth));
    }
}
