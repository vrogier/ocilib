#include "ocilib_tests.h"
#include "TestFeatures.h"

using namespace ocilib;

/* Proxy authentication tests against a live database. They require the
   accounts created by scripts/test_proxy_auth_setup.sql, run once as SYSDBA
   with the OCILIB_TEST_USR user as argument. Skipped when they are missing */

namespace TestCppApi
{
    namespace
    {
        const otext* PXY_CLIENT  = OTEXT("OCILIB_PXY_CLIENT");
        const otext* PXY_NOGRANT = OTEXT("OCILIB_PXY_NOGRANT");
        const otext* PXY_ROLE    = OTEXT("OCILIB_PXY_ROLE");
        const otext* PXY_ROLE2   = OTEXT("OCILIB_PXY_ROLE2");
        const otext* PXY_ROLE3   = OTEXT("OCILIB_PXY_ROLE3");

        String QueryString(const Connection& con, const String& sql)
        {
            Statement stmt(con);
            stmt.Execute(sql);

            auto rs = stmt.GetResultset();
            return rs.Next() ? rs.Get<String>(0) : String();
        }

        String SessionUser(const Connection& con)
        {
            return QueryString(con, OTEXT("select sys_context('USERENV', 'SESSION_USER') from dual"));
        }

        String ProxyUser(const Connection& con)
        {
            return QueryString(con, OTEXT("select sys_context('USERENV', 'PROXY_USER') from dual"));
        }

        String SessionId(const Connection& con)
        {
            return QueryString(con, OTEXT("select sys_context('USERENV', 'SID') from dual"));
        }

        /* queried from the proxy session: proxy clients have no V$SESSION access */

        String PhysicalConnection(const Connection& proxy, const String& sid)
        {
            return QueryString(proxy, String(OTEXT("select rawtohex(paddr) from v$session where sid = ")) + sid);
        }

        bool HasSessionRole(const Connection& con, const otext* role)
        {
            return OTEXT("1") == QueryString(con, String(OTEXT("select count(*) from session_roles where role = '")) + role + OTEXT("'"));
        }

        bool ProxySetupAvailable()
        {
            Connection con(AuthInfo(GetEnvironmentCpp(), USR, PWD), DBS);

            return OTEXT("2") == QueryString(con, OTEXT("select count(*) from all_users where username in ('OCILIB_PXY_CLIENT', 'OCILIB_PXY_NOGRANT')"));
        }

        AuthInfo ProxyAuthInfo(const otext* client)
        {
            AuthInfo auth(GetEnvironmentCpp(), USR, PWD);
            auth.SetProxyClientName(client);
            return auth;
        }
    }

#define SKIP_UNLESS_PROXY_SETUP() \
    SKIP_UNLESS(ProxySetupAvailable(), "proxy test accounts missing: run scripts/test_proxy_auth_setup.sql")

    TEST(TestAuthInfoProxy, ClientName_ConnectionSessionUserIsClient)
    {
        SKIP_UNLESS_PROXY_SETUP();

        Connection con(ProxyAuthInfo(PXY_CLIENT), DBS);

        ASSERT_EQ(String(PXY_CLIENT), SessionUser(con));
        ASSERT_EQ(ToUpper(USR), ProxyUser(con));
    }

    TEST(TestAuthInfoProxy, SharedSession_InitialRoles_ConnectionAuthorizedRoleEnabled)
    {
        SKIP_UNLESS_PROXY_SETUP();

        auto& env = GetEnvironmentCpp();

        Connection proxy(AuthInfo(env, USR, PWD), DBS);

        AuthInfo auth(env);
        auth.SetProxyConnection(proxy).SetProxyClientName(PXY_CLIENT).SetProxyInitialRoles({ PXY_ROLE });

        Connection con(auth, DBS);

        ASSERT_TRUE(HasSessionRole(con, PXY_ROLE));
        ASSERT_FALSE(HasSessionRole(con, PXY_ROLE2));
        ASSERT_FALSE(HasSessionRole(con, PXY_ROLE3));
    }

