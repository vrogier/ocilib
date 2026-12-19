#include "ocilib_tests.h"
#include <atomic>
#include <thread>
#include <vector>

const OCI_Size MaxThread = 10;

static std::atomic<OCI_Int32> ConnCreatedCount{ 0 };

namespace TestCppApi
{
    using namespace ocilib;

    TEST(TestPoolCpp, PoolGettersAndSetters_RoundTripValues)
    {
        Environment& env = GetEnvironmentCpp();
        auto pool = Pool(AuthInfo(env, USR, PWD), DBS, Pool::SessionPool, 1, 5, 1);

        ASSERT_EQ(0u, pool.GetBusyConnectionsCount());
        ASSERT_GE(pool.GetOpenedConnectionsCount(), 0u);
        ASSERT_EQ(1u, pool.GetMinSize());
        ASSERT_EQ(5u, pool.GetMaxSize());
        ASSERT_EQ(1u, pool.GetIncrement());
        ASSERT_EQ(20u, pool.GetStatementCacheSize());

        pool.SetTimeout(10);
        ASSERT_EQ(10u, pool.GetTimeout());

        pool.SetNoWait(true);
        ASSERT_TRUE(pool.GetNoWait());
        pool.SetNoWait(false);
        ASSERT_FALSE(pool.GetNoWait());

        pool.SetStatementCacheSize(10);
        ASSERT_EQ(10u, pool.GetStatementCacheSize());

        auto conn = pool.GetConnection();
        ASSERT_FALSE(conn.IsNull());
        ASSERT_EQ(1u, pool.GetBusyConnectionsCount());
        conn.Close();
        ASSERT_EQ(0u, pool.GetBusyConnectionsCount());
    }

    TEST(TestPoolCpp, GetConnectionWithTag_ReturnsTaggedConnection)
    {
        Environment& env = GetEnvironmentCpp();
        auto pool = Pool(AuthInfo(env, USR, PWD), DBS, Pool::SessionPool, 1, 3, 1);

        auto conn = pool.GetConnection(OCI_TEXT("mytag"));
        ASSERT_FALSE(conn.IsNull());
        conn.SetSessionTag(OCI_TEXT("mytag"));
        ASSERT_EQ(String(OCI_TEXT("mytag")), conn.GetSessionTag());
        conn.Close();

        auto conn2 = pool.GetConnection(OCI_TEXT("mytag"));
        ASSERT_FALSE(conn2.IsNull());
        ASSERT_EQ(String(OCI_TEXT("mytag")), conn2.GetSessionTag());
    }

    TEST(TestPoolCpp, CloseInvalidatesSharedCopiesAndChildren)
    {
        Environment& env = GetEnvironmentCpp();
        auto pool = Pool(AuthInfo(env, USR, PWD), DBS, Pool::SessionPool, 1, 3, 1);
        auto copy = pool;
        auto conn = pool.GetConnection();

        ASSERT_FALSE(copy.IsNull());
        ASSERT_FALSE(conn.IsNull());

        pool.Close();

        ASSERT_TRUE(pool.IsNull());
        ASSERT_TRUE(copy.IsNull());
        ASSERT_TRUE(conn.IsNull());
    }

    TEST(TestPoolCpp, PoolOpenThenGetConnectionThenClose_Works)
    {
        Environment& env = GetEnvironmentCpp();
        Pool pool;
        ASSERT_TRUE(pool.IsNull());
        pool.Open(AuthInfo(env, USR, PWD), DBS, Pool::SessionPool, 0, 5, 1);
        ASSERT_FALSE(pool.IsNull());
        pool.Close();
        ASSERT_TRUE(pool.IsNull());
    }
}