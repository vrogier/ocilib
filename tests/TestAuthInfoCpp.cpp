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

    TEST(TestAuthInfoCpp, CopyConstructorCreatesIndependentAuthenticationMaterial)
    {
        auto& env = GetEnvironmentCpp();

        AuthInfo auth(env, USR, PWD);
        AuthInfo copy(auth);

        ASSERT_NE(static_cast<OCI_AuthInfo*>(auth), static_cast<OCI_AuthInfo*>(copy));

        /* adding token material to the copy must not affect the source:
           token/password combination is invalid for the copy only */

        copy.SetBearerToken(OCI_TEXT("sometoken"));
        ASSERT_THROW(Connection copycon(copy, DBS), Exception);

        Connection con(auth, DBS);
        ASSERT_TRUE(con.IsServerAlive());
    }

    TEST(TestAuthInfoCpp, CopyAssignmentCreatesIndependentAuthenticationMaterial)
    {
        auto& env = GetEnvironmentCpp();

        AuthInfo auth(env, USR, PWD);
        AuthInfo copy(env);

        copy = auth;

        ASSERT_NE(static_cast<OCI_AuthInfo*>(auth), static_cast<OCI_AuthInfo*>(copy));

        copy.SetBearerToken(OCI_TEXT("sometoken"));
        ASSERT_THROW(Connection copycon(copy, DBS), Exception);

        Connection con(auth, DBS);
        ASSERT_TRUE(con.IsServerAlive());
    }

    TEST(TestAuthInfoCpp, CopyAssignmentOutlivesSource)
    {
        auto& env = GetEnvironmentCpp();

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

        int TokenPoolCallbackCalls = 0;

        void FailingTokenCallback(TokenRenewal&)
        {
            ++TokenPoolCallbackCalls;
        }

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
            .SetTokenCallback([](TokenRenewal&) {});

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

    TEST(TestAuthInfoCpp, TokenCallbackCapturingLambda_IsAccepted)
    {
        int calls = 0;

        AuthInfo auth(GetEnvironmentCpp());
        auth.SetBearerToken(EXPIRED_JWT)
            .SetTokenCallback([&calls](TokenRenewal&) { ++calls; });

        auth.SetTokenCallback(nullptr);

        ASSERT_EQ(0, calls);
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

    TEST(TestAuthInfoCpp, TokenPoolCallbackAfterAuthInfoDestruction_ThrowsOracleError)
    {
        TokenPoolCallbackCalls = 0;

        Pool pool;

        {
            /* the callback is a stateless function pointer: no AuthInfo-owned
               callable storage is involved after the AuthInfo goes away */

            AuthInfo auth(GetEnvironmentCpp());
            auth.SetBearerToken(EXPIRED_JWT)
                .SetTokenCallback(FailingTokenCallback);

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

        std::cout << "[   INFO   ] token pool callback calls: " << TokenPoolCallbackCalls << std::endl;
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
