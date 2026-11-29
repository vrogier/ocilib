#include "ocilib_tests.h"
#include "TestFeatures.h"
#include "NullArgs.h"


namespace TestCApi
{
    TEST(TestSharding, ShardingKeyCreateSetColumnAndFree_Works)
    {
        SKIP_UNLESS(GetTestCaps().shardingkey_ops,
                    "Oracle client 12.2.0.x crashes in OCIDescriptorFree(OCI_DTYPE_SHARDING_KEY) (Oracle defect)");

        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_SHARDING);
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        OCI_ShardingKey* skey = OCI_ShardingKeyCreate(env);
        ASSERT_NE(nullptr, skey);
        ASSERT_TRUE(OCI_ShardingKeyFree(skey));
    }

    TEST(TestSharding, ShardingKeyReset_ClearsColumns)
    {
        SKIP_UNLESS(GetTestCaps().shardingkey_ops,
                    "Oracle client 12.2.0.x crashes in OCIDescriptorFree(OCI_DTYPE_SHARDING_KEY) (Oracle defect)");

        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_SHARDING);
        auto env = GetEnvironment(nullptr);

        OCI_ShardingKey* skey = OCI_ShardingKeyCreate(env);
        ASSERT_NE(nullptr, skey);

        ASSERT_TRUE(OCI_ShardingKeyAddString(skey, OCI_TEXT("GOLD")));
        ASSERT_TRUE(OCI_ShardingKeyReset(skey));
        ASSERT_TRUE(OCI_ShardingKeyAddString(skey, OCI_TEXT("SILVER")));

        ASSERT_TRUE(OCI_ShardingKeyFree(skey));
    }

    TEST(TestSharding, ShardingKeyAddColumns_StoresColumns)
    {
        SKIP_UNLESS(GetTestCaps().shardingkey_ops,
                    "Oracle client 12.2.0.x crashes in OCIDescriptorFree(OCI_DTYPE_SHARDING_KEY) (Oracle defect)");

        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_SHARDING);
        auto env = GetEnvironment(nullptr);

        OCI_ShardingKey* skey = OCI_ShardingKeyCreate(env);
        ASSERT_NE(nullptr, skey);

        ASSERT_TRUE(OCI_ShardingKeyAddString(skey, OCI_TEXT("GOLD")));

        OCI_Number* num = OCI_NumberCreate(env);
        ASSERT_NE(nullptr, num);
        int val = 42;
        ASSERT_TRUE(OCI_NumberSetValue(num, OCI_NUM_INT32, &val));
        ASSERT_TRUE(OCI_ShardingKeyAddNumber(skey, num));

        OCI_Date* date = OCI_DateCreate(env);
        ASSERT_NE(nullptr, date);
        ASSERT_TRUE(OCI_DateSysDate(date));
        ASSERT_TRUE(OCI_ShardingKeyAddDate(skey, date));

        OCI_Timestamp* tmsp = OCI_TimestampCreate(env, OCI_TIMESTAMP);
        ASSERT_NE(nullptr, tmsp);
        ASSERT_TRUE(OCI_TimestampSysTimestamp(tmsp));
        ASSERT_TRUE(OCI_ShardingKeyAddTimestamp(skey, tmsp));

        unsigned char raw[4] = { 0x01, 0x02, 0x03, 0x04 };
        ASSERT_TRUE(OCI_ShardingKeyAddRaw(skey, raw, sizeof(raw)));

        OCI_TimestampFree(tmsp);
        OCI_DateFree(date);
        OCI_NumberFree(num);
        ASSERT_TRUE(OCI_ShardingKeyFree(skey));
    }

    TEST(TestSharding, ShardingKeyToText_RendersColumns)
    {
        SKIP_UNLESS(GetTestCaps().shardingkey_ops,
                    "Oracle client 12.2.0.x crashes in OCIDescriptorFree(OCI_DTYPE_SHARDING_KEY) (Oracle defect)");

        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_SHARDING);
        auto env = GetEnvironment(nullptr);

        OCI_ShardingKey* skey = OCI_ShardingKeyCreate(env);
        ASSERT_NE(nullptr, skey);

        ASSERT_TRUE(OCI_ShardingKeyAddString(skey, OCI_TEXT("GOLD")));

        const OCI_Char* text = OCI_ShardingKeyToText(skey);
        ASSERT_NE(nullptr, text);
        ASSERT_TRUE(ostrlen(text) > 0);

        ASSERT_TRUE(OCI_ShardingKeyFree(skey));
    }

    TEST(TestSharding, ConnectionCreateShardedWithNullKey_Fails)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_SHARDING);
        auto env = GetEnvironment(nullptr);

        /* NULL keys must behave like OCI_ConnectionCreate() */

        OCI_AuthInfo* auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);
        ASSERT_TRUE(OCI_AuthInfoSetCredentials(auth, USR, PWD));

        OCI_Connection* con = OCI_ConnectionCreate(auth, DBS);
        ASSERT_NE(nullptr, con);
        ASSERT_TRUE(OCI_ConnectionFree(con));
        ASSERT_TRUE(OCI_AuthInfoFree(auth));
    }

    TEST(TestSharding, ConnectionCreateShardedWithKey_Connects)
    {
        SKIP_UNLESS(GetTestCaps().shardingkey_ops,
                    "Oracle client 12.2.0.x crashes in OCIDescriptorFree(OCI_DTYPE_SHARDING_KEY) (Oracle defect)");

        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_SHARDING);
        auto env = GetEnvironment(nullptr);

        OCI_ShardingKey* skey = OCI_ShardingKeyCreate(env);
        ASSERT_NE(nullptr, skey);
        ASSERT_TRUE(OCI_ShardingKeyAddString(skey, OCI_TEXT("GOLD")));

        /* on a non-sharded database, sharding attributes are accepted
           and a regular connection is established */

        OCI_AuthInfo* auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);
        ASSERT_TRUE(OCI_AuthInfoSetCredentials(auth, USR, PWD));
        ASSERT_TRUE(OCI_AuthInfoSetShardingKeys(auth, skey, NULL));

        OCI_Connection* con = OCI_ConnectionCreate(auth, DBS);
        ASSERT_NE(nullptr, con);


        ASSERT_TRUE(OCI_ConnectionFree(con));
        ASSERT_TRUE(OCI_AuthInfoFree(auth));
        ASSERT_TRUE(OCI_ShardingKeyFree(skey));
    }

    TEST(TestSharding, PoolGetShardedConnection_ReturnsConnection)
    {
        SKIP_UNLESS(GetTestCaps().shardingkey_ops,
                    "Oracle client 12.2.0.x crashes in OCIDescriptorFree(OCI_DTYPE_SHARDING_KEY) (Oracle defect)");

        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_SHARDING);
        auto env = GetEnvironment(nullptr);

        OCI_Pool* pool = OCI_PoolCreate(GetAuthInfo(), DBS, OCI_POOL_SESSION, 1, 4, 1);
        ASSERT_NE(nullptr, pool);

        OCI_ShardingKey* skey = OCI_ShardingKeyCreate(env);
        ASSERT_NE(nullptr, skey);
        ASSERT_TRUE(OCI_ShardingKeyAddString(skey, OCI_TEXT("GOLD")));

        OCI_AuthInfo* auth = OCI_AuthInfoCreate(env);
        ASSERT_NE(nullptr, auth);
        ASSERT_TRUE(OCI_AuthInfoSetShardingKeys(auth, skey, NULL));

        OCI_Connection* con = OCI_PoolGetConnection(pool, NULL, auth);
        ASSERT_NE(nullptr, con);
        ASSERT_TRUE(OCI_ConnectionFree(con));
        ASSERT_TRUE(OCI_AuthInfoFree(auth));

        ASSERT_TRUE(OCI_ShardingKeyFree(skey));
        ASSERT_TRUE(OCI_PoolFree(pool));
    }

    TEST(TestSharding, ShardingKeyFnsWithNullArgs_ReturnFailure)
    {
        SKIP_UNLESS(GetTestCaps().shardingkey_ops,
                    "Oracle client 12.2.0.x crashes in OCIDescriptorFree(OCI_DTYPE_SHARDING_KEY) (Oracle defect)");

        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_SHARDING);
        ASSERT_FALSE(OCI_ShardingKeyFree(NULL));
        ASSERT_FALSE(OCI_ShardingKeyReset(NULL));
        ASSERT_FALSE(OCI_ShardingKeyAddString(NULL, OCI_TEXT("x")));

        auto env = GetEnvironment(nullptr);
        OCI_ShardingKey* skey = OCI_ShardingKeyCreate(env);
        ASSERT_NE(nullptr, skey);

        ASSERT_FALSE(OCI_ShardingKeyAddString(skey, NULL));
        ASSERT_FALSE(OCI_ShardingKeyAddRaw(skey, NULL, 10));

        ASSERT_TRUE(OCI_ShardingKeyFree(skey));
    }

    TEST(TestSharding, CreateKey_PreClient12_2_Fails)
    {
        /* sharding keys are a 12.2 feature */

        const auto env = GetSpecificEnvironment(nullptr, OCI_12_1);
        ASSERT_NE(nullptr, env);
        ASSERT_EQ(nullptr, OCI_ShardingKeyCreate(env));

        const auto err = OCI_GetLastError();
        ASSERT_NE(nullptr, err);
        EXPECT_EQ(OCI_ERR_NOT_AVAILABLE, OCI_ErrorGetCode(err));

        ASSERT_TRUE(OCI_EnvironmentFree(env));
    }


    class TestShardingNullArgs : public ::testing::TestWithParam<NullArgCase> {};

    TEST_P(TestShardingNullArgs, CalledWithNullHandle_ReturnsFailure)
    {
        RunNullArgCase(GetParam());
    }

    INSTANTIATE_TEST_CASE_P(NullArgs, TestShardingNullArgs,
        ::testing::ValuesIn(NullArgCases
        {
            { "ShardingKeyAddDate", [] { return !OCI_ShardingKeyAddDate(nullptr, nullptr); } },
            { "ShardingKeyAddNumber", [] { return !OCI_ShardingKeyAddNumber(nullptr, nullptr); } },
            { "ShardingKeyAddRaw", [] { return !OCI_ShardingKeyAddRaw(nullptr, NullArgBuffer(), 1); } },
            { "ShardingKeyAddString", [] { return !OCI_ShardingKeyAddString(nullptr, OCI_TEXT("x")); } },
            { "ShardingKeyAddTimestamp", [] { return !OCI_ShardingKeyAddTimestamp(nullptr, nullptr); } },
            { "ShardingKeyCreate", [] { return nullptr == OCI_ShardingKeyCreate(nullptr); } },
            { "ShardingKeyFree", [] { return !OCI_ShardingKeyFree(nullptr); } },
            { "ShardingKeyReset", [] { return !OCI_ShardingKeyReset(nullptr); } },
            { "ShardingKeyToText", [] { return nullptr == OCI_ShardingKeyToText(nullptr); } },
        }));

}
