#include "ocilib_tests.h"

using namespace ocilib;

namespace TestCppApi
{
    TEST(TestAuthInfoCpp, CredentialsConstructor_Connects)
    {
        auto& env = GetEnvironmentCpp();

        Connection con(AuthInfo(env, USR, PWD), DBS);
        ASSERT_TRUE(con.IsServerAlive());
    }

    TEST(TestAuthInfoCpp, CopySharesHandleLifetime)
    {
        auto& env = GetEnvironmentCpp();

        /* copies share the underlying handle (uniform ocilib handle semantics):
           the reference count keeps it alive after the original is destroyed */

        AuthInfo copy(env);
        {
            AuthInfo auth(env, USR, PWD);
            copy = auth;
        }

        Connection con(copy, DBS);
        ASSERT_TRUE(con.IsServerAlive());
    }

    TEST(TestAuthInfoCpp, TokenWithPassword_Throws)
    {
        auto& env = GetEnvironmentCpp();

        AuthInfo auth(env, USR, PWD);
        auth.SetBearerToken(OCI_TEXT("sometoken"));

        ASSERT_THROW(Connection con(auth, DBS), Exception);
    }

    TEST(TestAuthInfoCpp, FluentInterface_Chainable)
    {
        auto& env = GetEnvironmentCpp();

        AuthInfo auth(env, USR, PWD);

        auto& result = auth.SetProxyClientName(OCI_TEXT("enduser"))
                           .SetProxyDistinguishedName(OCI_TEXT("cn=x"));

        ASSERT_EQ(&auth, &result);
    }

    TEST(TestAuthInfoCpp, ProxyConnectionWithCredentials_Throws)
    {
        auto& env = GetEnvironmentCpp();

        Connection proxy(AuthInfo(env, USR, PWD), DBS);

        AuthInfo auth(env, USR, PWD);
        auth.SetProxyConnection(proxy);

        ASSERT_THROW(Connection con(auth, DBS), Exception);
    }

    namespace
    {
        const otext* EXPIRED_JWT = OTEXT("eyJhbGciOiJSUzI1NiIsInR5cCI6IkpXVCJ9.eyJleHAiOjEwMDAwMDAwMDB9.c2ln");

        void AssertConnectionThrowsOracleError(const AuthInfo& auth)
        {
            try
            {
                Connection con(auth, DBS);
                FAIL() << "fake token accepted";
            }
            catch (const Exception& ex)
            {
                ASSERT_EQ(Exception::OracleError, ex.GetCategory());
            }
        }
    }

    TEST(TestAuthInfoCpp, FakeIamToken_ThrowsOracleError)
    {
        AuthInfo auth(GetEnvironmentCpp());
        auth.SetIAMToken(EXPIRED_JWT, OTEXT("-----BEGIN PRIVATE KEY-----\nAAAA\n-----END PRIVATE KEY-----"));

        AssertConnectionThrowsOracleError(auth);
    }

    TEST(TestAuthInfoCpp, FakeIamTokenBase64Body_ThrowsOracleError)
    {
        AuthInfo auth(GetEnvironmentCpp());
        auth.SetIAMToken(EXPIRED_JWT, OTEXT("AAAA"));

        AssertConnectionThrowsOracleError(auth);
    }

    TEST(TestAuthInfoCpp, IamTokenPemArmorOnly_Throws)
    {
        AuthInfo auth(GetEnvironmentCpp());

        try
        {
            auth.SetIAMToken(EXPIRED_JWT, OTEXT("-----BEGIN PRIVATE KEY-----\n-----END PRIVATE KEY-----\n"));
            FAIL() << "empty IAM private key accepted";
        }
        catch (const Exception& ex)
        {
            ASSERT_EQ(Exception::OcilibError, ex.GetCategory());
        }
    }

    TEST(TestAuthInfoCpp, TokenCallbackStandalone_Throws)
    {
        AuthInfo auth(GetEnvironmentCpp());
        auth.SetBearerToken(EXPIRED_JWT)
            .SetTokenCallback([](TokenRenewal&) { return false; });

        try
        {
            Connection con(auth, DBS);
            FAIL() << "standalone token callback accepted";
        }
        catch (const Exception& ex)
        {
            ASSERT_EQ(Exception::OcilibError, ex.GetCategory());
        }
    }

    TEST(TestAuthInfoCpp, TokenWithUser_Throws)
    {
        AuthInfo auth(GetEnvironmentCpp(), USR, OTEXT(""));
        auth.SetBearerToken(EXPIRED_JWT);

        try
        {
            Connection con(auth, DBS);
            FAIL() << "token with user accepted";
        }
        catch (const Exception& ex)
        {
            ASSERT_EQ(Exception::OcilibError, ex.GetCategory());
        }
    }

    TEST(TestAuthInfoCpp, TokenPoolCallbackOutlivesAuthInfo_ThrowsOracleError)
    {
        int calls = 0;

        Pool pool;

        {
            /* the pool keeps the callback alive after the AuthInfo goes away */

            AuthInfo auth(GetEnvironmentCpp());
            auth.SetBearerToken(EXPIRED_JWT)
                .SetTokenCallback([&calls](TokenRenewal&) { ++calls; return false; });

            pool.Open(auth, DBS, Pool::SessionPool, 0, 2, 1);
        }

        try
        {
            Connection con = pool.GetConnection();
            FAIL() << "fake token accepted";
        }
        catch (const Exception& ex)
        {
            ASSERT_EQ(Exception::OracleError, ex.GetCategory());
        }

        std::cout << "[   INFO   ] token pool callback calls: " << calls << std::endl;
    }

    TEST(TestAuthInfoCpp, TokenWithSysoper_Throws)
    {
        AuthInfo auth(GetEnvironmentCpp());
        auth.SetBearerToken(EXPIRED_JWT).SetSessionMode(Environment::SessionSysOper);

        try
        {
            Connection con(auth, DBS);
            FAIL() << "token with SYSOPER accepted";
        }
        catch (const Exception& ex)
        {
            ASSERT_EQ(Exception::OcilibError, ex.GetCategory());
        }
    }
}
