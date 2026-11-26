#include "ocilib_tests.h"
#include "TestFeatures.h"
#include "NullArgs.h"

namespace TestCApi
{
    TEST(TestElement, GetThenSetOnElement_RoundTripsValue)
    {
        ExecDML(OCI_TEXT("CREATE OR REPLACE TYPE TestElement_StrVarray AS VARRAY(10) OF VARCHAR2(50)"));

        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, conn);

        const auto stmt = OCI_StatementCreate(conn);
        ASSERT_NE(nullptr, stmt);

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("SELECT TestElement_StrVarray('alpha', 'beta') FROM DUAL")));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));

        const auto coll = OCI_ResultsetGetColl(rs, 0);
        ASSERT_NE(nullptr, coll);

        const auto elem1 = OCI_CollectionGetElementByIndex(coll, 0);
        ASSERT_NE(nullptr, elem1);
        const OCI_Char* str = OCI_ElementGetString(elem1);
        ASSERT_NE(nullptr, str);
        ASSERT_EQ(String(OCI_TEXT("alpha")), String(str));
        ASSERT_FALSE(OCI_ElementIsNull(elem1));

        const auto typinf = OCI_TypeInfoGet(conn, OCI_TEXT("TestElement_StrVarray"), OCI_TIF_TYPE);
        ASSERT_NE(nullptr, typinf);

        const auto local = OCI_ElementCreate(typinf);
        ASSERT_NE(nullptr, local);

        ASSERT_TRUE(OCI_ElementSetString(local, OCI_TEXT("local value")));
        ASSERT_EQ(String(OCI_TEXT("local value")), String(OCI_ElementGetString(local)));

        ASSERT_TRUE(OCI_ElementSetNull(local));
        ASSERT_TRUE(OCI_ElementIsNull(local));

        ASSERT_TRUE(OCI_ElementFree(local));
        ASSERT_TRUE(OCI_TypeInfoFree(typinf));
        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

        ExecDML(OCI_TEXT("DROP TYPE TestElement_StrVarray"));
    }

    /* -------------------------------------------------------------------------
       Parameterized: element get/set round-trip per collection element type
       ------------------------------------------------------------------------- */

    struct ElemCase
    {
        const char* name;
        void (*run)(OCI_Environment*, OCI_Connection*, OCI_Statement*);
    };

    void PrintTo(const ElemCase& c, std::ostream* os) { *os << c.name; }

    static void ElemNumVarray(OCI_Environment* env, OCI_Connection*, OCI_Statement* stmt)
    {
        ExecDML(OCI_TEXT("create or replace type TestElement_AllNumVarray as varray(3) of number"));

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("SELECT TestElement_AllNumVarray(3.14, 2.71) FROM DUAL")));
        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));

        const auto coll = OCI_ResultsetGetColl(rs, 0);
        ASSERT_NE(nullptr, coll);
        ASSERT_EQ((OCI_UInt32) OCI_COLL_VARRAY, OCI_CollectionGetType(coll));

        const auto elem = OCI_CollectionGetElementByIndex(coll, 0);
        ASSERT_NE(nullptr, elem);
        ASSERT_FALSE(OCI_ElementIsNull(elem));

        const auto num = OCI_ElementGetNumber(elem);
        ASSERT_NE(nullptr, num);
        OCI_Double d = 0.0;
        ASSERT_TRUE(OCI_NumberGetValue(num, OCI_NUM_DOUBLE, &d));
        EXPECT_DOUBLE_EQ(3.14, d);
        EXPECT_EQ(3, OCI_ElementGetInt32(elem));

        const auto local = OCI_ElementCreate(OCI_CollectionGetTypeInfo(coll));
        ASSERT_NE(nullptr, local);
        ASSERT_TRUE(OCI_ElementSetInt32(local, 5));
        EXPECT_EQ(5, OCI_ElementGetInt32(local));
        ASSERT_TRUE(OCI_ElementSetDouble(local, 6.5));
        EXPECT_DOUBLE_EQ(6.5, OCI_ElementGetDouble(local));

        const auto num2 = OCI_NumberCreate(env);
        OCI_Int32 n = 7;
        ASSERT_TRUE(OCI_NumberSetValue(num2, OCI_NUM_INT32, &n));
        ASSERT_TRUE(OCI_ElementSetNumber(local, num2));
        EXPECT_EQ(7, OCI_ElementGetInt32(local));
        ASSERT_TRUE(OCI_NumberFree(num2));

        ASSERT_TRUE(OCI_ElementSetNull(local));
        EXPECT_TRUE(OCI_ElementIsNull(local));
        ASSERT_TRUE(OCI_ElementFree(local));

        ExecDML(OCI_TEXT("drop type TestElement_AllNumVarray"));
    }

    static void ElemStrVarray(OCI_Environment*, OCI_Connection*, OCI_Statement* stmt)
    {
        ExecDML(OCI_TEXT("create or replace type TestElement_AllStrVarray as varray(3) of varchar2(50)"));

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("SELECT TestElement_AllStrVarray('alpha', 'beta') FROM DUAL")));
        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));

        const auto coll = OCI_ResultsetGetColl(rs, 0);
        const auto elem = OCI_CollectionGetElementByIndex(coll, 0);
        EXPECT_EQ(String(OCI_TEXT("alpha")), String(OCI_ElementGetString(elem)));

        const auto local = OCI_ElementCreate(OCI_CollectionGetTypeInfo(coll));
        ASSERT_TRUE(OCI_ElementSetString(local, OCI_TEXT("local value")));
        EXPECT_EQ(String(OCI_TEXT("local value")), String(OCI_ElementGetString(local)));
        ASSERT_TRUE(OCI_ElementSetString(local, nullptr));
        EXPECT_TRUE(OCI_ElementIsNull(local));
        ASSERT_TRUE(OCI_ElementFree(local));

        ExecDML(OCI_TEXT("drop type TestElement_AllStrVarray"));
    }

    static void ElemDateVarray(OCI_Environment* env, OCI_Connection*, OCI_Statement* stmt)
    {
        ExecDML(OCI_TEXT("create or replace type TestElement_AllDateVarray as varray(2) of date"));

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("SELECT TestElement_AllDateVarray(DATE '2023-06-15') FROM DUAL")));
        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));

        const auto coll = OCI_ResultsetGetColl(rs, 0);
        const auto elem = OCI_CollectionGetElementByIndex(coll, 0);
        const auto date = OCI_ElementGetDate(elem);
        ASSERT_NE(nullptr, date);
        OCI_Int32 y = 0, m = 0, d = 0;
        ASSERT_TRUE(OCI_DateGetDate(date, &y, &m, &d));
        EXPECT_EQ(2023, y);
        EXPECT_EQ(6, m);
        EXPECT_EQ(15, d);

        const auto local = OCI_ElementCreate(OCI_CollectionGetTypeInfo(coll));
        const auto d2 = OCI_DateCreate(env);
        ASSERT_TRUE(OCI_DateSetDateTime(d2, 2024, 1, 2, 3, 4, 5));
        ASSERT_TRUE(OCI_ElementSetDate(local, d2));
        const auto d3 = OCI_ElementGetDate(local);
        ASSERT_NE(nullptr, d3);
        EXPECT_EQ(0, OCI_DateCompare(d2, d3));
        ASSERT_TRUE(OCI_DateFree(d2));
        ASSERT_TRUE(OCI_ElementFree(local));

        ExecDML(OCI_TEXT("drop type TestElement_AllDateVarray"));
    }

    static void ElemTsVarray(OCI_Environment* env, OCI_Connection*, OCI_Statement* stmt)
    {
        ExecDML(OCI_TEXT("create or replace type TestElement_AllTsVarray as varray(2) of timestamp"));

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("SELECT TestElement_AllTsVarray(TIMESTAMP '2023-06-15 12:30:00') FROM DUAL")));
        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));

        const auto coll = OCI_ResultsetGetColl(rs, 0);
        const auto elem = OCI_CollectionGetElementByIndex(coll, 0);
        const auto ts = OCI_ElementGetTimestamp(elem);
        ASSERT_NE(nullptr, ts);

        const auto local = OCI_ElementCreate(OCI_CollectionGetTypeInfo(coll));
        const auto ts2 = OCI_TimestampCreate(env, OCI_TIMESTAMP);
        ASSERT_TRUE(OCI_TimestampConstruct(ts2, 2024, 1, 2, 3, 4, 5, 0, nullptr));
        ASSERT_TRUE(OCI_ElementSetTimestamp(local, ts2));
        const auto ts3 = OCI_ElementGetTimestamp(local);
        ASSERT_NE(nullptr, ts3);
        EXPECT_EQ(0, OCI_TimestampCompare(ts2, ts3));
        ASSERT_TRUE(OCI_TimestampFree(ts2));
        ASSERT_TRUE(OCI_ElementFree(local));

        ExecDML(OCI_TEXT("drop type TestElement_AllTsVarray"));
    }

    static void ElemItvVarray(OCI_Environment* env, OCI_Connection*, OCI_Statement* stmt)
    {
        ExecDML(OCI_TEXT("create or replace type TestElement_AllItvVarray as varray(2) of interval day to second"));

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("SELECT TestElement_AllItvVarray(INTERVAL '1 02:03:04' DAY TO SECOND) FROM DUAL")));
        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));

        const auto coll = OCI_ResultsetGetColl(rs, 0);
        const auto elem = OCI_CollectionGetElementByIndex(coll, 0);
        const auto itv = OCI_ElementGetInterval(elem);
        ASSERT_NE(nullptr, itv);
        OCI_Int32 day = 0, hour = 0, min = 0, sec = 0, nsec = 0;
        ASSERT_TRUE(OCI_IntervalGetDaySecond(itv, &day, &hour, &min, &sec, &nsec));
        EXPECT_EQ(1, day);
        EXPECT_EQ(2, hour);

        const auto local = OCI_ElementCreate(OCI_CollectionGetTypeInfo(coll));
        const auto itv2 = OCI_IntervalCreate(env, OCI_INTERVAL_DS);
        ASSERT_TRUE(OCI_IntervalSetDaySecond(itv2, 5, 6, 7, 8, 0));
        ASSERT_TRUE(OCI_ElementSetInterval(local, itv2));
        const auto itv3 = OCI_ElementGetInterval(local);
        ASSERT_NE(nullptr, itv3);
        EXPECT_EQ(0, OCI_IntervalCompare(itv2, itv3));
        ASSERT_TRUE(OCI_IntervalFree(itv2));
        ASSERT_TRUE(OCI_ElementFree(local));

        ExecDML(OCI_TEXT("drop type TestElement_AllItvVarray"));
    }

    static void ElemRawVarray(OCI_Environment*, OCI_Connection*, OCI_Statement* stmt)
    {
        ExecDML(OCI_TEXT("create or replace type TestElement_AllRawVarray as varray(2) of raw(20)"));

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("SELECT TestElement_AllRawVarray(HEXTORAW('00010203'), HEXTORAW('0405')) FROM DUAL")));
        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));

        const auto coll = OCI_ResultsetGetColl(rs, 0);
        const auto elem = OCI_CollectionGetElementByIndex(coll, 0);
        unsigned char out[20] = {};
        ASSERT_EQ(4u, OCI_ElementGetRaw(elem, out, sizeof(out)));
        EXPECT_EQ(4u, OCI_ElementGetRawSize(elem));
        unsigned char expected[] = { 0x00, 0x01, 0x02, 0x03 };
        EXPECT_EQ(0, memcmp(expected, out, 4));

        const auto local = OCI_ElementCreate(OCI_CollectionGetTypeInfo(coll));
        unsigned char data[] = { 0xAA, 0xBB, 0xCC };
        ASSERT_TRUE(OCI_ElementSetRaw(local, data, sizeof(data)));
        unsigned char out2[20] = {};
        EXPECT_EQ(3u, OCI_ElementGetRaw(local, out2, sizeof(out2)));
        EXPECT_EQ(0, memcmp(data, out2, 3));
        ASSERT_TRUE(OCI_ElementFree(local));

        ExecDML(OCI_TEXT("drop type TestElement_AllRawVarray"));
    }

    static void ElemObjVarray(OCI_Environment*, OCI_Connection* conn, OCI_Statement* stmt)
    {
        ExecDML(OCI_TEXT("create or replace type TestElement_AllObjT as object(code int, name varchar2(20))"));
        ExecDML(OCI_TEXT("create or replace type TestElement_AllObjVarray as varray(2) of TestElement_AllObjT"));

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("SELECT TestElement_AllObjVarray(TestElement_AllObjT(1,'a'), TestElement_AllObjT(2,'b')) FROM DUAL")));
        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));

        const auto coll = OCI_ResultsetGetColl(rs, 0);
        const auto elem = OCI_CollectionGetElementByIndex(coll, 0);
        const auto obj = OCI_ElementGetObject(elem);
        ASSERT_NE(nullptr, obj);
        EXPECT_EQ(1, OCI_ObjectGetInt32(obj, OCI_TEXT("CODE")));

        const auto local = OCI_ElementCreate(OCI_CollectionGetTypeInfo(coll));
        const auto objType = OCI_TypeInfoGet(conn, OCI_TEXT("TestElement_AllObjT"), OCI_TIF_TYPE);
        const auto obj2 = OCI_ObjectCreate(objType);
        ASSERT_TRUE(OCI_ObjectSetInt32(obj2, OCI_TEXT("CODE"), 9));
        ASSERT_TRUE(OCI_ObjectSetString(obj2, OCI_TEXT("NAME"), OCI_TEXT("local")));
        ASSERT_TRUE(OCI_ElementSetObject(local, obj2));
        const auto obj3 = OCI_ElementGetObject(local);
        ASSERT_NE(nullptr, obj3);
        EXPECT_EQ(9, OCI_ObjectGetInt32(obj3, OCI_TEXT("CODE")));
        ASSERT_TRUE(OCI_ObjectFree(obj2));
        ASSERT_TRUE(OCI_TypeInfoFree(objType));
        ASSERT_TRUE(OCI_ElementFree(local));

        ExecDML(OCI_TEXT("drop type TestElement_AllObjVarray"));
        ExecDML(OCI_TEXT("drop type TestElement_AllObjT"));
    }

    static void ElemCollVarray(OCI_Environment*, OCI_Connection* conn, OCI_Statement* stmt)
    {
        ExecDML(OCI_TEXT("create or replace type TestElement_AllNumVarray as varray(3) of number"));
        ExecDML(OCI_TEXT("create or replace type TestElement_AllCollVarray as varray(2) of TestElement_AllNumVarray"));

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("SELECT TestElement_AllCollVarray(TestElement_AllNumVarray(1,2), TestElement_AllNumVarray(3,4)) FROM DUAL")));
        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));

        const auto coll = OCI_ResultsetGetColl(rs, 0);
        const auto elem = OCI_CollectionGetElementByIndex(coll, 0);
        const auto inner = OCI_ElementGetCollection(elem);
        ASSERT_NE(nullptr, inner);
        EXPECT_EQ(2u, OCI_CollectionGetCount(inner));

        const auto local = OCI_ElementCreate(OCI_CollectionGetTypeInfo(coll));
        const auto innerType = OCI_TypeInfoGet(conn, OCI_TEXT("TestElement_AllNumVarray"), OCI_TIF_TYPE);
        const auto innerColl = OCI_CollectionCreate(innerType);
        const auto e = OCI_ElementCreate(innerType);
        ASSERT_TRUE(OCI_ElementSetInt32(e, 5));
        ASSERT_TRUE(OCI_CollectionAppend(innerColl, e));
        ASSERT_TRUE(OCI_ElementFree(e));
        ASSERT_TRUE(OCI_ElementSetCollection(local, innerColl));
        const auto inner2 = OCI_ElementGetCollection(local);
        ASSERT_NE(nullptr, inner2);
        EXPECT_EQ(1u, OCI_CollectionGetCount(inner2));
        ASSERT_TRUE(OCI_CollectionFree(innerColl));
        ASSERT_TRUE(OCI_TypeInfoFree(innerType));
        ASSERT_TRUE(OCI_ElementFree(local));

        ExecDML(OCI_TEXT("drop type TestElement_AllCollVarray"));
        ExecDML(OCI_TEXT("drop type TestElement_AllNumVarray"));
    }


    static void ElemLobColl(OCI_Environment*, OCI_Connection* conn, OCI_Statement* stmt)
    {
        ExecDML(OCI_TEXT("CREATE OR REPLACE TYPE TestElement_LobColl AS VARRAY(2) OF CLOB"));

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("SELECT TestElement_LobColl(TO_CLOB('hello'), TO_CLOB('world')) FROM DUAL")));
        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));

        const auto coll = OCI_ResultsetGetColl(rs, 0);
        ASSERT_NE(nullptr, coll);
        const auto elem = OCI_CollectionGetElementByIndex(coll, 0);
        ASSERT_NE(nullptr, elem);
        const auto lob = OCI_ElementGetLob(elem);
        ASSERT_NE(nullptr, lob);
        EXPECT_EQ((OCI_UInt64) 5, OCI_LobGetLength(lob));

        const auto local = OCI_ElementCreate(OCI_CollectionGetTypeInfo(coll));
        ASSERT_NE(nullptr, local);
        const auto lob2 = OCI_LobCreate(conn, OCI_CLOB);
        ASSERT_NE(nullptr, lob2);
        OCI_UInt32 lob_cc = 5, lob_bc = 0;
        ASSERT_TRUE(OCI_LobWrite(lob2, (void*) OCI_TEXT("tests"), &lob_cc, &lob_bc));
        ASSERT_TRUE(OCI_ElementSetLob(local, lob2));
        const auto lob3 = OCI_ElementGetLob(local);
        ASSERT_NE(nullptr, lob3);
        EXPECT_EQ((OCI_UInt64) 5, OCI_LobGetLength(lob3));
        ASSERT_TRUE(OCI_ElementSetLob(local, nullptr));
        EXPECT_TRUE(OCI_ElementIsNull(local));

        ASSERT_TRUE(OCI_LobFree(lob2));
        ASSERT_TRUE(OCI_ElementFree(local));

        ExecDML(OCI_TEXT("DROP TYPE TestElement_LobColl"));
    }

    static void ElemFileColl(OCI_Environment*, OCI_Connection* conn, OCI_Statement* stmt)
    {
        ExecDML(OCI_TEXT("CREATE OR REPLACE TYPE TestElement_FileColl AS VARRAY(1) OF BFILE"));

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("SELECT TestElement_FileColl(BFILENAME('FAKE_DIR', 'a.txt')) FROM DUAL")));
        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));

        const auto coll = OCI_ResultsetGetColl(rs, 0);
        ASSERT_NE(nullptr, coll);
        const auto elem = OCI_CollectionGetElementByIndex(coll, 0);
        ASSERT_NE(nullptr, elem);
        const auto file = OCI_ElementGetFile(elem);
        ASSERT_NE(nullptr, file);
        EXPECT_EQ(String(OCI_TEXT("FAKE_DIR")), String(OCI_FileGetDirectory(file)));
        EXPECT_EQ(String(OCI_TEXT("a.txt")), String(OCI_FileGetName(file)));

        const auto local = OCI_ElementCreate(OCI_CollectionGetTypeInfo(coll));
        ASSERT_NE(nullptr, local);
        const auto file2 = OCI_FileCreate(conn, OCI_BFILE);
        ASSERT_NE(nullptr, file2);
        ASSERT_TRUE(OCI_FileSetName(file2, OCI_TEXT("FAKE_DIR"), OCI_TEXT("b.txt")));
        ASSERT_TRUE(OCI_ElementSetFile(local, file2));
        const auto file3 = OCI_ElementGetFile(local);
        ASSERT_NE(nullptr, file3);
        EXPECT_EQ(String(OCI_TEXT("b.txt")), String(OCI_FileGetName(file3)));
        ASSERT_TRUE(OCI_ElementSetFile(local, nullptr));
        EXPECT_TRUE(OCI_ElementIsNull(local));

        ASSERT_TRUE(OCI_FileFree(file2));
        ASSERT_TRUE(OCI_ElementFree(local));

        ExecDML(OCI_TEXT("DROP TYPE TestElement_FileColl"));
    }

    static void ElemRefColl(OCI_Environment*, OCI_Connection* conn, OCI_Statement* stmt)
    {
        ExecDML(OCI_TEXT("CREATE OR REPLACE TYPE TestElement_RefT AS OBJECT(code int)"));
        ExecDML(OCI_TEXT("CREATE TABLE TestElement_RefTable OF TestElement_RefT"));
        ExecDML(OCI_TEXT("INSERT INTO TestElement_RefTable VALUES (1)"));
        ExecDML(OCI_TEXT("CREATE OR REPLACE TYPE TestElement_RefColl AS VARRAY(1) OF REF TestElement_RefT"));

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("SELECT TestElement_RefColl(REF(t)) FROM TestElement_RefTable t")));
        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));

        const auto coll = OCI_ResultsetGetColl(rs, 0);
        ASSERT_NE(nullptr, coll);
        const auto elem = OCI_CollectionGetElementByIndex(coll, 0);
        ASSERT_NE(nullptr, elem);
        const auto ref = OCI_ElementGetReference(elem);
        ASSERT_NE(nullptr, ref);
        EXPECT_FALSE(OCI_ReferenceIsNull(ref));

        const auto local = OCI_ElementCreate(OCI_CollectionGetTypeInfo(coll));
        ASSERT_NE(nullptr, local);
        const auto objType = OCI_TypeInfoGet(conn, OCI_TEXT("TestElement_RefT"), OCI_TIF_TYPE);
        const auto ref2 = OCI_ReferenceCreate(objType);
        ASSERT_NE(nullptr, ref2);
        ASSERT_TRUE(OCI_ReferenceAssign(ref2, ref));
        ASSERT_TRUE(OCI_ElementSetReference(local, ref2));
        const auto ref3 = OCI_ElementGetReference(local);
        ASSERT_NE(nullptr, ref3);
        EXPECT_FALSE(OCI_ReferenceIsNull(ref3));
        ASSERT_TRUE(OCI_ElementSetReference(local, nullptr));
        EXPECT_TRUE(OCI_ElementIsNull(local));

        ASSERT_TRUE(OCI_ReferenceFree(ref2));
        ASSERT_TRUE(OCI_ElementFree(local));
        ASSERT_TRUE(OCI_TypeInfoFree(objType));

        ExecDML(OCI_TEXT("DROP TYPE TestElement_RefColl"));
        ExecDML(OCI_TEXT("DROP TABLE TestElement_RefTable"));
        ExecDML(OCI_TEXT("DROP TYPE TestElement_RefT"));
    }
    class TestElemGetSet : public ::testing::TestWithParam<ElemCase>
    {
    protected:
        OCI_Environment* env = nullptr;
        OCI_Connection* conn = nullptr;
        OCI_Statement* stmt = nullptr;

        void SetUp() override
        {
            env = GetEnvironment(nullptr);
            ASSERT_NE(nullptr, env);
            conn = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
            ASSERT_NE(nullptr, conn);
            stmt = OCI_StatementCreate(conn);
            ASSERT_NE(nullptr, stmt);
        }

        void TearDown() override
        {
            if (stmt) OCI_StatementFree(stmt);
            if (conn) OCI_ConnectionFree(conn);
        }
    };

    TEST_P(TestElemGetSet, GetThenSetOnEachElementType_RoundTripsValue)
    {
        GetParam().run(env, conn, stmt);
    }

    INSTANTIATE_TEST_CASE_P(ElemType, TestElemGetSet,
        ::testing::Values(
            ElemCase{ "NumVarray",  ElemNumVarray },
            ElemCase{ "StrVarray",  ElemStrVarray },
            ElemCase{ "DateVarray", ElemDateVarray },
            ElemCase{ "TsVarray",   ElemTsVarray },
            ElemCase{ "ItvVarray",  ElemItvVarray },
            ElemCase{ "RawVarray",  ElemRawVarray },
            ElemCase{ "ObjVarray",  ElemObjVarray },
            ElemCase{ "CollVarray", ElemCollVarray },
            ElemCase{ "LobColl",    ElemLobColl },
            ElemCase{ "FileColl",   ElemFileColl },
            ElemCase{ "RefColl",    ElemRefColl }));

    /* -------------------------------------------------------------------------
       Parameterized: numeric elem setter/getter round-trip per subtype
       ------------------------------------------------------------------------- */

    struct ElemNumCase
    {
        const char* name;
        void (*run)(OCI_Element*);
    };

    void PrintTo(const ElemNumCase& c, std::ostream* os) { *os << c.name; }

    static void ElemNumSetShort(OCI_Element* e)
    {
        ASSERT_TRUE(OCI_ElementSetInt16(e, 5));
        EXPECT_EQ(5, OCI_ElementGetInt32(e));
    }
    static void ElemNumSetUShort(OCI_Element* e)
    {
        ASSERT_TRUE(OCI_ElementSetUInt16(e, 6));
        EXPECT_EQ(6, OCI_ElementGetInt32(e));
    }
    static void ElemNumSetInt(OCI_Element* e)
    {
        ASSERT_TRUE(OCI_ElementSetInt32(e, 7));
        EXPECT_EQ(7, OCI_ElementGetInt32(e));
    }
    static void ElemNumSetUInt(OCI_Element* e)
    {
        ASSERT_TRUE(OCI_ElementSetUInt32(e, 8u));
        EXPECT_EQ(8, OCI_ElementGetInt32(e));
    }
    static void ElemNumSetBigInt(OCI_Element* e)
    {
        ASSERT_TRUE(OCI_ElementSetInt64(e, static_cast<OCI_Int64>(9)));
        EXPECT_EQ(9, OCI_ElementGetInt32(e));
    }
    static void ElemNumSetUBigInt(OCI_Element* e)
    {
        ASSERT_TRUE(OCI_ElementSetUInt64(e, static_cast<OCI_UInt64>(10)));
        EXPECT_EQ(10, OCI_ElementGetInt32(e));
    }
    static void ElemNumSetFloat(OCI_Element* e)
    {
        ASSERT_TRUE(OCI_ElementSetFloat(e, 1.5f));
        EXPECT_NEAR(1.5, OCI_ElementGetDouble(e), 0.01);
    }
    static void ElemNumSetDouble(OCI_Element* e)
    {
        ASSERT_TRUE(OCI_ElementSetDouble(e, 2.5));
        EXPECT_NEAR(2.5, OCI_ElementGetDouble(e), 0.01);
    }

    class TestElemNum : public ::testing::TestWithParam<ElemNumCase>
    {
    protected:
        OCI_Connection* conn = nullptr;
        OCI_Statement* stmt = nullptr;
        OCI_Collection* coll = nullptr;
        OCI_Element* local = nullptr;

        void SetUp() override
        {
            ExecDML(OCI_TEXT("CREATE OR REPLACE TYPE TestElement_NumVar2 AS VARRAY(2) OF NUMBER"));

            conn = OCI_ConnectionCreate(GetEnvironment(nullptr), DBS, USR, PWD, OCI_SESSION_DEFAULT);
            ASSERT_NE(nullptr, conn);
            stmt = OCI_StatementCreate(conn);
            ASSERT_NE(nullptr, stmt);
            ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("SELECT TestElement_NumVar2(3.14, -2) FROM DUAL")));
            const auto rs = OCI_StatementGetResultset(stmt);
            ASSERT_NE(nullptr, rs);
            ASSERT_TRUE(OCI_ResultsetFetchNext(rs));
            coll = OCI_ResultsetGetColl(rs, 0);
            ASSERT_NE(nullptr, coll);
            local = OCI_ElementCreate(OCI_CollectionGetTypeInfo(coll));
            ASSERT_NE(nullptr, local);
        }

        void TearDown() override
        {
            if (local) OCI_ElementFree(local);
            if (stmt) OCI_StatementFree(stmt);
            if (conn) OCI_ConnectionFree(conn);

            ExecDML(OCI_TEXT("DROP TYPE TestElement_NumVar2"));
        }
    };

    TEST_P(TestElemNum, SetThenGetOnLocalElem_RoundTripsValue)
    {
        GetParam().run(local);
    }

    INSTANTIATE_TEST_CASE_P(NumSubtype, TestElemNum,
        ::testing::Values(
            ElemNumCase{ "Short",   ElemNumSetShort },
            ElemNumCase{ "UShort",  ElemNumSetUShort },
            ElemNumCase{ "Int",     ElemNumSetInt },
            ElemNumCase{ "UInt",    ElemNumSetUInt },
            ElemNumCase{ "BigInt",  ElemNumSetBigInt },
            ElemNumCase{ "UBigInt", ElemNumSetUBigInt },
            ElemNumCase{ "Float",   ElemNumSetFloat },
            ElemNumCase{ "Double",  ElemNumSetDouble }));

    TEST_F(TestElemNum, FetchedNumElem_CoercesToAllNumericGetters)
    {
        const auto elem = OCI_CollectionGetElementByIndex(coll, 0);
        ASSERT_NE(nullptr, elem);

        EXPECT_EQ(3, OCI_ElementGetInt16(elem));
        EXPECT_EQ(3u, OCI_ElementGetUInt16(elem));
        EXPECT_EQ(3, OCI_ElementGetInt32(elem));
        EXPECT_EQ(3u, OCI_ElementGetUInt32(elem));
        EXPECT_EQ(3, OCI_ElementGetInt64(elem));
        EXPECT_EQ(3u, OCI_ElementGetUInt64(elem));
        EXPECT_NEAR(3.14f, OCI_ElementGetFloat(elem), 0.01f);
        EXPECT_NEAR(3.14, OCI_ElementGetDouble(elem), 0.01);
    }




    /* -------------------------------------------------------------------------
       Parameterized: typed NULL setter marks local elem null per elem type
       ------------------------------------------------------------------------- */

    struct ElemNullCase
    {
        const char* name;
        void (*run)(OCI_Connection*);
    };

    void PrintTo(const ElemNullCase& c, std::ostream* os) { *os << c.name; }

    static void ElemNullSetObject(OCI_Connection* conn)
    {
        ExecDML(OCI_TEXT("CREATE OR REPLACE TYPE TestElement_NullObjT AS OBJECT(code int, name varchar2(20))"));
        ExecDML(OCI_TEXT("CREATE OR REPLACE TYPE TestElement_NullObjColl AS VARRAY(1) OF TestElement_NullObjT"));
        const auto typinf = OCI_TypeInfoGet(conn, OCI_TEXT("TestElement_NullObjColl"), OCI_TIF_TYPE);
        const auto local = OCI_ElementCreate(typinf);
        ASSERT_TRUE(OCI_ElementSetObject(local, nullptr));
        EXPECT_TRUE(OCI_ElementIsNull(local));
        ASSERT_TRUE(OCI_ElementFree(local));
        ASSERT_TRUE(OCI_TypeInfoFree(typinf));
        ExecDML(OCI_TEXT("DROP TYPE TestElement_NullObjColl"));
        ExecDML(OCI_TEXT("DROP TYPE TestElement_NullObjT"));
    }
    static void ElemNullSetColl(OCI_Connection* conn)
    {
        ExecDML(OCI_TEXT("CREATE OR REPLACE TYPE TestElement_NullNumColl AS VARRAY(1) OF NUMBER"));
        ExecDML(OCI_TEXT("CREATE OR REPLACE TYPE TestElement_NullCollColl AS VARRAY(1) OF TestElement_NullNumColl"));
        const auto typinf = OCI_TypeInfoGet(conn, OCI_TEXT("TestElement_NullCollColl"), OCI_TIF_TYPE);
        const auto local = OCI_ElementCreate(typinf);
        ASSERT_TRUE(OCI_ElementSetCollection(local, nullptr));
        EXPECT_TRUE(OCI_ElementIsNull(local));
        ASSERT_TRUE(OCI_ElementFree(local));
        ASSERT_TRUE(OCI_TypeInfoFree(typinf));
        ExecDML(OCI_TEXT("DROP TYPE TestElement_NullCollColl"));
        ExecDML(OCI_TEXT("DROP TYPE TestElement_NullNumColl"));
    }
    static void ElemNullSetString(OCI_Connection* conn)
    {
        ExecDML(OCI_TEXT("CREATE OR REPLACE TYPE TestElement_NullStrColl AS VARRAY(1) OF VARCHAR2(20)"));
        const auto typinf = OCI_TypeInfoGet(conn, OCI_TEXT("TestElement_NullStrColl"), OCI_TIF_TYPE);
        const auto local = OCI_ElementCreate(typinf);
        ASSERT_TRUE(OCI_ElementSetString(local, nullptr));
        EXPECT_TRUE(OCI_ElementIsNull(local));
        ASSERT_TRUE(OCI_ElementFree(local));
        ASSERT_TRUE(OCI_TypeInfoFree(typinf));
        ExecDML(OCI_TEXT("DROP TYPE TestElement_NullStrColl"));
    }
    static void ElemNullSetRaw(OCI_Connection* conn)
    {
        ExecDML(OCI_TEXT("CREATE OR REPLACE TYPE TestElement_NullRawColl AS VARRAY(1) OF RAW(10)"));
        const auto typinf = OCI_TypeInfoGet(conn, OCI_TEXT("TestElement_NullRawColl"), OCI_TIF_TYPE);
        const auto local = OCI_ElementCreate(typinf);
        ASSERT_TRUE(OCI_ElementSetRaw(local, nullptr, 0));
        EXPECT_TRUE(OCI_ElementIsNull(local));
        ASSERT_TRUE(OCI_ElementFree(local));
        ASSERT_TRUE(OCI_TypeInfoFree(typinf));
        ExecDML(OCI_TEXT("DROP TYPE TestElement_NullRawColl"));
    }
    static void ElemNullSetNumber(OCI_Connection* conn)
    {
        ExecDML(OCI_TEXT("CREATE OR REPLACE TYPE TestElement_NullNumColl AS VARRAY(1) OF NUMBER"));
        const auto typinf = OCI_TypeInfoGet(conn, OCI_TEXT("TestElement_NullNumColl"), OCI_TIF_TYPE);
        const auto local = OCI_ElementCreate(typinf);
        ASSERT_TRUE(OCI_ElementSetNumber(local, nullptr));
        EXPECT_TRUE(OCI_ElementIsNull(local));
        ASSERT_TRUE(OCI_ElementFree(local));
        ASSERT_TRUE(OCI_TypeInfoFree(typinf));
        ExecDML(OCI_TEXT("DROP TYPE TestElement_NullNumColl"));
    }
    static void ElemNullSetDate(OCI_Connection* conn)
    {
        ExecDML(OCI_TEXT("CREATE OR REPLACE TYPE TestElement_NullDateColl AS VARRAY(1) OF DATE"));
        const auto typinf = OCI_TypeInfoGet(conn, OCI_TEXT("TestElement_NullDateColl"), OCI_TIF_TYPE);
        const auto local = OCI_ElementCreate(typinf);
        ASSERT_TRUE(OCI_ElementSetDate(local, nullptr));
        EXPECT_TRUE(OCI_ElementIsNull(local));
        ASSERT_TRUE(OCI_ElementFree(local));
        ASSERT_TRUE(OCI_TypeInfoFree(typinf));
        ExecDML(OCI_TEXT("DROP TYPE TestElement_NullDateColl"));
    }
    static void ElemNullSetTimestamp(OCI_Connection* conn)
    {
        ExecDML(OCI_TEXT("CREATE OR REPLACE TYPE TestElement_NullTsColl AS VARRAY(1) OF TIMESTAMP"));
        const auto typinf = OCI_TypeInfoGet(conn, OCI_TEXT("TestElement_NullTsColl"), OCI_TIF_TYPE);
        const auto local = OCI_ElementCreate(typinf);
        ASSERT_TRUE(OCI_ElementSetTimestamp(local, nullptr));
        EXPECT_TRUE(OCI_ElementIsNull(local));
        ASSERT_TRUE(OCI_ElementFree(local));
        ASSERT_TRUE(OCI_TypeInfoFree(typinf));
        ExecDML(OCI_TEXT("DROP TYPE TestElement_NullTsColl"));
    }
    static void ElemNullSetInterval(OCI_Connection* conn)
    {
        ExecDML(OCI_TEXT("CREATE OR REPLACE TYPE TestElement_NullItvColl AS VARRAY(1) OF INTERVAL DAY TO SECOND"));
        const auto typinf = OCI_TypeInfoGet(conn, OCI_TEXT("TestElement_NullItvColl"), OCI_TIF_TYPE);
        const auto local = OCI_ElementCreate(typinf);
        ASSERT_TRUE(OCI_ElementSetInterval(local, nullptr));
        EXPECT_TRUE(OCI_ElementIsNull(local));
        ASSERT_TRUE(OCI_ElementFree(local));
        ASSERT_TRUE(OCI_TypeInfoFree(typinf));
        ExecDML(OCI_TEXT("DROP TYPE TestElement_NullItvColl"));
    }

    class TestElemNull : public ::testing::TestWithParam<ElemNullCase>
    {
    protected:
        OCI_Connection* conn = nullptr;

        void SetUp() override
        {
            conn = OCI_ConnectionCreate(GetEnvironment(nullptr), DBS, USR, PWD, OCI_SESSION_DEFAULT);
            ASSERT_NE(nullptr, conn);
        }

        void TearDown() override
        {
            if (conn) OCI_ConnectionFree(conn);
        }
    };

    TEST_P(TestElemNull, SetNullOnLocalElem_MarksElemNull)
    {
        GetParam().run(conn);
    }

    INSTANTIATE_TEST_CASE_P(ElemType, TestElemNull,
        ::testing::Values(
            ElemNullCase{ "Object",    ElemNullSetObject },
            ElemNullCase{ "Coll",      ElemNullSetColl },
            ElemNullCase{ "String",    ElemNullSetString },
            ElemNullCase{ "Raw",       ElemNullSetRaw },
            ElemNullCase{ "Number",    ElemNullSetNumber },
            ElemNullCase{ "Date",      ElemNullSetDate },
            ElemNullCase{ "Timestamp", ElemNullSetTimestamp },
            ElemNullCase{ "Interval",  ElemNullSetInterval }));

    TEST(TestElement, GetElem2OnNullObject_ReturnsFalse)
    {
        ExecDML(OCI_TEXT("CREATE OR REPLACE TYPE TestElement_ObjForNullT AS OBJECT(code int)"));
        ExecDML(OCI_TEXT("CREATE OR REPLACE TYPE TestElement_ObjForNullColl AS VARRAY(1) OF TestElement_ObjForNullT"));

        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, conn);

        const auto typinf = OCI_TypeInfoGet(conn, OCI_TEXT("TestElement_ObjForNullColl"), OCI_TIF_TYPE);
        ASSERT_NE(nullptr, typinf);

        const auto coll = OCI_CollectionCreate(typinf);
        ASSERT_NE(nullptr, coll);

        const auto elem = OCI_CollectionGetElementByIndex(coll, 0);
        ASSERT_EQ(nullptr, elem);
        ASSERT_TRUE(OCI_CollectionFree(coll));
        ASSERT_TRUE(OCI_TypeInfoFree(typinf));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

        ExecDML(OCI_TEXT("DROP TYPE TestElement_ObjForNullColl"));
        ExecDML(OCI_TEXT("DROP TYPE TestElement_ObjForNullT"));
    }

    class TestElementBool : public ::testing::Test
    {
    protected:

        static void SetUpTestCase()
        {
            ExecDML(OCI_TEXT("CREATE OR REPLACE TYPE TestElement_BoolColl AS VARRAY(2) OF BOOLEAN"));
        }

        static void TearDownTestCase()
        {
            ExecDML(OCI_TEXT("DROP TYPE TestElement_BoolColl"));
        }
    };

    TEST_F(TestElementBool, GetBooleanOnFetchedElem_ReturnsValue)
    {
        /* SQL BOOLEAN type is 23c-only — the DDL above/below fails on
           older servers and leaves the schema object missing */
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_SQL_BOOLEAN);

        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, conn);

        const auto stmt = OCI_StatementCreate(conn);
        ASSERT_NE(nullptr, stmt);

        if (OCI_StatementExecute(stmt, OCI_TEXT("SELECT TestElement_BoolColl(TRUE, FALSE) FROM DUAL")))
        {
            const auto rs = OCI_StatementGetResultset(stmt);
            ASSERT_NE(nullptr, rs);
            ASSERT_TRUE(OCI_ResultsetFetchNext(rs));

            const auto coll = OCI_ResultsetGetColl(rs, 0);
            ASSERT_NE(nullptr, coll);

            const auto elem = OCI_CollectionGetElementByIndex(coll, 0);
            ASSERT_NE(nullptr, elem);
            ASSERT_TRUE(OCI_ElementGetBoolean(elem));
        }

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(conn));
    }

    TEST_F(TestElementBool, SetBooleanOnLocalElem_RoundTrips)
    {
        /* SQL BOOLEAN type is 23c-only — the DDL above/below fails on
           older servers and leaves the schema object missing */
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_SQL_BOOLEAN);

        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, conn);

        const auto typinf = OCI_TypeInfoGet(conn, OCI_TEXT("TestElement_BoolColl"), OCI_TIF_TYPE);
        ASSERT_NE(nullptr, typinf);

        const auto local = OCI_ElementCreate(typinf);
        ASSERT_NE(nullptr, local);

        ASSERT_TRUE(OCI_ElementSetBoolean(local, TRUE));
        ASSERT_TRUE(OCI_ElementGetBoolean(local));

        ASSERT_TRUE(OCI_ElementFree(local));
        ASSERT_TRUE(OCI_TypeInfoFree(typinf));
        ASSERT_TRUE(OCI_ConnectionFree(conn));
    }

    TEST(TestElement, GetIntOnTextElement_ConvertsToInt)
    {
        /* text element read as a number goes through the string conversion arm */

        ExecDML(OCI_TEXT("CREATE OR REPLACE TYPE TestElement_TextColl AS VARRAY(2) OF VARCHAR2(30)"));

        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, conn);

        const auto typinf = OCI_TypeInfoGet(conn, OCI_TEXT("TestElement_TextColl"), OCI_TIF_TYPE);
        ASSERT_NE(nullptr, typinf);

        const auto elem = OCI_ElementCreate(typinf);
        ASSERT_NE(nullptr, elem);

        ASSERT_TRUE(OCI_ElementSetString(elem, OCI_TEXT("123")));
        ASSERT_EQ(123, OCI_ElementGetInt32(elem));

        ASSERT_TRUE(OCI_ElementFree(elem));
        ASSERT_TRUE(OCI_TypeInfoFree(typinf));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

        ExecDML(OCI_TEXT("DROP TYPE TestElement_TextColl"));
    }

    TEST(TestElement, GetIntOnIncompatibleElement_ReturnsDefault)
    {
        /* a non numeric / non text element read as a number throws TypeNotCompatible */

        ExecDML(OCI_TEXT("CREATE OR REPLACE TYPE TestElement_DateColl AS VARRAY(2) OF DATE"));

        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, conn);

        const auto typinf = OCI_TypeInfoGet(conn, OCI_TEXT("TestElement_DateColl"), OCI_TIF_TYPE);
        ASSERT_NE(nullptr, typinf);

        const auto elem = OCI_ElementCreate(typinf);
        ASSERT_NE(nullptr, elem);

        const auto dt = OCI_DateCreate(env);
        ASSERT_NE(nullptr, dt);
        ASSERT_TRUE(OCI_DateSysDate(dt));
        ASSERT_TRUE(OCI_ElementSetDate(elem, dt));

        ASSERT_EQ(0, OCI_ElementGetInt32(elem));
        ASSERT_NE(nullptr, OCI_GetLastError());

        ASSERT_TRUE(OCI_DateFree(dt));
        ASSERT_TRUE(OCI_ElementFree(elem));
        ASSERT_TRUE(OCI_TypeInfoFree(typinf));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

        ExecDML(OCI_TEXT("DROP TYPE TestElement_DateColl"));
    }

    class TestElementNullArgs : public ::testing::TestWithParam<NullArgCase> {};

    TEST_P(TestElementNullArgs, CalledWithNullHandle_ReturnsFailure)
    {
        RunNullArgCase(GetParam());
    }

    INSTANTIATE_TEST_CASE_P(NullArgs, TestElementNullArgs,
        ::testing::ValuesIn(NullArgCases
        {
            { "ElemCreate", [] { return nullptr == OCI_ElementCreate(nullptr); } },
            { "ElemFree", [] { return !OCI_ElementFree(nullptr); } },
            { "ElemGetBigInt", [] { return 0 == OCI_ElementGetInt64(nullptr); } },
            { "ElemGetBoolean", [] { return !OCI_ElementGetBoolean(nullptr); } },
            { "ElemGetColl", [] { return nullptr == OCI_ElementGetCollection(nullptr); } },
            { "ElemGetDate", [] { return nullptr == OCI_ElementGetDate(nullptr); } },
            { "ElemGetDouble", [] { return 0.0 == OCI_ElementGetDouble(nullptr); } },
            { "ElemGetFile", [] { return nullptr == OCI_ElementGetFile(nullptr); } },
            { "ElemGetFloat", [] { return 0.0f == OCI_ElementGetFloat(nullptr); } },
            { "ElemGetInt", [] { return 0 == OCI_ElementGetInt32(nullptr); } },
            { "ElemGetInterval", [] { return nullptr == OCI_ElementGetInterval(nullptr); } },
            { "ElemGetLob", [] { return nullptr == OCI_ElementGetLob(nullptr); } },
            { "ElemGetNumber", [] { return nullptr == OCI_ElementGetNumber(nullptr); } },
            { "ElemGetObject", [] { return nullptr == OCI_ElementGetObject(nullptr); } },
            { "ElemGetRaw", [] { return 0 == OCI_ElementGetRaw(nullptr, NullArgBuffer(), 1); } },
            { "ElemGetRawSize", [] { return 0 == OCI_ElementGetRawSize(nullptr); } },
            { "ElemGetRef", [] { return nullptr == OCI_ElementGetReference(nullptr); } },
            { "ElemGetShort", [] { return 0 == OCI_ElementGetInt16(nullptr); } },
            { "ElemGetString", [] { return nullptr == OCI_ElementGetString(nullptr); } },
            { "ElemGetTimestamp", [] { return nullptr == OCI_ElementGetTimestamp(nullptr); } },
            { "ElemGetUnsignedBigInt", [] { return 0 == OCI_ElementGetUInt64(nullptr); } },
            { "ElemGetUnsignedInt", [] { return 0 == OCI_ElementGetUInt32(nullptr); } },
            { "ElemGetUnsignedShort", [] { return 0 == OCI_ElementGetUInt16(nullptr); } },
            { "ElemIsNull", [] { return !OCI_ElementIsNull(nullptr); } },
            { "ElemSetBigInt", [] { return !OCI_ElementSetInt64(nullptr, 1); } },
            { "ElemSetBoolean", [] { return !OCI_ElementSetBoolean(nullptr, FALSE); } },
            { "ElemSetColl", [] { return !OCI_ElementSetCollection(nullptr, nullptr); } },
            { "ElemSetDate", [] { return !OCI_ElementSetDate(nullptr, nullptr); } },
            { "ElemSetDouble", [] { return !OCI_ElementSetDouble(nullptr, 1); } },
            { "ElemSetFile", [] { return !OCI_ElementSetFile(nullptr, nullptr); } },
            { "ElemSetFloat", [] { return !OCI_ElementSetFloat(nullptr, 1); } },
            { "ElemSetInt", [] { return !OCI_ElementSetInt32(nullptr, 1); } },
            { "ElemSetInterval", [] { return !OCI_ElementSetInterval(nullptr, nullptr); } },
            { "ElemSetLob", [] { return !OCI_ElementSetLob(nullptr, nullptr); } },
            { "ElemSetNull", [] { return !OCI_ElementSetNull(nullptr); } },
            { "ElemSetNumber", [] { return !OCI_ElementSetNumber(nullptr, nullptr); } },
            { "ElemSetObject", [] { return !OCI_ElementSetObject(nullptr, nullptr); } },
            { "ElemSetRaw", [] { return !OCI_ElementSetRaw(nullptr, NullArgBuffer(), 1); } },
            { "ElemSetRef", [] { return !OCI_ElementSetReference(nullptr, nullptr); } },
            { "ElemSetShort", [] { return !OCI_ElementSetInt16(nullptr, 1); } },
            { "ElemSetString", [] { return !OCI_ElementSetString(nullptr, OCI_TEXT("x")); } },
            { "ElemSetTimestamp", [] { return !OCI_ElementSetTimestamp(nullptr, nullptr); } },
            { "ElemSetUnsignedBigInt", [] { return !OCI_ElementSetUInt64(nullptr, 1); } },
            { "ElemSetUnsignedInt", [] { return !OCI_ElementSetUInt32(nullptr, 1); } },
            { "ElemSetUnsignedShort", [] { return !OCI_ElementSetUInt16(nullptr, 1); } },
        }));

}
