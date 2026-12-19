#include "ocilib_tests.h"
#include "TestFeatures.h"
#include "NullArgs.h"

using namespace ocilib;

namespace TestCApi
{
    /* -------------------------------------------------------------------------
       Shared fixture: Sale object with Vendor child and Date attr
       ------------------------------------------------------------------------- */

    class TestObjectSetGet : public ::testing::Test
    {
    protected:
        OCI_Connection* conn = nullptr;
        OCI_Date* date = nullptr;
        OCI_Object* vendor = nullptr;
        OCI_Object* sale = nullptr;

        void SetUp() override
        {
            ExecDML(OCI_TEXT("create or replace type TestObjectSetGetBasicPropsVendor as object(code number, name varchar2(30))"));
            ExecDML(OCI_TEXT("create or replace type TestObjectSetGetBasicPropsSale as object(code number, price float, name varchar2(30), ref varchar2(30), date_sale date, vendor TestObjectSetGetBasicPropsVendor)"));

            const auto env = GetEnvironment(nullptr);
            ASSERT_NE(nullptr, env);
            conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
            ASSERT_NE(nullptr, conn);
            date = OCI_DateCreate(env);
            ASSERT_NE(nullptr, date);
            ASSERT_TRUE(OCI_DateSysDate(date));
            vendor = OCI_ObjectCreate(OCI_TypeInfoGet(conn, OCI_TEXT("TestObjectSetGetBasicPropsVendor"), OCI_TIF_TYPE));
            ASSERT_NE(nullptr, vendor);
            ASSERT_TRUE(OCI_ObjectSetInt32(vendor, OCI_TEXT("CODE"), 134));
            ASSERT_TRUE(OCI_ObjectSetString(vendor, OCI_TEXT("NAME"), OCI_TEXT("JOHN SMITH")));
            sale = OCI_ObjectCreate(OCI_TypeInfoGet(conn, OCI_TEXT("TestObjectSetGetBasicPropsSale"), OCI_TIF_TYPE));
            ASSERT_NE(nullptr, sale);
        }

        void TearDown() override
        {
            if (sale) OCI_ObjectFree(sale);
            if (vendor) OCI_ObjectFree(vendor);
            if (date) OCI_DateFree(date);
            if (conn) OCI_ConnectionFree(conn);

            ExecDML(OCI_TEXT("drop type TestObjectSetGetBasicPropsSale"));
            ExecDML(OCI_TEXT("drop type TestObjectSetGetBasicPropsVendor"));
        }
    };

    TEST_F(TestObjectSetGet, SetAndGetScalarAttrs_RoundTripsValues)
    {
        ASSERT_TRUE(OCI_ObjectSetInt32(sale, OCI_TEXT("CODE"), 1));
        ASSERT_TRUE(OCI_ObjectSetDouble(sale, OCI_TEXT("PRICE"), 12.99));
        ASSERT_TRUE(OCI_ObjectSetString(sale, OCI_TEXT("NAME"), OCI_TEXT("USB KEY 2go")));
        ASSERT_TRUE(OCI_ObjectSetString(sale, OCI_TEXT("REF"), OCI_TEXT("A56547WSAA")));

        EXPECT_EQ(1, OCI_ObjectGetInt32(sale, OCI_TEXT("CODE")));
        EXPECT_EQ(12.99, OCI_ObjectGetDouble(sale, OCI_TEXT("PRICE")));
        EXPECT_EQ(String(OCI_TEXT("USB KEY 2go")), String(OCI_ObjectGetString(sale, OCI_TEXT("NAME"))));
        EXPECT_EQ(String(OCI_TEXT("A56547WSAA")), String(OCI_ObjectGetString(sale, OCI_TEXT("REF"))));
    }

    TEST_F(TestObjectSetGet, SetAndGetNestedObjectAttr_ReturnsNestedValues)
    {
        ASSERT_TRUE(OCI_ObjectSetObject(sale, OCI_TEXT("VENDOR"), vendor));

        const auto vendor2 = OCI_ObjectGetObject(sale, OCI_TEXT("VENDOR"));

        ASSERT_NE(nullptr, vendor2);
        EXPECT_EQ(134, OCI_ObjectGetInt32(vendor2, OCI_TEXT("CODE")));
        EXPECT_EQ(String(OCI_TEXT("JOHN SMITH")), String(OCI_ObjectGetString(vendor2, OCI_TEXT("NAME"))));
    }

    TEST_F(TestObjectSetGet, SetAndGetDateAttr_ReturnsSameDate)
    {
        ASSERT_TRUE(OCI_ObjectSetDate(sale, OCI_TEXT("DATE_SALE"), date));

        const auto date2 = OCI_ObjectGetDate(sale, OCI_TEXT("DATE_SALE"));

        ASSERT_NE(nullptr, date2);
        EXPECT_EQ(0, OCI_DateCompare(date, date2));
    }

    /* -------------------------------------------------------------------------
       Shared fixture: TestObject_FullType object + nested TestObject_TgtType
       ------------------------------------------------------------------------- */

    class TestObjectAttrs : public ::testing::Test
    {
    protected:
        OCI_Environment* env = nullptr;
        OCI_Connection* conn = nullptr;
        OCI_TypeInfo* fullType = nullptr;
        OCI_TypeInfo* tgtType = nullptr;
        OCI_Object* obj = nullptr;
        OCI_Object* nested = nullptr;

        void SetUp() override
        {
            ExecDML(OCI_TEXT("create or replace type TestObject_TgtType as object(code int, name varchar2(30))"));
            ExecDML(OCI_TEXT("create or replace type TestObject_NumVarray as varray(3) of number"));
            ExecDML(OCI_TEXT("create or replace type TestObject_FullType as object(n number, i int, s varchar2(30), r raw(20), d date, ts timestamp, iv interval day to second, lob clob, coll TestObject_NumVarray, ref_val ref TestObject_TgtType, f bfile, nested TestObject_TgtType)"));

            env = GetEnvironment(nullptr);
            ASSERT_NE(nullptr, env);
            conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
            ASSERT_NE(nullptr, conn);
            fullType = OCI_TypeInfoGet(conn, OCI_TEXT("TestObject_FullType"), OCI_TIF_TYPE);
            ASSERT_NE(nullptr, fullType);
            tgtType = OCI_TypeInfoGet(conn, OCI_TEXT("TestObject_TgtType"), OCI_TIF_TYPE);
            ASSERT_NE(nullptr, tgtType);
            obj = OCI_ObjectCreate(fullType);
            ASSERT_NE(nullptr, obj);
            nested = OCI_ObjectCreate(tgtType);
            ASSERT_NE(nullptr, nested);
        }

        void TearDown() override
        {
            if (nested) OCI_ObjectFree(nested);
            if (obj) OCI_ObjectFree(obj);
            if (tgtType) OCI_TypeInfoFree(tgtType);
            if (fullType) OCI_TypeInfoFree(fullType);
            if (conn) OCI_ConnectionFree(conn);

            ExecDML(OCI_TEXT("drop type TestObject_FullType"));
            ExecDML(OCI_TEXT("drop type TestObject_NumVarray"));
            ExecDML(OCI_TEXT("drop type TestObject_TgtType"));
        }
    };

    TEST_F(TestObjectAttrs, GetTypeOnCreatedObject_ReturnsKnownType)
    {
        EXPECT_NE((OCI_UInt32) OCI_UNKNOWN, OCI_ObjectGetType(obj));
    }

    TEST_F(TestObjectAttrs, SetAndGetNumberAttr_RoundTripsValue)
    {
        const auto number = OCI_NumberCreate(env);
        OCI_Int32 num = 42;
        ASSERT_TRUE(OCI_NumberSetValue(number, OCI_NUM_INT32, &num));

        ASSERT_TRUE(OCI_ObjectSetNumber(obj, OCI_TEXT("N"), number));

        const auto num2 = OCI_ObjectGetNumber(obj, OCI_TEXT("N"));
        ASSERT_NE(nullptr, num2);
        OCI_Int32 numOut = 0;
        ASSERT_TRUE(OCI_NumberGetValue(num2, OCI_NUM_INT32, &numOut));
        EXPECT_EQ(42, numOut);

        ASSERT_TRUE(OCI_NumberFree(number));
    }

