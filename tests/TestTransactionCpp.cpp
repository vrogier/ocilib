#include "ocilib_tests.h"

namespace TestCppApi
{
    using namespace ocilib;

    TEST(TestTransactionCpp, CreateTransactionThenGetters_ReturnAttributes)
    {
        Environment& env = GetEnvironmentCpp();
        auto conn = Connection(AuthInfo(env, USR, PWD), DBS);

        auto trans = Transaction(conn, 60, Transaction::TransactionFlags(Transaction::New | Transaction::ReadWrite));
        ASSERT_EQ(60u, trans.GetTimeout());
        ASSERT_EQ(Transaction::TransactionFlags(Transaction::New | Transaction::ReadWrite), trans.GetFlags());
    }

    TEST(TestTransactionCpp, StartThenStopGlobalTransaction_Works)
    {
        Environment& env = GetEnvironmentCpp();
        auto conn = Connection(AuthInfo(env, USR, PWD), DBS);

        auto trans = Transaction(conn, 60, Transaction::TransactionFlags(Transaction::New | Transaction::ReadWrite));
        conn.SetTransaction(trans);
        trans.Start();
        trans.Stop();
    }

    TEST(TestTransactionCpp, SetThenGetTransactionOnConnection_RoundTrips)
    {
        Environment& env = GetEnvironmentCpp();
        auto conn = Connection(AuthInfo(env, USR, PWD), DBS);

        auto trans = Transaction(conn, 60, Transaction::TransactionFlags(Transaction::New | Transaction::ReadWrite));
        conn.SetTransaction(trans);

        auto current = conn.GetTransaction();
        ASSERT_FALSE(current.IsNull());
    }

    TEST(TestTransactionCpp, GetTransactionAfterConnectionClose_IsNull)
    {
        /* regression: the borrowed transaction wrapper must be linked to the
           connection so that connection teardown invalidates it - it used to be
           parented to its own empty handle and kept a dangling native transaction.
           Uses the default transaction: no owning wrapper shares its control, so
           only correct parent linkage can invalidate it */

        Environment& env = GetEnvironmentCpp();
        auto conn = Connection(AuthInfo(env, USR, PWD), DBS);

        auto current = conn.GetTransaction();
        ASSERT_FALSE(current.IsNull());

        conn.Close();

        EXPECT_TRUE(current.IsNull());
    }

    TEST(TestTransactionCpp, CreateGlobalTransactionThenGetters_ReturnAttributes)
    {
        Environment& env = GetEnvironmentCpp();
        auto conn = Connection(AuthInfo(env, USR, PWD), DBS);

        auto trans = Transaction(conn, 30, Transaction::TransactionFlags(Transaction::New | Transaction::ReadWrite));
        ASSERT_EQ(30u, trans.GetTimeout());
        ASSERT_EQ(Transaction::TransactionFlags(Transaction::New | Transaction::ReadWrite), trans.GetFlags());
    }
}
