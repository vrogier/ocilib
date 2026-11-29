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

    TEST(TestTransactionCpp, CreateGlobalTransactionThenGetters_ReturnAttributes)
    {
        Environment& env = GetEnvironmentCpp();
        auto conn = Connection(AuthInfo(env, USR, PWD), DBS);

        OCI_XID xid = {};
        xid.formatID = 1;
        xid.gtrid_length = 6;
        xid.bqual_length = 5;
        memcpy(xid.data, "gtridBQUAL", 11);

        auto trans = Transaction(conn, 30, Transaction::TransactionFlags(Transaction::New | Transaction::ReadWrite), &xid);
        ASSERT_EQ(30u, trans.GetTimeout());
        ASSERT_EQ(Transaction::TransactionFlags(Transaction::New | Transaction::ReadWrite), trans.GetFlags());
    }
}
