#include "ocilib_tests.h"
#include "NullArgs.h"

namespace TestCApi
{
    TEST(TestHash, CreateStringHashTable_ReturnsTable)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        auto table = OCI_HashTableCreate(env, OCI_HASH_DEFAULT_SIZE, OCI_HASH_STRING);
        ASSERT_NE(nullptr, table);
        ASSERT_EQ(OCI_HASH_STRING, OCI_HashTableGetType(table));
        ASSERT_EQ(OCI_HASH_DEFAULT_SIZE, OCI_HashTableGetSize(table));

        ASSERT_TRUE(OCI_HashTableFree(table));
    }

    TEST(TestHash, AddThenGetString_ReturnsValue)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        auto table = OCI_HashTableCreate(env, OCI_HASH_DEFAULT_SIZE, OCI_HASH_STRING);
        ASSERT_NE(nullptr, table);

        ASSERT_TRUE(OCI_HashTableAddString(table, OCI_TEXT("key"), OCI_TEXT("value")));
        const OCI_Char* str = OCI_HashTableGetString(table, OCI_TEXT("key"));
        ASSERT_NE(nullptr, str);
        ASSERT_EQ(String(OCI_TEXT("value")), String(str));

        ASSERT_TRUE(OCI_HashTableFree(table));
    }

    TEST(TestHash, LookupStringKey_ReturnsValue)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        auto table = OCI_HashTableCreate(env, OCI_HASH_DEFAULT_SIZE, OCI_HASH_STRING);
        ASSERT_NE(nullptr, table);

        ASSERT_TRUE(OCI_HashTableAddString(table, OCI_TEXT("key"), OCI_TEXT("value")));

        auto entry = OCI_HashTableLookup(table, OCI_TEXT("key"), TRUE);
        ASSERT_NE(nullptr, entry);
        auto value = OCI_HashTableGetValue(table, OCI_TEXT("key"));
        ASSERT_NE(nullptr, value);

        ASSERT_TRUE(OCI_HashTableFree(table));
    }

    TEST(TestHash, AddThenGetInt_ReturnsValue)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        auto itable = OCI_HashTableCreate(env, 16, OCI_HASH_INTEGER);
        ASSERT_NE(nullptr, itable);
        ASSERT_TRUE(OCI_HashTableAddInt32(itable, OCI_TEXT("i"), 123));
        ASSERT_EQ(123, OCI_HashTableGetInt32(itable, OCI_TEXT("i")));
        ASSERT_TRUE(OCI_HashTableFree(itable));
    }

    TEST(TestHash, AddThenGetPointer_ReturnsValue)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        auto ptable = OCI_HashTableCreate(env, 16, OCI_HASH_POINTER);
        ASSERT_NE(nullptr, ptable);
        OCI_Int32 x = 42;
        ASSERT_TRUE(OCI_HashTableAddPointer(ptable, OCI_TEXT("p"), &x));
        ASSERT_EQ(&x, OCI_HashTableGetPointer(ptable, OCI_TEXT("p")));
        ASSERT_TRUE(OCI_HashTableFree(ptable));
    }

    /* --- public-API coverage of the dropped OcilibHash* internals:
       OCI_HashTableLookup / OCI_HashTableGetValue / OCI_HashTableGetEntry /
       OCI_HashNextEntry / OCI_HashTableGetString traverse the internal value
       chains (OcilibHashEntryValueCount / OcilibHashLookup /
       OcilibHashAddString paths) --- */

    TEST(TestHash, AddStringKeysThenLookup_ReturnsValues)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto table = OCI_HashTableCreate(env, 16, OCI_HASH_STRING);
        ASSERT_NE(nullptr, table);

        ASSERT_TRUE(OCI_HashTableAddString(table, OCI_TEXT("k1"), OCI_TEXT("v1")));
        ASSERT_TRUE(OCI_HashTableAddString(table, OCI_TEXT("k2"), OCI_TEXT("v2")));

        /* OcilibHashLookup + OcilibHashGetValue via public getters */
        ASSERT_EQ(String(OCI_TEXT("v1")), String(OCI_HashTableGetString(table, OCI_TEXT("k1"))));
        ASSERT_EQ(String(OCI_TEXT("v2")), String(OCI_HashTableGetString(table, OCI_TEXT("k2"))));
        ASSERT_EQ(nullptr, OCI_HashTableGetString(table, OCI_TEXT("nope")));

        const auto e1 = OCI_HashTableLookup(table, OCI_TEXT("k1"), FALSE);
        ASSERT_NE(nullptr, e1);
        const auto v1 = OCI_HashTableGetValue(table, OCI_TEXT("k1"));
        ASSERT_NE(nullptr, v1);
        /* entry-by-index walks internal buckets: index 0 may or may not have
           an entry; out-of-range must return NULL */
        const auto e1g = OCI_HashTableGetEntry(table, 0);
        (void)e1g;
        ASSERT_EQ(nullptr, OCI_HashTableGetEntry(table, 0xFFFFFFFFu));

        ASSERT_TRUE(OCI_HashTableFree(table));
    }

    TEST(TestHash, HashFnsWithNullArgs_ReturnFailure)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        /* NULL table hits CHECK_PTR arms */
        ASSERT_EQ(0u, OCI_HashTableGetSize(nullptr));
        ASSERT_EQ(OCI_UNKNOWN, (OCI_Int32)OCI_HashTableGetType(nullptr));
        ASSERT_FALSE(OCI_HashTableAddString(nullptr, OCI_TEXT("k"), OCI_TEXT("v")));
        ASSERT_EQ(nullptr, OCI_HashTableGetString(nullptr, OCI_TEXT("k")));
        ASSERT_FALSE(OCI_HashTableAddInt32(nullptr, OCI_TEXT("k"), 1));
        ASSERT_EQ(0, OCI_HashTableGetInt32(nullptr, OCI_TEXT("k")));
        ASSERT_FALSE(OCI_HashTableAddPointer(nullptr, OCI_TEXT("k"), nullptr));
        ASSERT_EQ(nullptr, OCI_HashTableGetPointer(nullptr, OCI_TEXT("k")));
        ASSERT_EQ(nullptr, OCI_HashTableLookup(nullptr, OCI_TEXT("k"), FALSE));
        ASSERT_EQ(nullptr, OCI_HashTableGetValue(nullptr, OCI_TEXT("k")));
        ASSERT_EQ(nullptr, OCI_HashTableGetEntry(nullptr, 0));
        ASSERT_FALSE(OCI_HashTableFree(nullptr));
    }

    class TestHashNullArgs : public ::testing::TestWithParam<NullArgCase> {};

    TEST_P(TestHashNullArgs, CalledWithNullHandle_ReturnsFailure)
    {
        RunNullArgCase(GetParam());
    }

    INSTANTIATE_TEST_CASE_P(NullArgs, TestHashNullArgs,
        ::testing::ValuesIn(NullArgCases
        {
            { "HashAddInt", [] { return !OCI_HashTableAddInt32(nullptr, OCI_TEXT("x"), 1); } },
            { "HashAddPointer", [] { return !OCI_HashTableAddPointer(nullptr, OCI_TEXT("x"), NullArgBuffer()); } },
            { "HashAddString", [] { return !OCI_HashTableAddString(nullptr, OCI_TEXT("x"), OCI_TEXT("x")); } },
            { "HashCreate", [] { return nullptr == OCI_HashTableCreate(nullptr, 1, 1); } },
            { "HashFree", [] { return !OCI_HashTableFree(nullptr); } },
            { "HashGetEntry", [] { return nullptr == OCI_HashTableGetEntry(nullptr, 1); } },
            { "HashGetInt", [] { return 0 == OCI_HashTableGetInt32(nullptr, OCI_TEXT("x")); } },
            { "HashGetPointer", [] { return nullptr == OCI_HashTableGetPointer(nullptr, OCI_TEXT("x")); } },
            { "HashGetSize", [] { return 0 == OCI_HashTableGetSize(nullptr); } },
            { "HashGetString", [] { return nullptr == OCI_HashTableGetString(nullptr, OCI_TEXT("x")); } },
            { "HashGetType", [] { return OCI_UNKNOWN == OCI_HashTableGetType(nullptr); } },
            { "HashGetValue", [] { return nullptr == OCI_HashTableGetValue(nullptr, OCI_TEXT("x")); } },
            { "HashLookup", [] { return nullptr == OCI_HashTableLookup(nullptr, OCI_TEXT("x"), FALSE); } },
        }));

}