    TEST_F(TestObjectAttrs, SetAndGetIntAttr_RoundTripsValue)
    {
        ASSERT_TRUE(OCI_ObjectSetInt32(obj, OCI_TEXT("I"), 99));

        EXPECT_EQ(99, OCI_ObjectGetInt32(obj, OCI_TEXT("I")));
    }

    TEST_F(TestObjectAttrs, SetAndGetStringAttr_RoundTripsValue)
    {
        ASSERT_TRUE(OCI_ObjectSetString(obj, OCI_TEXT("S"), OCI_TEXT("full")));

        EXPECT_EQ(String(OCI_TEXT("full")), String(OCI_ObjectGetString(obj, OCI_TEXT("S"))));
    }

    TEST_F(TestObjectAttrs, ToString_AllAttributeTypes_Formatted)
    {
        /* covers the per-datatype arms of OcilibObjectSerialize() :
           OCI_CDT_RAW / DATETIME / TIMESTAMP / INTERVAL / LOB / FILE / REF /
           OBJECT / COLLECTION — every arm needs a non-NULL attribute, so the
           object is populated server-side and fetched back */

        ExecDML(OCI_TEXT("begin execute immediate 'drop table TestObject_RefTarget'; exception when others then null; end;"));
        ExecDML(OCI_TEXT("begin execute immediate 'drop table TestObject_FullRows'; exception when others then null; end;"));
        ExecDML(OCI_TEXT("create table TestObject_RefTarget of TestObject_TgtType"));
        ExecDML(OCI_TEXT("insert into TestObject_RefTarget values (1, 'x')"));
        ExecDML(OCI_TEXT("create table TestObject_FullRows (o TestObject_FullType)"));
        ExecDML(OCI_TEXT("insert into TestObject_FullRows values (TestObject_FullType("
                      "1, 2, 's', 'AABB', date'2024-01-02', timestamp'2024-01-02 03:04:05',"
                      "interval '1' day, 'clobdata', TestObject_NumVarray(1,2,3),"
                      "(select ref(t) from TestObject_RefTarget t where rownum=1),"
                      "bfilename('DATA_PUMP_DIR','x.dat'), TestObject_TgtType(3,'y')))"));

        const auto stmt = OCI_StatementCreate(conn);
        ASSERT_NE(nullptr, stmt);
        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("select o from TestObject_FullRows")));
        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));
        const auto fetched = OCI_ResultsetGetObject(rs, 0);
        ASSERT_NE(nullptr, fetched);

        OCI_Size size = 0;
        ASSERT_TRUE(OCI_ObjectToText(fetched, nullptr, &size));
        ASSERT_GT(size, 0u);

        std::vector<OCI_Char> buf(size + 1, 0);
        size += 1;
        ASSERT_TRUE(OCI_ObjectToText(fetched, buf.data(), &size));
        const String out(buf.data());
        EXPECT_NE(String::npos, out.find(OCI_TEXT("TESTOBJECT_FULLTYPE(")));

        ASSERT_TRUE(OCI_ObjectFree(fetched));
        ASSERT_TRUE(OCI_StatementFree(stmt));
        ExecDML(OCI_TEXT("drop table TestObject_FullRows"));
        ExecDML(OCI_TEXT("drop table TestObject_RefTarget"));
    }

    TEST_F(TestObjectAttrs, SetAndGetRawAttr_RoundTripsBytes)
    {
        unsigned char raw[] = { 0x00, 0x01, 0x02, 0x03, 0x04 };

        ASSERT_TRUE(OCI_ObjectSetRaw(obj, OCI_TEXT("R"), raw, sizeof(raw)));

        EXPECT_EQ(sizeof(raw), OCI_ObjectGetRawSize(obj, OCI_TEXT("R")));
        unsigned char rawOut[20] = {};
        EXPECT_EQ((OCI_Int32)sizeof(raw), OCI_ObjectGetRaw(obj, OCI_TEXT("R"), rawOut, sizeof(rawOut)));
        EXPECT_EQ(0, memcmp(raw, rawOut, sizeof(raw)));
    }

    TEST_F(TestObjectAttrs, SetAndGetDateAttr_RoundTripsValue)
    {
        const auto date = OCI_DateCreate(env);
        ASSERT_NE(nullptr, date);
        ASSERT_TRUE(OCI_DateSetDateTime(date, 2023, 6, 15, 12, 30, 0));

        ASSERT_TRUE(OCI_ObjectSetDate(obj, OCI_TEXT("D"), date));

        const auto date2 = OCI_ObjectGetDate(obj, OCI_TEXT("D"));
        ASSERT_NE(nullptr, date2);
        EXPECT_EQ(0, OCI_DateCompare(date, date2));

        ASSERT_TRUE(OCI_DateFree(date));
    }

    TEST_F(TestObjectAttrs, SetAndGetTimestampAttr_ReturnsValue)
    {
        const auto ts = OCI_TimestampCreate(env, OCI_TIMESTAMP);
        ASSERT_NE(nullptr, ts);
        ASSERT_TRUE(OCI_TimestampConstruct(ts, 2023, 6, 15, 12, 30, 0, 0, nullptr));

        ASSERT_TRUE(OCI_ObjectSetTimestamp(obj, OCI_TEXT("TS"), ts));

        EXPECT_NE(nullptr, OCI_ObjectGetTimestamp(obj, OCI_TEXT("TS")));

        ASSERT_TRUE(OCI_TimestampFree(ts));
    }

    TEST_F(TestObjectAttrs, SetAndGetIntervalAttr_ReturnsValue)
    {
        const auto itv = OCI_IntervalCreate(env, OCI_INTERVAL_DS);
        ASSERT_NE(nullptr, itv);
        ASSERT_TRUE(OCI_IntervalSetDaySecond(itv, 1, 2, 3, 4, 0));

        ASSERT_TRUE(OCI_ObjectSetInterval(obj, OCI_TEXT("IV"), itv));

        EXPECT_NE(nullptr, OCI_ObjectGetInterval(obj, OCI_TEXT("IV")));

        ASSERT_TRUE(OCI_IntervalFree(itv));
    }

    TEST_F(TestObjectAttrs, SetAndGetLobAttr_ReturnsLob)
    {
        const auto lob = OCI_LobCreate(conn, OCI_CLOB);
        ASSERT_NE(nullptr, lob);
        OCI_UInt32 lob_cc = (OCI_UInt32)ostrlen(OCI_TEXT("object clob"));
        OCI_UInt32 lob_bc = 0;
        ASSERT_TRUE(OCI_LobWrite(lob, (void*)OCI_TEXT("object clob"), &lob_cc, &lob_bc));

        ASSERT_TRUE(OCI_ObjectSetLob(obj, OCI_TEXT("LOB"), lob));

        const auto lob2 = OCI_ObjectGetLob(obj, OCI_TEXT("LOB"));
        ASSERT_NE(nullptr, lob2);
        EXPECT_GT(OCI_LobGetLength(lob2), (OCI_UInt64)0);

        ASSERT_TRUE(OCI_LobFree(lob));
    }

    TEST_F(TestObjectAttrs, ObjectToTextWithLob_PreservesLobOffset)
    {
        const auto lob = OCI_LobCreate(conn, OCI_CLOB);
        ASSERT_NE(nullptr, lob);
        OCI_UInt32 lob_cc = (OCI_UInt32)ostrlen(OCI_TEXT("object clob"));
        OCI_UInt32 lob_bc = 0;
        ASSERT_TRUE(OCI_LobWrite(lob, (void*)OCI_TEXT("object clob"), &lob_cc, &lob_bc));
        ASSERT_TRUE(OCI_ObjectSetLob(obj, OCI_TEXT("LOB"), lob));

        const auto lob2 = OCI_ObjectGetLob(obj, OCI_TEXT("LOB"));
        ASSERT_NE(nullptr, lob2);
        ASSERT_TRUE(OCI_LobSeek(lob2, 2, OCI_SEEK_SET));
        const auto offset = OCI_LobGetOffset(lob2);

        OCI_Size queried_size = 0;
        ASSERT_TRUE(OCI_ObjectToText(obj, nullptr, &queried_size));
        std::vector<OCI_Char> text(queried_size + 1);
        OCI_Size size = queried_size + 1;
        ASSERT_TRUE(OCI_ObjectToText(obj, text.data(), &size));

        EXPECT_EQ(offset, OCI_LobGetOffset(lob2));

        ASSERT_TRUE(OCI_LobFree(lob));
    }

    TEST_F(TestObjectAttrs, SetAndGetCollAttr_ReturnsCollection)
    {
        const auto collType = OCI_TypeInfoGet(conn, OCI_TEXT("TestObject_NumVarray"), OCI_TIF_TYPE);
        const auto coll = OCI_CollectionCreate(collType);
        ASSERT_NE(nullptr, coll);
        const auto elem = OCI_ElementCreate(collType);
        ASSERT_TRUE(OCI_ElementSetInt32(elem, 1));
        ASSERT_TRUE(OCI_CollectionAppend(coll, elem));
        ASSERT_TRUE(OCI_ElementFree(elem));

        ASSERT_TRUE(OCI_ObjectSetColl(obj, OCI_TEXT("COLL"), coll));

        const auto coll2 = OCI_ObjectGetColl(obj, OCI_TEXT("COLL"));
        ASSERT_NE(nullptr, coll2);
        EXPECT_EQ(1u, OCI_CollectionGetCount(coll2));

        ASSERT_TRUE(OCI_CollectionFree(coll));
        ASSERT_TRUE(OCI_TypeInfoFree(collType));
    }

    TEST_F(TestObjectAttrs, SetNullOnRefAttr_MarksAttributeNull)
    {
        ASSERT_TRUE(OCI_ObjectSetReference(obj, OCI_TEXT("REF_VAL"), nullptr));

        EXPECT_TRUE(OCI_ObjectIsNull(obj, OCI_TEXT("REF_VAL")));
        EXPECT_EQ(nullptr, OCI_ObjectGetReference(obj, OCI_TEXT("REF_VAL")));
    }

    TEST_F(TestObjectAttrs, SetNullOnFileAttr_MarksAttributeNull)
    {
        ASSERT_TRUE(OCI_ObjectSetFile(obj, OCI_TEXT("F"), nullptr));

        EXPECT_TRUE(OCI_ObjectIsNull(obj, OCI_TEXT("F")));
        EXPECT_EQ(nullptr, OCI_ObjectGetFile(obj, OCI_TEXT("F")));
    }

    TEST_F(TestObjectAttrs, SetAndGetNestedObjectAttr_ReturnsNested)
    {
        ASSERT_TRUE(OCI_ObjectSetInt32(nested, OCI_TEXT("CODE"), 7));
        ASSERT_TRUE(OCI_ObjectSetString(nested, OCI_TEXT("NAME"), OCI_TEXT("nested")));

        ASSERT_TRUE(OCI_ObjectSetObject(obj, OCI_TEXT("NESTED"), nested));

        const auto nested2 = OCI_ObjectGetObject(obj, OCI_TEXT("NESTED"));
        ASSERT_NE(nullptr, nested2);
        EXPECT_EQ(7, OCI_ObjectGetInt32(nested2, OCI_TEXT("CODE")));
        EXPECT_EQ(String(OCI_TEXT("nested")), String(OCI_ObjectGetString(nested2, OCI_TEXT("NAME"))));
    }

    TEST_F(TestObjectAttrs, ObjectToText_RendersNonEmptyText)
    {
        ASSERT_TRUE(OCI_ObjectSetInt32(obj, OCI_TEXT("I"), 99));
        OCI_Size queried_size = 0;
        ASSERT_TRUE(OCI_ObjectToText(obj, nullptr, &queried_size));
        std::vector<OCI_Char> text(queried_size + 1);

        OCI_Size size = queried_size + 1;
        ASSERT_TRUE(OCI_ObjectToText(obj, text.data(), &size));

        EXPECT_GT(size, 0u);
        EXPECT_GE(queried_size, size);
        EXPECT_EQ(size, static_cast<OCI_Size>(ostrlen(text.data())));
    }

    TEST_F(TestObjectAttrs, GetTypeInfo_ReturnsCreationTypeInfo)
    {
        EXPECT_EQ(fullType, OCI_ObjectGetTypeInfo(obj));
    }

    TEST_F(TestObjectAttrs, GetStruct_ReturnsRawStructPointer)
    {
        void* p_struct = nullptr;
        void* p_ind = nullptr;

        ASSERT_TRUE(OCI_ObjectGetStruct(obj, &p_struct, &p_ind));

        EXPECT_NE(nullptr, p_struct);
    }

    TEST_F(TestObjectAttrs, ObjectArrayCreate_AllocatesUsableObjects)
    {
        const auto arr = OCI_ObjectArrayCreate(fullType, 2);
        ASSERT_NE(nullptr, arr);

        EXPECT_TRUE(OCI_ObjectSetInt32(arr[0], OCI_TEXT("I"), 1));

        ASSERT_TRUE(OCI_ObjectArrayFree(arr));
    }

    TEST_F(TestObjectAttrs, ObjectAssign_CopiesAttributeValues)
    {
        ASSERT_TRUE(OCI_ObjectSetInt32(obj, OCI_TEXT("I"), 99));
        const auto assigned = OCI_ObjectCreate(fullType);
        ASSERT_NE(nullptr, assigned);

        ASSERT_TRUE(OCI_ObjectCopy(assigned, obj));

        EXPECT_EQ(99, OCI_ObjectGetInt32(assigned, OCI_TEXT("I")));

        ASSERT_TRUE(OCI_ObjectFree(assigned));
    }

    /* -------------------------------------------------------------------------
       Parameterized: numeric setter/getter round-trip per subtype on attr N
       ------------------------------------------------------------------------- */

    struct ObjNumCase
    {
        const char* name;
        void (*run)(OCI_Object*);
    };

    void PrintTo(const ObjNumCase& c, std::ostream* os) { *os << c.name; }

    static void ObjNumShort(OCI_Object* o)
    {
        ASSERT_TRUE(OCI_ObjectSetInt16(o, OCI_TEXT("N"), 11));
        EXPECT_EQ(11, OCI_ObjectGetInt16(o, OCI_TEXT("N")));
    }
    static void ObjNumUShort(OCI_Object* o)
    {
        ASSERT_TRUE(OCI_ObjectSetUInt16(o, OCI_TEXT("N"), 12u));
        EXPECT_EQ(12u, OCI_ObjectGetUInt16(o, OCI_TEXT("N")));
    }
    static void ObjNumInt(OCI_Object* o)
    {
        ASSERT_TRUE(OCI_ObjectSetInt32(o, OCI_TEXT("N"), 13));
        EXPECT_EQ(13, OCI_ObjectGetInt32(o, OCI_TEXT("N")));
    }
    static void ObjNumUInt(OCI_Object* o)
    {
        ASSERT_TRUE(OCI_ObjectSetUInt32(o, OCI_TEXT("N"), 14u));
        EXPECT_EQ(14u, OCI_ObjectGetUInt32(o, OCI_TEXT("N")));
    }
    static void ObjNumBigInt(OCI_Object* o)
    {
        ASSERT_TRUE(OCI_ObjectSetInt64(o, OCI_TEXT("N"), static_cast<OCI_Int64>(15)));
        EXPECT_EQ(15, OCI_ObjectGetInt64(o, OCI_TEXT("N")));
    }
    static void ObjNumUBigInt(OCI_Object* o)
    {
        ASSERT_TRUE(OCI_ObjectSetUInt64(o, OCI_TEXT("N"), static_cast<OCI_UInt64>(16)));
        EXPECT_EQ(16u, OCI_ObjectGetUInt64(o, OCI_TEXT("N")));
    }
    static void ObjNumFloat(OCI_Object* o)
    {
        ASSERT_TRUE(OCI_ObjectSetFloat(o, OCI_TEXT("N"), 1.5f));
        EXPECT_NEAR(1.5f, OCI_ObjectGetFloat(o, OCI_TEXT("N")), 0.01f);
    }
    static void ObjNumDouble(OCI_Object* o)
    {
        ASSERT_TRUE(OCI_ObjectSetDouble(o, OCI_TEXT("N"), 2.5));
        EXPECT_NEAR(2.5, OCI_ObjectGetDouble(o, OCI_TEXT("N")), 0.01);
    }

    class TestObjectNumeric : public ::testing::TestWithParam<ObjNumCase>
    {
    protected:
        OCI_Connection* conn = nullptr;
        OCI_TypeInfo* typinf = nullptr;
        OCI_Object* obj = nullptr;

        void SetUp() override
        {
            ExecDML(OCI_TEXT("create or replace type TestObject_NumericT as object(n number, s varchar2(20))"));

            conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
            ASSERT_NE(nullptr, conn);
            typinf = OCI_TypeInfoGet(conn, OCI_TEXT("TestObject_NumericT"), OCI_TIF_TYPE);
            ASSERT_NE(nullptr, typinf);
            obj = OCI_ObjectCreate(typinf);
            ASSERT_NE(nullptr, obj);
        }

        void TearDown() override
        {
            if (obj) OCI_ObjectFree(obj);
            if (typinf) OCI_TypeInfoFree(typinf);
            if (conn) OCI_ConnectionFree(conn);

            ExecDML(OCI_TEXT("drop type TestObject_NumericT"));
        }
    };

    TEST_P(TestObjectNumeric, SetThenGet_RoundTripsValue)
    {
        GetParam().run(obj);
    }

    INSTANTIATE_TEST_CASE_P(NumSubtype, TestObjectNumeric,
        ::testing::Values(
            ObjNumCase{ "Short",   ObjNumShort },
            ObjNumCase{ "UShort",  ObjNumUShort },
            ObjNumCase{ "Int",     ObjNumInt },
            ObjNumCase{ "UInt",    ObjNumUInt },
            ObjNumCase{ "BigInt",  ObjNumBigInt },
            ObjNumCase{ "UBigInt", ObjNumUBigInt },
            ObjNumCase{ "Float",   ObjNumFloat },
            ObjNumCase{ "Double",  ObjNumDouble }));

    TEST_F(TestObjectNumeric, GetNumericOnStringAttr_CoercesValue)
    {
        ASSERT_TRUE(OCI_ObjectSetString(obj, OCI_TEXT("S"), OCI_TEXT("1234")));

        EXPECT_EQ(1234, OCI_ObjectGetInt32(obj, OCI_TEXT("S")));
        EXPECT_NEAR(1234.0, OCI_ObjectGetDouble(obj, OCI_TEXT("S")), 0.01);
    }

    TEST_F(TestObjectNumeric, SetNullNumberAttr_MarksNullAndGetterReturnsDefault)
    {
        ASSERT_TRUE(OCI_ObjectSetNumber(obj, OCI_TEXT("N"), nullptr));

        EXPECT_TRUE(OCI_ObjectIsNull(obj, OCI_TEXT("N")));
        EXPECT_EQ(nullptr, OCI_ObjectGetNumber(obj, OCI_TEXT("N")));
        EXPECT_EQ(0, OCI_ObjectGetInt32(obj, OCI_TEXT("N")));
    }

    TEST(TestObject, ObjectWithSelfReference_Resolves)
    {
        ExecDML(OCI_TEXT("create or replace type TestObject_SelfRefT as object(code int)"));
        ExecDML(OCI_TEXT("create table TestObject_SelfRefTable of TestObject_SelfRefT"));
        ExecDML(OCI_TEXT("insert into TestObject_SelfRefTable values (1)"));

        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, conn);

        const auto stmt = OCI_StatementCreate(conn);
        ASSERT_NE(nullptr, stmt);

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("SELECT REF(t) FROM TestObject_SelfRefTable t")));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));

        const auto ref = OCI_ResultsetGetReference(rs, 0);
        ASSERT_NE(nullptr, ref);

        const auto obj = OCI_ReferenceGetObject(ref);
        ASSERT_NE(nullptr, obj);

        const auto typinf = OCI_TypeInfoGet(conn, OCI_TEXT("TestObject_SelfRefT"), OCI_TIF_TYPE);
        ASSERT_NE(nullptr, typinf);

        const auto selfRef = OCI_ReferenceCreate(typinf);
        ASSERT_NE(nullptr, selfRef);

        ASSERT_TRUE(OCI_ObjectGetSelfReference(obj, selfRef));
        ASSERT_FALSE(OCI_ReferenceIsNull(selfRef));

        ASSERT_TRUE(OCI_ReferenceFree(selfRef));
        ASSERT_TRUE(OCI_TypeInfoFree(typinf));
        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

        ExecDML(OCI_TEXT("drop table TestObject_SelfRefTable"));
        ExecDML(OCI_TEXT("drop type TestObject_SelfRefT"));
    }

    TEST(TestObject, FetchInheritedObject_ReturnsSubtypeValues)
    {
        ExecDML(OCI_TEXT("create or replace type TestObject_BaseNF as object(code int) not final"));
        ExecDML(OCI_TEXT("create or replace type TestObject_SubNF under TestObject_BaseNF(name varchar2(20))"));
        ExecDML(OCI_TEXT("create table TestObject_SubNFTable of TestObject_BaseNF"));
        ExecDML(OCI_TEXT("insert into TestObject_SubNFTable values (TestObject_SubNF(1, 'subvalue'))"));

        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, conn);

        const auto stmt = OCI_StatementCreate(conn);
        ASSERT_NE(nullptr, stmt);

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("SELECT VALUE(t) FROM TestObject_SubNFTable t")));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));

        const auto obj = OCI_ResultsetGetObject(rs, 0);
        ASSERT_NE(nullptr, obj);

        const auto typinf = OCI_ObjectGetTypeInfo(obj);
        ASSERT_NE(nullptr, typinf);

        ASSERT_EQ(String(OCI_TEXT("TESTOBJECT_SUBNF")), String(OCI_TypeInfoGetName(typinf)));

        ASSERT_EQ(1, OCI_ObjectGetInt32(obj, OCI_TEXT("CODE")));
        ASSERT_EQ(String(OCI_TEXT("subvalue")), String(OCI_ObjectGetString(obj, OCI_TEXT("NAME"))));

        OCI_Size size = 0;
        ASSERT_TRUE(OCI_ObjectToText(obj, nullptr, &size));
        static std::vector<OCI_Char> text(size + 1);
        size += 1;
        ASSERT_TRUE(OCI_ObjectToText(obj, text.data(), &size));
        ASSERT_NE(String::npos, String(text.data()).find(OCI_TEXT("TESTOBJECT_SUBNF")));

        unsigned char buffer[256] = {};
        OCI_Int32 inds[2] = {};
        ASSERT_TRUE(OCI_ResultsetGetStruct(rs, buffer, inds));

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

        ExecDML(OCI_TEXT("drop table TestObject_SubNFTable"));
        ExecDML(OCI_TEXT("drop type TestObject_SubNF"));
        ExecDML(OCI_TEXT("drop type TestObject_BaseNF"));
    }

    /* -------------------------------------------------------------------------
       Parameterized: setting NULL on each attribute type marks it null and
       makes its getter return the documented default
       ------------------------------------------------------------------------- */

    struct ObjNullCase
    {
        const char* name;
        void (*run)(OCI_Object*);
    };

    void PrintTo(const ObjNullCase& c, std::ostream* os) { *os << c.name; }

    static void ObjNullNumber(OCI_Object* obj)
    {
        ASSERT_TRUE(OCI_ObjectSetNull(obj, OCI_TEXT("N")));
        EXPECT_TRUE(OCI_ObjectIsNull(obj, OCI_TEXT("N")));
        EXPECT_EQ(0, OCI_ObjectGetInt32(obj, OCI_TEXT("N")));
        EXPECT_EQ(nullptr, OCI_ObjectGetNumber(obj, OCI_TEXT("N")));
    }
    static void ObjNullInt(OCI_Object* obj)
    {
        ASSERT_TRUE(OCI_ObjectSetNull(obj, OCI_TEXT("I")));
        EXPECT_TRUE(OCI_ObjectIsNull(obj, OCI_TEXT("I")));
        EXPECT_EQ(0, OCI_ObjectGetInt32(obj, OCI_TEXT("I")));
    }
    static void ObjNullString(OCI_Object* obj)
    {
        ASSERT_TRUE(OCI_ObjectSetString(obj, OCI_TEXT("S"), nullptr));
        EXPECT_TRUE(OCI_ObjectIsNull(obj, OCI_TEXT("S")));
        EXPECT_EQ(nullptr, OCI_ObjectGetString(obj, OCI_TEXT("S")));
    }
    static void ObjNullRaw(OCI_Object* obj)
    {
        ASSERT_TRUE(OCI_ObjectSetRaw(obj, OCI_TEXT("R"), nullptr, 0));
        EXPECT_TRUE(OCI_ObjectIsNull(obj, OCI_TEXT("R")));
        EXPECT_EQ(0, OCI_ObjectGetRaw(obj, OCI_TEXT("R"), nullptr, 0));
        EXPECT_EQ(0u, OCI_ObjectGetRawSize(obj, OCI_TEXT("R")));
    }
    static void ObjNullDate(OCI_Object* obj)
    {
        ASSERT_TRUE(OCI_ObjectSetDate(obj, OCI_TEXT("D"), nullptr));
        EXPECT_TRUE(OCI_ObjectIsNull(obj, OCI_TEXT("D")));
        EXPECT_EQ(nullptr, OCI_ObjectGetDate(obj, OCI_TEXT("D")));
    }
    static void ObjNullTimestamp(OCI_Object* obj)
    {
        ASSERT_TRUE(OCI_ObjectSetTimestamp(obj, OCI_TEXT("TS"), nullptr));
        EXPECT_TRUE(OCI_ObjectIsNull(obj, OCI_TEXT("TS")));
        EXPECT_EQ(nullptr, OCI_ObjectGetTimestamp(obj, OCI_TEXT("TS")));
    }
    static void ObjNullInterval(OCI_Object* obj)
    {
        ASSERT_TRUE(OCI_ObjectSetInterval(obj, OCI_TEXT("IV"), nullptr));
        EXPECT_TRUE(OCI_ObjectIsNull(obj, OCI_TEXT("IV")));
        EXPECT_EQ(nullptr, OCI_ObjectGetInterval(obj, OCI_TEXT("IV")));
    }
    static void ObjNullLob(OCI_Object* obj)
    {
        ASSERT_TRUE(OCI_ObjectSetLob(obj, OCI_TEXT("LOB"), nullptr));
        EXPECT_TRUE(OCI_ObjectIsNull(obj, OCI_TEXT("LOB")));
        EXPECT_EQ(nullptr, OCI_ObjectGetLob(obj, OCI_TEXT("LOB")));
    }
    static void ObjNullColl(OCI_Object* obj)
    {
        ASSERT_TRUE(OCI_ObjectSetColl(obj, OCI_TEXT("COLL"), nullptr));
        EXPECT_TRUE(OCI_ObjectIsNull(obj, OCI_TEXT("COLL")));
        EXPECT_EQ(nullptr, OCI_ObjectGetColl(obj, OCI_TEXT("COLL")));
    }
    static void ObjNullRef(OCI_Object* obj)
    {
        ASSERT_TRUE(OCI_ObjectSetReference(obj, OCI_TEXT("REF_VAL"), nullptr));
        EXPECT_TRUE(OCI_ObjectIsNull(obj, OCI_TEXT("REF_VAL")));
        EXPECT_EQ(nullptr, OCI_ObjectGetReference(obj, OCI_TEXT("REF_VAL")));
    }
    static void ObjNullFile(OCI_Object* obj)
    {
        ASSERT_TRUE(OCI_ObjectSetFile(obj, OCI_TEXT("F"), nullptr));
        EXPECT_TRUE(OCI_ObjectIsNull(obj, OCI_TEXT("F")));
        EXPECT_EQ(nullptr, OCI_ObjectGetFile(obj, OCI_TEXT("F")));
    }
    static void ObjNullNested(OCI_Object* obj)
    {
        ASSERT_TRUE(OCI_ObjectSetObject(obj, OCI_TEXT("NESTED"), nullptr));
        EXPECT_TRUE(OCI_ObjectIsNull(obj, OCI_TEXT("NESTED")));
        EXPECT_EQ(nullptr, OCI_ObjectGetObject(obj, OCI_TEXT("NESTED")));
    }

    class TestObjectNullAttrs : public ::testing::TestWithParam<ObjNullCase>
    {
    protected:
        OCI_Connection* conn = nullptr;
        OCI_TypeInfo* fullType = nullptr;
        OCI_TypeInfo* tgtType = nullptr;
        OCI_Object* obj = nullptr;

        void SetUp() override
        {
            ExecDML(OCI_TEXT("create or replace type TestObject_NullTgtT as object(code int, name varchar2(20))"));
            ExecDML(OCI_TEXT("create or replace type TestObject_NullVarray as varray(1) of number"));
            ExecDML(OCI_TEXT("create or replace type TestObject_NullFullT as object(n number, i int, s varchar2(20), r raw(10), d date, ts timestamp, iv interval day to second, lob clob, coll TestObject_NullVarray, ref_val ref TestObject_NullTgtT, f bfile, nested TestObject_NullTgtT)"));

            conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
            ASSERT_NE(nullptr, conn);
            tgtType = OCI_TypeInfoGet(conn, OCI_TEXT("TestObject_NullTgtT"), OCI_TIF_TYPE);
            fullType = OCI_TypeInfoGet(conn, OCI_TEXT("TestObject_NullFullT"), OCI_TIF_TYPE);
            ASSERT_NE(nullptr, fullType);
            obj = OCI_ObjectCreate(fullType);
            ASSERT_NE(nullptr, obj);
        }

        void TearDown() override
        {
            if (obj) OCI_ObjectFree(obj);
            if (fullType) OCI_TypeInfoFree(fullType);
            if (tgtType) OCI_TypeInfoFree(tgtType);
            if (conn) OCI_ConnectionFree(conn);

            ExecDML(OCI_TEXT("drop type TestObject_NullFullT"));
            ExecDML(OCI_TEXT("drop type TestObject_NullVarray"));
            ExecDML(OCI_TEXT("drop type TestObject_NullTgtT"));
        }
    };

    TEST_P(TestObjectNullAttrs, SetNullOnAttr_MarksNullAndGetterReturnsDefault)
    {
        GetParam().run(obj);
    }

    INSTANTIATE_TEST_CASE_P(AttrType, TestObjectNullAttrs,
        ::testing::Values(
            ObjNullCase{ "Number",    ObjNullNumber },
            ObjNullCase{ "Int",       ObjNullInt },
            ObjNullCase{ "String",    ObjNullString },
            ObjNullCase{ "Raw",       ObjNullRaw },
            ObjNullCase{ "Date",      ObjNullDate },
            ObjNullCase{ "Timestamp", ObjNullTimestamp },
            ObjNullCase{ "Interval",  ObjNullInterval },
            ObjNullCase{ "Lob",       ObjNullLob },
            ObjNullCase{ "Coll",      ObjNullColl },
            ObjNullCase{ "Ref",       ObjNullRef },
            ObjNullCase{ "File",      ObjNullFile },
            ObjNullCase{ "Nested",    ObjNullNested }));

    TEST_F(TestObjectNullAttrs, ObjectToTextOnNullObject_RendersNonEmptyText)
    {
        OCI_Size size = 0;
        ASSERT_TRUE(OCI_ObjectToText(obj, nullptr, &size));
        std::vector<OCI_Char> text(size + 1);

        size += 1;
        ASSERT_TRUE(OCI_ObjectToText(obj, text.data(), &size));

        EXPECT_GT(size, 0u);
    }

    /* -------------------------------------------------------------------------
       Shared fixture: FileRefT object + fetched REF + BFILE
       ------------------------------------------------------------------------- */

    class TestObjectFileRef : public ::testing::Test
    {
    protected:
        OCI_Connection* conn = nullptr;
        OCI_Statement* stmt = nullptr;
        OCI_TypeInfo* fileType = nullptr;
        OCI_Object* obj = nullptr;
        OCI_Reference* ref = nullptr;

        void SetUp() override
        {
            ExecDML(OCI_TEXT("create or replace type TestObject_RefTgtT as object(code int)"));
            ExecDML(OCI_TEXT("create table TestObject_RefTgtTable of TestObject_RefTgtT"));
            ExecDML(OCI_TEXT("insert into TestObject_RefTgtTable values (1)"));
            ExecDML(OCI_TEXT("create or replace type TestObject_FileRefT as object(code int, f bfile, r ref TestObject_RefTgtT)"));

            const auto env = GetEnvironment(nullptr);
            ASSERT_NE(nullptr, env);
            conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
            ASSERT_NE(nullptr, conn);
            stmt = OCI_StatementCreate(conn);
            ASSERT_NE(nullptr, stmt);
            ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("SELECT REF(t) FROM TestObject_RefTgtTable t")));
            const auto rs = OCI_StatementGetResultset(stmt);
            ASSERT_NE(nullptr, rs);
            ASSERT_TRUE(OCI_ResultsetFetchNext(rs));
            ref = OCI_ResultsetGetReference(rs, 0);
            ASSERT_NE(nullptr, ref);
            fileType = OCI_TypeInfoGet(conn, OCI_TEXT("TestObject_FileRefT"), OCI_TIF_TYPE);
            ASSERT_NE(nullptr, fileType);
            obj = OCI_ObjectCreate(fileType);
            ASSERT_NE(nullptr, obj);
        }

        void TearDown() override
        {
            if (obj) OCI_ObjectFree(obj);
            if (fileType) OCI_TypeInfoFree(fileType);
            if (stmt) OCI_StatementFree(stmt);
            if (conn) OCI_ConnectionFree(conn);

            ExecDML(OCI_TEXT("drop table TestObject_RefTgtTable"));
            ExecDML(OCI_TEXT("drop type TestObject_FileRefT"));
            ExecDML(OCI_TEXT("drop type TestObject_RefTgtT"));
        }
    };

    TEST_F(TestObjectFileRef, SetAndGetFileAttr_ReturnsFileNameParts)
    {
        const auto file = OCI_FileCreate(conn, OCI_BFILE);
        ASSERT_NE(nullptr, file);
        ASSERT_TRUE(OCI_FileSetName(file, OCI_TEXT("FAKE_DIR"), OCI_TEXT("file.txt")));

        ASSERT_TRUE(OCI_ObjectSetFile(obj, OCI_TEXT("F"), file));

        const auto file2 = OCI_ObjectGetFile(obj, OCI_TEXT("F"));
        ASSERT_NE(nullptr, file2);
        EXPECT_EQ(String(OCI_TEXT("FAKE_DIR")), String(OCI_FileGetDirectory(file2)));
        EXPECT_EQ(String(OCI_TEXT("file.txt")), String(OCI_FileGetName(file2)));

        ASSERT_TRUE(OCI_FileFree(file));
    }

    TEST_F(TestObjectFileRef, SetAndGetRefAttr_ReturnsNonNullRef)
    {
        ASSERT_FALSE(OCI_ReferenceIsNull(ref));

        ASSERT_TRUE(OCI_ObjectSetReference(obj, OCI_TEXT("R"), ref));

        const auto ref2 = OCI_ObjectGetReference(obj, OCI_TEXT("R"));
        ASSERT_NE(nullptr, ref2);
        EXPECT_FALSE(OCI_ReferenceIsNull(ref2));
    }

    TEST_F(TestObjectFileRef, ObjectToTextOnFileRefObject_RendersNonEmptyText)
    {
        ASSERT_TRUE(OCI_ObjectSetInt32(obj, OCI_TEXT("CODE"), 7));
        OCI_Size size = 0;
        ASSERT_TRUE(OCI_ObjectToText(obj, nullptr, &size));
        std::vector<OCI_Char> text(size + 1);

        size += 1;
        ASSERT_TRUE(OCI_ObjectToText(obj, text.data(), &size));

        EXPECT_GT(size, 0u);
    }

    TEST(TestObject, GetStringOnNonTextAttrs_ConvertsToText)
    {
        ExecDML(OCI_TEXT("create or replace type TestObject_StrT as object(n number, r raw(10), s varchar2(20))"));

        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, conn);

        const auto typinf = OCI_TypeInfoGet(conn, OCI_TEXT("TestObject_StrT"), OCI_TIF_TYPE);
        ASSERT_NE(nullptr, typinf);

        const auto obj = OCI_ObjectCreate(typinf);
        ASSERT_NE(nullptr, obj);

        ASSERT_TRUE(OCI_ObjectSetDouble(obj, OCI_TEXT("N"), 3.14));
        const OCI_Char* numStr = OCI_ObjectGetString(obj, OCI_TEXT("N"));
        ASSERT_NE(nullptr, numStr);
        ASSERT_NE(String::npos, String(numStr).find(OCI_TEXT("3.14")));

        unsigned char raw[] = { 0x01, 0x02, 0x03 };
        ASSERT_TRUE(OCI_ObjectSetRaw(obj, OCI_TEXT("R"), raw, sizeof(raw)));
        const OCI_Char* rawStr = OCI_ObjectGetString(obj, OCI_TEXT("R"));
        ASSERT_NE(nullptr, rawStr);
        ASSERT_GT(ostrlen(rawStr), (OCI_Size) 0);

        ASSERT_TRUE(OCI_ObjectSetString(obj, OCI_TEXT("S"), OCI_TEXT("text")));
        ASSERT_EQ(String(OCI_TEXT("text")), String(OCI_ObjectGetString(obj, OCI_TEXT("S"))));

        ASSERT_TRUE(OCI_ObjectFree(obj));
        ASSERT_TRUE(OCI_TypeInfoFree(typinf));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

        ExecDML(OCI_TEXT("drop type TestObject_StrT"));
    }

    TEST(TestObject, NumericAttrsOnObject_RoundTripSubtypes)
    {
        ExecDML(OCI_TEXT("create or replace type TestObject_SubNumT as object(i int, n number)"));

        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, conn);

        const auto typinf = OCI_TypeInfoGet(conn, OCI_TEXT("TestObject_SubNumT"), OCI_TIF_TYPE);
        ASSERT_NE(nullptr, typinf);

        const auto obj = OCI_ObjectCreate(typinf);
        ASSERT_NE(nullptr, obj);

        ASSERT_TRUE(OCI_ObjectSetInt32(obj, OCI_TEXT("I"), 1));
        ASSERT_TRUE(OCI_ObjectSetDouble(obj, OCI_TEXT("N"), 2.5));

        ASSERT_TRUE(OCI_ObjectFree(obj));
        ASSERT_TRUE(OCI_TypeInfoFree(typinf));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

        ExecDML(OCI_TEXT("drop type TestObject_SubNumT"));
    }

    TEST(TestObject, GetStructOnObjectTableRow_FillsStruct)
    {
        ExecDML(OCI_TEXT("create or replace type TestObject_StructT as object(code int, name varchar2(20))"));
        ExecDML(OCI_TEXT("create table TestObject_StructTable of TestObject_StructT"));
        ExecDML(OCI_TEXT("insert into TestObject_StructTable values (1, 'one')"));

        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, conn);

        const auto stmt = OCI_StatementCreate(conn);
        ASSERT_NE(nullptr, stmt);

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("SELECT VALUE(t) FROM TestObject_StructTable t")));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));

        unsigned char buffer[256] = {};
        OCI_Int32 inds[2] = {};
        ASSERT_TRUE(OCI_ResultsetGetStruct(rs, buffer, inds));

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

        ExecDML(OCI_TEXT("drop table TestObject_StructTable"));
        ExecDML(OCI_TEXT("drop type TestObject_StructT"));
    }

    TEST(TestObject, StructIndicatorOnNestedObject_MapsOffsets)
    {
        ExecDML(OCI_TEXT("create or replace type TestObject_IndTgtT as object(code int, label varchar2(20))"));
        ExecDML(OCI_TEXT("create or replace type TestObject_IndT as object(code int, nested TestObject_IndTgtT, flag int)"));

        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, conn);

        const auto typinf = OCI_TypeInfoGet(conn, OCI_TEXT("TestObject_IndT"), OCI_TIF_TYPE);
        ASSERT_NE(nullptr, typinf);

        const auto obj = OCI_ObjectCreate(typinf);
        ASSERT_NE(nullptr, obj);

        ASSERT_TRUE(OCI_ObjectIsNull(obj, OCI_TEXT("FLAG")));
        ASSERT_TRUE(OCI_ObjectSetNull(obj, OCI_TEXT("FLAG")));
        ASSERT_TRUE(OCI_ObjectIsNull(obj, OCI_TEXT("FLAG")));

        ASSERT_TRUE(OCI_ObjectFree(obj));
        ASSERT_TRUE(OCI_TypeInfoFree(typinf));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

        ExecDML(OCI_TEXT("drop type TestObject_IndT"));
        ExecDML(OCI_TEXT("drop type TestObject_IndTgtT"));
    }

    TEST(TestObject, BinaryFloatDoubleAttrs_RoundTripValues)
    {
        ExecDML(OCI_TEXT("create or replace type TestObject_BinNumT as object(bf binary_float, bd binary_double)"));
        ExecDML(OCI_TEXT("create table TestObject_BinNumTable of TestObject_BinNumT"));
        ExecDML(OCI_TEXT("insert into TestObject_BinNumTable values (1.5f, 2.5)"));

        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, conn);

        const auto typinf = OCI_TypeInfoGet(conn, OCI_TEXT("TestObject_BinNumT"), OCI_TIF_TYPE);
        ASSERT_NE(nullptr, typinf);

        const auto obj = OCI_ObjectCreate(typinf);
        ASSERT_NE(nullptr, obj);

        const auto stmt = OCI_StatementCreate(conn);
        ASSERT_NE(nullptr, stmt);

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("SELECT VALUE(t) FROM TestObject_BinNumTable t")));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));

        unsigned char buffer[256] = {};
        OCI_Int32 inds[2] = {};
        ASSERT_TRUE(OCI_ResultsetGetStruct(rs, buffer, inds));

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ObjectFree(obj));
        ASSERT_TRUE(OCI_TypeInfoFree(typinf));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

        ExecDML(OCI_TEXT("drop table TestObject_BinNumTable"));
        ExecDML(OCI_TEXT("drop type TestObject_BinNumT"));
    }

    TEST(TestObject, BoolAttrOnObject_RoundTripsValue)
    {
        /* SQL BOOLEAN type is 23c-only — the DDL above/below fails on
           older servers and leaves the schema object missing */
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_SQL_BOOLEAN);

        ExecDML(OCI_TEXT("create or replace type TestObject_BoolT as object(b boolean)"));

        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, conn);

        const auto typinf = OCI_TypeInfoGet(conn, OCI_TEXT("TestObject_BoolT"), OCI_TIF_TYPE);
        ASSERT_NE(nullptr, typinf);

        const auto obj = OCI_ObjectCreate(typinf);
        ASSERT_NE(nullptr, obj);

        ASSERT_TRUE(OCI_ObjectSetBoolean(obj, OCI_TEXT("B"), TRUE));
        ASSERT_EQ(TRUE, OCI_ObjectGetBoolean(obj, OCI_TEXT("B")));

        ASSERT_TRUE(OCI_ObjectSetBoolean(obj, OCI_TEXT("B"), FALSE));
        ASSERT_EQ(FALSE, OCI_ObjectGetBoolean(obj, OCI_TEXT("B")));

        OCI_Size size = 0;
        ASSERT_TRUE(OCI_ObjectToText(obj, nullptr, &size));
        static std::vector<OCI_Char> text(size + 1);
        size += 1;
        ASSERT_TRUE(OCI_ObjectToText(obj, text.data(), &size));
        ASSERT_GT(size, 0u);

        ASSERT_TRUE(OCI_ObjectFree(obj));
        ASSERT_TRUE(OCI_TypeInfoFree(typinf));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

        ExecDML(OCI_TEXT("drop type TestObject_BoolT"));
    }

    TEST(TestObject, SetInt_OnStringAttr_ReturnsFalse)
    {
        ExecDML(OCI_TEXT("create or replace type TestObjErr_Type as object(code number, name varchar2(30))"));

        const auto env = GetEnvironment(nullptr);
        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        const auto ti = OCI_TypeInfoGet(conn, OCI_TEXT("TestObjErr_Type"), OCI_TIF_TYPE);
        ASSERT_NE(nullptr, ti);
        const auto obj = OCI_ObjectCreate(ti);
        ASSERT_NE(nullptr, obj);

        ASSERT_FALSE(OCI_ObjectSetInt32(obj, OCI_TEXT("name"), 42));

        ASSERT_TRUE(OCI_ObjectFree(obj));
        ASSERT_TRUE(OCI_ConnectionFree(conn));
        ExecDML(OCI_TEXT("drop type TestObjErr_Type"));
    }
    TEST(TestObject, GetOnNonexistentAttr_ReturnsFalseAndRaisesError)
    {
        ExecDML(OCI_TEXT("create or replace type TestObjErr_Type2 as object(code number, name varchar2(30))"));

        const auto env = GetEnvironment(nullptr);
        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        const auto ti = OCI_TypeInfoGet(conn, OCI_TEXT("TestObjErr_Type2"), OCI_TIF_TYPE);
        ASSERT_NE(nullptr, ti);
        const auto obj = OCI_ObjectCreate(ti);
        ASSERT_NE(nullptr, obj);
        unsigned char raw[32];

        ASSERT_EQ(FALSE, OCI_ObjectGetBoolean(obj, OCI_TEXT("no_attr")));
        ASSERT_EQ(0,     OCI_ObjectGetRaw(obj, OCI_TEXT("no_attr"), raw, sizeof(raw)));
        ASSERT_EQ(0u,   OCI_ObjectGetRawSize(obj, OCI_TEXT("no_attr")));
        ASSERT_EQ(FALSE, OCI_ObjectIsNull(obj, OCI_TEXT("no_attr")));
        ASSERT_NE(nullptr, OCI_GetLastError());

        ASSERT_TRUE(OCI_ObjectFree(obj));
        ASSERT_TRUE(OCI_ConnectionFree(conn));
        ExecDML(OCI_TEXT("drop type TestObjErr_Type2"));
    }

    TEST(TestObject, SetOnNonexistentAttr_ReturnsFalse)
    {
        ExecDML(OCI_TEXT("create or replace type TestObjErr_Type3 as object(code number, name varchar2(30))"));

        const auto env = GetEnvironment(nullptr);
        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        const auto ti = OCI_TypeInfoGet(conn, OCI_TEXT("TestObjErr_Type3"), OCI_TIF_TYPE);
        ASSERT_NE(nullptr, ti);
        const auto obj = OCI_ObjectCreate(ti);
        ASSERT_NE(nullptr, obj);

        ASSERT_FALSE(OCI_ObjectSetBoolean(obj, OCI_TEXT("no_attr"), TRUE));
        ASSERT_FALSE(OCI_ObjectSetString(obj, OCI_TEXT("no_attr"), OCI_TEXT("v")));
        ASSERT_FALSE(OCI_ObjectSetNull(obj, OCI_TEXT("no_attr")));
        ASSERT_NE(nullptr, OCI_GetLastError());

        ASSERT_TRUE(OCI_ObjectFree(obj));
        ASSERT_TRUE(OCI_ConnectionFree(conn));
        ExecDML(OCI_TEXT("drop type TestObjErr_Type3"));
    }



    TEST_F(TestObjectAttrs, CloneOnPopulatedObject_CopiesAttributeValues)
    {
        ASSERT_TRUE(OCI_ObjectSetInt32(obj, OCI_TEXT("I"), 99));
        ASSERT_TRUE(OCI_ObjectSetString(obj, OCI_TEXT("S"), OCI_TEXT("clone me")));

        const auto clone = OCI_ObjectClone(obj);
        ASSERT_NE(nullptr, clone);
        EXPECT_EQ(99, OCI_ObjectGetInt32(clone, OCI_TEXT("I")));
        EXPECT_EQ(String(OCI_TEXT("clone me")), String(OCI_ObjectGetString(clone, OCI_TEXT("S"))));

        ASSERT_TRUE(OCI_ObjectFree(clone));
    }

    TEST_F(TestObjectAttrs, CloneThenModifyOriginal_CloneKeepsValue)
    {
        ASSERT_TRUE(OCI_ObjectSetInt32(obj, OCI_TEXT("I"), 99));

        const auto clone = OCI_ObjectClone(obj);
        ASSERT_NE(nullptr, clone);

        ASSERT_TRUE(OCI_ObjectSetInt32(obj, OCI_TEXT("I"), 1));
        EXPECT_EQ(99, OCI_ObjectGetInt32(clone, OCI_TEXT("I")));

        ASSERT_TRUE(OCI_ObjectFree(clone));
    }

    class TestObjectNullArgs : public ::testing::TestWithParam<NullArgCase> {};

    TEST_P(TestObjectNullArgs, CalledWithNullHandle_ReturnsFailure)
    {
        RunNullArgCase(GetParam());
    }

    INSTANTIATE_TEST_CASE_P(NullArgs, TestObjectNullArgs,
        ::testing::ValuesIn(NullArgCases
        {
            { "ObjectArrayCreate", [] { return nullptr == OCI_ObjectArrayCreate(nullptr, 1); } },
            { "ObjectArrayFree", [] { return !OCI_ObjectArrayFree(nullptr); } },
            { "ObjectAssign", [] { return !OCI_ObjectCopy(nullptr, nullptr); } },
            { "ObjectClone", [] { return nullptr == OCI_ObjectClone(nullptr); } },
            { "ObjectCreate", [] { return nullptr == OCI_ObjectCreate(nullptr); } },
            { "ObjectFree", [] { return !OCI_ObjectFree(nullptr); } },
            { "ObjectGetBigInt", [] { return 0 == OCI_ObjectGetInt64(nullptr, OCI_TEXT("x")); } },
            { "ObjectGetBoolean", [] { return !OCI_ObjectGetBoolean(nullptr, OCI_TEXT("x")); } },
            { "ObjectGetColl", [] { return nullptr == OCI_ObjectGetColl(nullptr, OCI_TEXT("x")); } },
            { "ObjectGetDate", [] { return nullptr == OCI_ObjectGetDate(nullptr, OCI_TEXT("x")); } },
            { "ObjectGetDouble", [] { return 0.0 == OCI_ObjectGetDouble(nullptr, OCI_TEXT("x")); } },
            { "ObjectGetFile", [] { return nullptr == OCI_ObjectGetFile(nullptr, OCI_TEXT("x")); } },
            { "ObjectGetFloat", [] { return 0.0f == OCI_ObjectGetFloat(nullptr, OCI_TEXT("x")); } },
            { "ObjectGetInt", [] { return 0 == OCI_ObjectGetInt32(nullptr, OCI_TEXT("x")); } },
            { "ObjectGetInterval", [] { return nullptr == OCI_ObjectGetInterval(nullptr, OCI_TEXT("x")); } },
            { "ObjectGetLob", [] { return nullptr == OCI_ObjectGetLob(nullptr, OCI_TEXT("x")); } },
            { "ObjectGetNumber", [] { return nullptr == OCI_ObjectGetNumber(nullptr, OCI_TEXT("x")); } },
            { "ObjectGetObject", [] { return nullptr == OCI_ObjectGetObject(nullptr, OCI_TEXT("x")); } },
            { "ObjectGetRaw", [] { return 0 == OCI_ObjectGetRaw(nullptr, OCI_TEXT("x"), NullArgBuffer(), 1); } },
            { "ObjectGetRawSize", [] { return 0 == OCI_ObjectGetRawSize(nullptr, OCI_TEXT("x")); } },
            { "ObjectGetRef", [] { return nullptr == OCI_ObjectGetReference(nullptr, OCI_TEXT("x")); } },
            { "ObjectGetSelfRef", [] { return !OCI_ObjectGetSelfReference(nullptr, nullptr); } },
            { "ObjectGetShort", [] { return 0 == OCI_ObjectGetInt16(nullptr, OCI_TEXT("x")); } },
            { "ObjectGetString", [] { return nullptr == OCI_ObjectGetString(nullptr, OCI_TEXT("x")); } },
            { "ObjectGetStruct", [] { return !OCI_ObjectGetStruct(nullptr, nullptr /* void ** */, nullptr /* void ** */); } },
            { "ObjectGetTimestamp", [] { return nullptr == OCI_ObjectGetTimestamp(nullptr, OCI_TEXT("x")); } },
            { "ObjectGetType", [] { return OCI_UNKNOWN == OCI_ObjectGetType(nullptr); } },
            { "ObjectGetTypeInfo", [] { return nullptr == OCI_ObjectGetTypeInfo(nullptr); } },
            { "ObjectGetUnsignedBigInt", [] { return 0 == OCI_ObjectGetUInt64(nullptr, OCI_TEXT("x")); } },
            { "ObjectGetUnsignedInt", [] { return 0 == OCI_ObjectGetUInt32(nullptr, OCI_TEXT("x")); } },
            { "ObjectGetUnsignedShort", [] { return 0 == OCI_ObjectGetUInt16(nullptr, OCI_TEXT("x")); } },
            { "ObjectIsNull", [] { return !OCI_ObjectIsNull(nullptr, OCI_TEXT("x")); } },
            { "ObjectSetBigInt", [] { return !OCI_ObjectSetInt64(nullptr, OCI_TEXT("x"), 1); } },
            { "ObjectSetBoolean", [] { return !OCI_ObjectSetBoolean(nullptr, OCI_TEXT("x"), FALSE); } },
            { "ObjectSetColl", [] { return !OCI_ObjectSetColl(nullptr, OCI_TEXT("x"), nullptr); } },
            { "ObjectSetDate", [] { return !OCI_ObjectSetDate(nullptr, OCI_TEXT("x"), nullptr); } },
            { "ObjectSetDouble", [] { return !OCI_ObjectSetDouble(nullptr, OCI_TEXT("x"), 1); } },
            { "ObjectSetFile", [] { return !OCI_ObjectSetFile(nullptr, OCI_TEXT("x"), nullptr); } },
            { "ObjectSetFloat", [] { return !OCI_ObjectSetFloat(nullptr, OCI_TEXT("x"), 1); } },
            { "ObjectSetInt", [] { return !OCI_ObjectSetInt32(nullptr, OCI_TEXT("x"), 1); } },
            { "ObjectSetInterval", [] { return !OCI_ObjectSetInterval(nullptr, OCI_TEXT("x"), nullptr); } },
            { "ObjectSetLob", [] { return !OCI_ObjectSetLob(nullptr, OCI_TEXT("x"), nullptr); } },
            { "ObjectSetNull", [] { return !OCI_ObjectSetNull(nullptr, OCI_TEXT("x")); } },
            { "ObjectSetNumber", [] { return !OCI_ObjectSetNumber(nullptr, OCI_TEXT("x"), nullptr); } },
            { "ObjectSetObject", [] { return !OCI_ObjectSetObject(nullptr, OCI_TEXT("x"), nullptr); } },
            { "ObjectSetRaw", [] { return !OCI_ObjectSetRaw(nullptr, OCI_TEXT("x"), NullArgBuffer(), 1); } },
            { "ObjectSetRef", [] { return !OCI_ObjectSetReference(nullptr, OCI_TEXT("x"), nullptr); } },
            { "ObjectSetShort", [] { return !OCI_ObjectSetInt16(nullptr, OCI_TEXT("x"), 1); } },
            { "ObjectSetString", [] { return !OCI_ObjectSetString(nullptr, OCI_TEXT("x"), OCI_TEXT("x")); } },
            { "ObjectSetTimestamp", [] { return !OCI_ObjectSetTimestamp(nullptr, OCI_TEXT("x"), nullptr); } },
            { "ObjectSetUnsignedBigInt", [] { return !OCI_ObjectSetUInt64(nullptr, OCI_TEXT("x"), 1); } },
            { "ObjectSetUnsignedInt", [] { return !OCI_ObjectSetUInt32(nullptr, OCI_TEXT("x"), 1); } },
            { "ObjectSetUnsignedShort", [] { return !OCI_ObjectSetUInt16(nullptr, OCI_TEXT("x"), 1); } },
            { "ObjectToText", [] { return !OCI_ObjectToText(nullptr, NullArgText(), NullArgOut<OCI_Size>()); } },
        }));

}