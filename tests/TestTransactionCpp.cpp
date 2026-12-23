#include "ocilib_tests.h"

#include <chrono>
#include <cstring>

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

    /* unique gtrid per call: suspended global branches persist server-side,
       reusing a fixed XID across runs hits ORA-24757 */

    static Raw MakeGtrid()
    {
        static unsigned int seq = 0;

        char buf[16] = {};
        snprintf(buf, sizeof(buf), "X%08lx%03x",
                 static_cast<unsigned long>(
                     std::chrono::steady_clock::now().time_since_epoch().count() & 0xffffffff),
                 ++seq & 0xfff);

        const auto* first = reinterpret_cast<const unsigned char*>(buf);
        return Raw(first, first + strlen(buf));
    }

    TEST(TestTransactionCpp, XidConstructionThenGetters_RoundTrip)
    {
        const Raw gtrid{ 'g', 't', 'x', '1' };
        const Raw bqual{ 'b', 'r', '1' };

        Xid xid(0x1234, gtrid, bqual);

        EXPECT_EQ(0x1234, xid.FormatID());
        EXPECT_EQ(gtrid, xid.Gtrid());
        EXPECT_EQ(bqual, xid.Bqual());
        EXPECT_FALSE(xid.IsNull());
    }

    TEST(TestTransactionCpp, XidDefaultConstruction_IsNull)
    {
        Xid xid;

        EXPECT_TRUE(xid.IsNull());
        EXPECT_TRUE(xid.Gtrid().empty());
        EXPECT_TRUE(xid.Bqual().empty());
    }

    TEST(TestTransactionCpp, XidOverCapacity_Throws)
    {
        /* physical capacity of the 128-byte XA data buffer cannot be deferred:
           over-capacity input is unrepresentable, not merely invalid */

        const Raw big(100, 'x');

        EXPECT_THROW(Xid(1, big, big), std::length_error);
    }

    TEST(TestTransactionCpp, XidContentValidation_DeferredToOracle)
    {
        /* XA-spec content rules (e.g. 64-byte per-part limits) are Oracle's
           call: construction must not reject spec-violating but representable input */

        const Raw gtrid(65, 'g');

        EXPECT_NO_THROW(Xid(1, gtrid, Raw{}));
    }

    TEST(TestTransactionCpp, GlobalTransactionFromTemporaryXid_NoDanglingReference)
    {
        /* regression: the Xid is passed as a temporary and dies at the end of
           the full expression - every following operation exercises the copies
           made at creation time, in both OCILIB and the OCI transaction handle */

        Environment& env = GetEnvironmentCpp();
        auto conn = Connection(AuthInfo(env, USR, PWD), DBS);

        /* global branches take no readwrite/serializable flags: they make OCI issue
           SET TRANSACTION, which conflicts with the default transaction already
           started at connect time (ORA-01453) */

        auto trans = Transaction(conn, 30,
                                 Transaction::TransactionFlags(Transaction::New),
                                 Xid(0x1234, MakeGtrid(), Raw{ 'b', 'r', '1' }));

        EXPECT_EQ(30u, trans.GetTimeout());

        /* mirrors the proven C flow: stop suspends, resume re-attaches,
           prepare resolves the branch. Forget is deliberately not exercised:
           it only succeeds on heuristically completed branches (DBA force) */

        trans.Start();
        trans.Stop();
        trans.Resume();
        trans.Prepare();
    }

    TEST(TestTransactionCpp, TransactionFromNullXid_BehavesAsLocal)
    {
        Environment& env = GetEnvironmentCpp();
        auto conn = Connection(AuthInfo(env, USR, PWD), DBS);

        auto trans = Transaction(conn, 30,
                                 Transaction::TransactionFlags(Transaction::New),
                                 Xid());

        EXPECT_EQ(30u, trans.GetTimeout());
    }
}