    TEST(TestAuthInfoProxy, SharedSession_InitialRoles_ConnectionUnauthorizedRoleThrows)
    {
        SKIP_UNLESS_PROXY_SETUP();

        auto& env = GetEnvironmentCpp();

        Connection proxy(AuthInfo(env, USR, PWD), DBS);

        AuthInfo auth(env);
        auth.SetProxyConnection(proxy).SetProxyClientName(PXY_CLIENT).SetProxyInitialRoles({ PXY_ROLE2 });

        try
        {
            Connection con(auth, DBS);
            FAIL() << "unauthorized proxy role accepted";
        }
        catch (const Exception& ex)
        {
            ASSERT_EQ(Exception::OracleError, ex.GetCategory());
            ASSERT_EQ(28181u, ex.GetCode());
        }
    }

    TEST(TestAuthInfoProxy, StandaloneInitialRoles_ConnectionThrows)
    {
        auto auth = ProxyAuthInfo(PXY_CLIENT);
        auth.SetProxyInitialRoles({ PXY_ROLE });

        ASSERT_THROW(Connection con(auth, DBS), Exception);
    }

    TEST(TestAuthInfoProxy, ClientWithoutGrant_ConnectionThrowsOracleError)
    {
        SKIP_UNLESS_PROXY_SETUP();

        try
        {
            Connection con(ProxyAuthInfo(PXY_NOGRANT), DBS);
            FAIL() << "proxy logon without CONNECT THROUGH grant accepted";
        }
        catch (const Exception& ex)
        {
            /* ORA-28150 up to 21c, ORA-01017 from 23ai */

            ASSERT_EQ(Exception::OracleError, ex.GetCategory());
            ASSERT_TRUE(1017 == ex.GetCode() || 28150 == ex.GetCode());
        }
    }

    TEST(TestAuthInfoProxy, SharedSession_ConnectionOnProxyPhysicalConnection)
    {
        SKIP_UNLESS_PROXY_SETUP();

        auto& env = GetEnvironmentCpp();

        Connection proxy(AuthInfo(env, USR, PWD), DBS);

        AuthInfo auth(env);
        auth.SetProxyConnection(proxy).SetProxyClientName(PXY_CLIENT);

        {
            Connection con(auth, DBS);

            ASSERT_EQ(String(PXY_CLIENT), SessionUser(con));
            ASSERT_EQ(ToUpper(USR), ProxyUser(con));
            ASSERT_EQ(PhysicalConnection(proxy, SessionId(proxy)), PhysicalConnection(proxy, SessionId(con)));
        }

        ASSERT_EQ(ToUpper(USR), SessionUser(proxy));
    }

    TEST(TestAuthInfoProxy, PoolAcquire_ConnectionSessionUserIsClient)
    {
        SKIP_UNLESS_PROXY_SETUP();

        auto& env = GetEnvironmentCpp();

        /* heterogeneous pool: application server credentials per acquisition */

        Pool pool(AuthInfo(env), DBS, Pool::SessionPool, 0, 1, 1);

        {
            auto con = pool.GetConnection(OTEXT(""), ProxyAuthInfo(PXY_CLIENT));
            ASSERT_EQ(String(PXY_CLIENT), SessionUser(con));
        }

        auto con = pool.GetConnection(OTEXT(""), AuthInfo(env, USR, PWD));
        ASSERT_EQ(ToUpper(USR), SessionUser(con));
    }

    TEST(TestAuthInfoProxy, PoolAcquireHomogeneous_Throws)
    {
        auto& env = GetEnvironmentCpp();

        Pool pool(AuthInfo(env, USR, PWD), DBS, Pool::SessionPool, 1, 1, 1);

        AuthInfo auth(env);
        auth.SetProxyClientName(PXY_CLIENT);

        ASSERT_THROW(auto con = pool.GetConnection(OTEXT(""), auth), Exception);
    }

    TEST(TestAuthInfoProxy, PoolCreateWithClientIdentity_Throws)
    {
        ASSERT_THROW(Pool pool(ProxyAuthInfo(PXY_CLIENT), DBS, Pool::SessionPool, 1, 2, 1), Exception);
    }
}
