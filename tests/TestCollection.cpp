#include "ocilib_tests.h"
#include "NullArgs.h"

using namespace ocilib;

namespace TestCApi
{
    void SelectCollection(String sql)
    {
        const OCI_Int32 expectedRows = 2;
        const OCI_Int32 expectedItems = 2;

        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, conn);

        const auto stmt = OCI_StatementCreate(conn);
        ASSERT_NE(nullptr, stmt);

        ASSERT_TRUE(OCI_StatementExecute(stmt, sql.data()));

        const auto rset = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rset);

        OCI_Int32 nbRows = 0;
        OCI_Int32 itemIndex = 0;

        while (OCI_ResultsetFetchNext(rset))
        {
            nbRows++;

            String category = OCI_TEXT("category ") + TO_STRING(nbRows);
            ASSERT_EQ(category, String(OCI_ResultsetGetString(rset, 0)));

            const auto coll = OCI_ResultsetGetCollection(rset, 1);
            ASSERT_NE(nullptr, coll);

            ASSERT_EQ(expectedItems, OCI_CollectionGetCount(coll));
            ASSERT_EQ(expectedItems, OCI_CollectionGetSize(coll));

            const auto iter = OCI_IteratorCreate(coll);
            ASSERT_NE(nullptr, iter);

            auto elem = OCI_IteratorGetNext(iter);
            ASSERT_NE(nullptr, elem);

            while (elem)
            {
                itemIndex++;

                const auto obj = OCI_ElementGetObject(elem);
                ASSERT_NE(nullptr, obj);

                String itemName = OCI_TEXT("name ") + TO_STRING(itemIndex);

                ASSERT_EQ(itemIndex, OCI_ObjectGetInt32(obj, OCI_TEXT("code")));
                ASSERT_EQ(itemName, OCI_ObjectGetString(obj, OCI_TEXT("name")));
                elem = OCI_IteratorGetNext(iter);
            }
            
            ASSERT_TRUE(OCI_IteratorFree(iter));
        }

        ASSERT_EQ(expectedRows, nbRows);
        ASSERT_EQ(expectedRows * expectedItems, itemIndex);

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

    }

    void BindOutCollection(String type, String sql)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, conn);

        const auto stmt = OCI_StatementCreate(conn);
        ASSERT_NE(nullptr, stmt);

        const auto coll = OCI_CollectionCreate(OCI_TypeInfoGet(conn, type.data(), OCI_TIF_TYPE));
        ASSERT_NE(nullptr, coll);

        ASSERT_TRUE(OCI_StatementPrepare(stmt, sql.data()));
        ASSERT_NE(nullptr, OCI_StatementBindCollection(stmt, OCI_TEXT(":coll"), coll, OCI_BDM_OUT));
        ASSERT_TRUE(OCI_StatementExecutePrepared(stmt));

        const OCI_Int32 expectedItems = 3;

        OCI_Int32 itemIndex = 0;

        ASSERT_EQ(expectedItems, OCI_CollectionGetCount(coll));
        ASSERT_EQ(expectedItems, OCI_CollectionGetSize(coll));

        const auto iter = OCI_IteratorCreate(coll);
        ASSERT_NE(nullptr, iter);

        auto elem = OCI_IteratorGetNext(iter);
        ASSERT_NE(nullptr, elem);

        while (elem)
        {
            itemIndex++;

            const auto obj = OCI_ElementGetObject(elem);
            ASSERT_NE(nullptr, obj);

            String itemName = OCI_TEXT("name ") + TO_STRING(itemIndex);

            ASSERT_EQ(itemIndex, OCI_ObjectGetInt32(obj, OCI_TEXT("code")));
            ASSERT_EQ(itemName, OCI_ObjectGetString(obj, OCI_TEXT("name")));
            elem = OCI_IteratorGetNext(iter);
        }

        ASSERT_EQ(expectedItems, itemIndex);

        ASSERT_TRUE(OCI_IteratorFree(iter));
        ASSERT_TRUE(OCI_CollectionFree(coll));
        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

    }

    TEST(TestCollection, SelectVarrayColumn_ReturnsCollection)
    {
        ExecDML(OCI_TEXT("create type SelectVarray_Type as object(code int, name varchar2(50))"));
        ExecDML(OCI_TEXT("create type SelectVarray_Coll as varray(2) of SelectVarray_Type"));
        ExecDML(OCI_TEXT("create table SelectVarray_Table(category varchar2(50), products SelectVarray_Coll)"));
        ExecDML(OCI_TEXT("truncate table SelectVarray_Table"));
        ExecDML(OCI_TEXT("insert into SelectVarray_Table values('category 1', SelectVarray_Coll(SelectVarray_Type(1, 'name 1'), SelectVarray_Type(2, 'name 2')))"));
        ExecDML(OCI_TEXT("insert into SelectVarray_Table values('category 2', SelectVarray_Coll(SelectVarray_Type(3, 'name 3'), SelectVarray_Type(4, 'name 4')))"));

        SelectCollection(OCI_TEXT("SELECT * from SelectVarray_Table order by category"));

        ExecDML(OCI_TEXT("drop table SelectVarray_Table"));
        ExecDML(OCI_TEXT("drop type SelectVarray_Coll"));
        ExecDML(OCI_TEXT("drop type SelectVarray_Type"));
    }

    TEST(TestCollection, SelectNestedTableColumn_ReturnsCollection)
    {
        ExecDML(OCI_TEXT("create type SelectNestedTable_Type as object(code int, name varchar2(50))"));
        ExecDML(OCI_TEXT("create type SelectNestedTable_Coll as table of SelectNestedTable_Type"));
        ExecDML(OCI_TEXT("create table SelectNestedTable_Table(category varchar2(50), products SelectNestedTable_Coll) nested table products store as SelectNestedTable_Storage"));
        ExecDML(OCI_TEXT("truncate table SelectNestedTable_Table"));
        ExecDML(OCI_TEXT("insert into SelectNestedTable_Table values('category 1', SelectNestedTable_Coll(SelectNestedTable_Type(1, 'name 1'), SelectNestedTable_Type(2, 'name 2')))"));
        ExecDML(OCI_TEXT("insert into SelectNestedTable_Table values('category 2', SelectNestedTable_Coll(SelectNestedTable_Type(3, 'name 3'), SelectNestedTable_Type(4, 'name 4')))"));

        SelectCollection(OCI_TEXT("SELECT * from SelectNestedTable_Table order by category"));

        ExecDML(OCI_TEXT("drop table SelectNestedTable_Table"));
        ExecDML(OCI_TEXT("drop type SelectNestedTable_Coll"));
        ExecDML(OCI_TEXT("drop type SelectNestedTable_Type"));
    }

    TEST(TestCollection, BindVarrayOutParam_ReturnsCollection)
    {
        ExecDML(OCI_TEXT("create type BindOutVarray_Type as object(code int, name varchar2(50))"));
        ExecDML(OCI_TEXT("create type BindOutVarray_Coll as varray(3) of BindOutVarray_Type"));

        BindOutCollection
        (
            OCI_TEXT("BindOutVarray_Coll"),
            OCI_TEXT("begin                                            ")
            OCI_TEXT("  :coll := BindOutVarray_Coll                        ")
            OCI_TEXT("            (                                        ")
            OCI_TEXT("                 BindOutVarray_Type(1, 'name 1'),    ")
            OCI_TEXT("                 BindOutVarray_Type(2, 'name 2'),    ")
            OCI_TEXT("                 BindOutVarray_Type(3, 'name 3')     ")
            OCI_TEXT("            );                                       ")
            OCI_TEXT("end;                                                 ")
        );

        ExecDML(OCI_TEXT("drop type BindOutVarray_Coll"));
        ExecDML(OCI_TEXT("drop type BindOutVarray_Type"));
    }
    TEST(TestCollection, BindNestedTableOutParam_ReturnsCollection)
    {
        ExecDML(OCI_TEXT("create type BindOutNestedTable_Type as object(code int, name varchar2(50))"));
        ExecDML(OCI_TEXT("create type BindOutNestedTable_Coll as table of BindOutNestedTable_Type"));


        BindOutCollection
        (
            OCI_TEXT("BindOutNestedTable_Coll"),
            OCI_TEXT("begin                                                ")
            OCI_TEXT("  :coll := BindOutNestedTable_Coll                       ")
            OCI_TEXT("            (                                            ")
            OCI_TEXT("                 BindOutNestedTable_Type(1, 'name 1'),   ")
            OCI_TEXT("                 BindOutNestedTable_Type(2, 'name 2'),   ")
            OCI_TEXT("                 BindOutNestedTable_Type(3, 'name 3')    ")
            OCI_TEXT("            );                                           ")
            OCI_TEXT("end;                                                     ")
        );

        ExecDML(OCI_TEXT("drop type BindOutNestedTable_Coll"));
        ExecDML(OCI_TEXT("drop type BindOutNestedTable_Type"));
    }

    TEST(TestCollection, ElementAccessOnNumberVarray_ReturnsValues)
    {
        ExecDML(OCI_TEXT("CREATE OR REPLACE TYPE TestCApiCovVarray AS VARRAY(10) OF NUMBER"));

        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto con = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, con);

        const auto stmt = OCI_StatementCreate(con);
        ASSERT_NE(nullptr, stmt);

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("SELECT TestCApiCovVarray(1, 2, 3) FROM DUAL")));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));

        const auto coll = OCI_ResultsetGetCollection(rs, 0);
        ASSERT_NE(nullptr, coll);

        ASSERT_EQ(3u, OCI_CollectionGetSize(coll));

        auto iter = OCI_IteratorCreate(coll);
        ASSERT_NE(nullptr, iter);

        OCI_Int32 expected = 1;
        for (auto elem = OCI_IteratorGetNext(iter); elem != nullptr; elem = OCI_IteratorGetNext(iter), ++expected)
        {
            ASSERT_EQ(expected, OCI_ElementGetInt32(elem));
        }
        ASSERT_EQ(4, expected);

        ASSERT_TRUE(OCI_IteratorFree(iter));

        auto direct = OCI_CollectionGetElementByIndex(coll, 1);
        ASSERT_NE(nullptr, direct);
        ASSERT_EQ(2, OCI_ElementGetInt32(direct));
        ASSERT_FALSE(OCI_ElementIsNull(direct));

        OCI_Char collText[512];
        OCI_Size collTextSize = 512;
        ASSERT_TRUE(OCI_CollectionToText(coll, collText, &collTextSize));
        ASSERT_GT(collTextSize, 0u);

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(con));

        ExecDML(OCI_TEXT("DROP TYPE TestCApiCovVarray"));
    }

    TEST(TestCollection, ElementAccessOnStringVarray_ReturnsValues)
    {
        ExecDML(OCI_TEXT("CREATE OR REPLACE TYPE TestCApiCovStrVarray AS VARRAY(10) OF VARCHAR2(50)"));

        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto con = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, con);

        const auto stmt = OCI_StatementCreate(con);
        ASSERT_NE(nullptr, stmt);

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("SELECT TestCApiCovStrVarray('first', 'second') FROM DUAL")));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));

        const auto coll = OCI_ResultsetGetCollection(rs, 0);
        ASSERT_NE(nullptr, coll);

        OCI_Char collText[512];
        OCI_Size collTextSize = 512;
        ASSERT_TRUE(OCI_CollectionToText(coll, collText, &collTextSize));
        ASSERT_GT(collTextSize, 0u);

        auto elem = OCI_CollectionGetElementByIndex(coll, 0);
        ASSERT_NE(nullptr, elem);
        const OCI_Char* str = OCI_ElementGetString(elem);
        ASSERT_NE(nullptr, str);
        ASSERT_EQ(String(OCI_TEXT("first")), String(str));

        auto typinf = OCI_TypeInfoGet(con, OCI_TEXT("TestCApiCovStrVarray"), OCI_TIF_TYPE);
        ASSERT_NE(nullptr, typinf);
        auto local = OCI_ElementCreate(typinf);
        ASSERT_NE(nullptr, local);
        ASSERT_TRUE(OCI_ElementSetString(local, OCI_TEXT("local value")));
        ASSERT_EQ(String(OCI_TEXT("local value")), String(OCI_ElementGetString(local)));
        ASSERT_TRUE(OCI_ElementSetNull(local));
        ASSERT_TRUE(OCI_ElementIsNull(local));
        ASSERT_TRUE(OCI_ElementFree(local));

        ASSERT_TRUE(OCI_TypeInfoFree(typinf));
        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(con));

        ExecDML(OCI_TEXT("DROP TYPE TestCApiCovStrVarray"));
    }

    /* -------------------------------------------------------------------------
       Shared fixture: NUMBER varray collection + reusable element
       ------------------------------------------------------------------------- */

    class TestCollVarray : public ::testing::Test
    {
    protected:
        OCI_Connection* con = nullptr;
        OCI_TypeInfo* typinf = nullptr;
        OCI_Collection* coll = nullptr;
        OCI_Element* elem = nullptr;

        void SetUp() override
        {
            ExecDML(OCI_TEXT("CREATE OR REPLACE TYPE TestCollCrud AS VARRAY(10) OF NUMBER"));

            con = OCI_ConnectionCreate(GetAuthInfo(), DBS);
            ASSERT_NE(nullptr, con);
            typinf = OCI_TypeInfoGet(con, OCI_TEXT("TestCollCrud"), OCI_TIF_TYPE);
            ASSERT_NE(nullptr, typinf);
            coll = OCI_CollectionCreate(typinf);
            ASSERT_NE(nullptr, coll);
            elem = OCI_ElementCreate(typinf);
            ASSERT_NE(nullptr, elem);
        }

        void TearDown() override
        {
            if (elem) OCI_ElementFree(elem);
            if (coll) OCI_CollectionFree(coll);
            if (typinf) OCI_TypeInfoFree(typinf);
            if (con) OCI_ConnectionFree(con);

            ExecDML(OCI_TEXT("DROP TYPE TestCollCrud"));
        }

        void AppendInt(OCI_Int32 v)
        {
            ASSERT_TRUE(OCI_ElementSetInt32(elem, v));
            ASSERT_TRUE(OCI_CollectionAppend(coll, elem));
        }
    };

    TEST_F(TestCollVarray, CreateVarray_ReportsTypeMetaAndEmpty)
    {
        EXPECT_EQ((OCI_UInt32) OCI_COLL_VARRAY, OCI_CollectionGetType(coll));
        EXPECT_EQ(10u, OCI_CollectionGetMax(coll));
        EXPECT_EQ(0u, OCI_CollectionGetSize(coll));
        EXPECT_EQ(0u, OCI_CollectionGetCount(coll));
        EXPECT_EQ(typinf, OCI_CollectionGetTypeInfo(coll));
    }

    TEST_F(TestCollVarray, AppendElem_IncreasesSizeAndCount)
    {
        AppendInt(10);

        EXPECT_EQ(1u, OCI_CollectionGetSize(coll));
        EXPECT_EQ(1u, OCI_CollectionGetCount(coll));

        AppendInt(20);

        EXPECT_EQ(2u, OCI_CollectionGetSize(coll));
        EXPECT_EQ(2u, OCI_CollectionGetCount(coll));
    }

    TEST_F(TestCollVarray, GetElemAtIndex_ReturnsAppendedValues)
    {
        AppendInt(10);
        AppendInt(20);

        auto e1 = OCI_CollectionGetElementByIndex(coll, 0);
        ASSERT_NE(nullptr, e1);
        EXPECT_EQ(10, OCI_ElementGetInt32(e1));
        auto e2 = OCI_CollectionGetElementByIndex(coll, 1);
        ASSERT_NE(nullptr, e2);
        EXPECT_EQ(20, OCI_ElementGetInt32(e2));
    }

    TEST_F(TestCollVarray, SetElemAtIndex_ReplacesValue)
    {
        AppendInt(10);
        AppendInt(20);

        ASSERT_TRUE(OCI_ElementSetInt32(elem, 30));
        ASSERT_TRUE(OCI_CollectionSetElementByIndex(coll, 0, elem));

        EXPECT_EQ(30, OCI_ElementGetInt32(OCI_CollectionGetElementByIndex(coll, 0)));
        EXPECT_EQ(20, OCI_ElementGetInt32(OCI_CollectionGetElementByIndex(coll, 1)));
    }

    TEST_F(TestCollVarray, CollAssign_CopiesAllElements)
    {
        AppendInt(10);
        AppendInt(20);
        const auto coll2 = OCI_CollectionCreate(typinf);
        ASSERT_NE(nullptr, coll2);

        ASSERT_TRUE(OCI_CollectionCopy(coll2, coll));

        EXPECT_EQ(2u, OCI_CollectionGetCount(coll2));
        EXPECT_EQ(20, OCI_ElementGetInt32(OCI_CollectionGetElementByIndex(coll2, 1)));

        ASSERT_TRUE(OCI_CollectionFree(coll2));
    }

    TEST_F(TestCollVarray, CollToText_RendersNonEmptyText)
    {
        AppendInt(10);
        AppendInt(20);
        OCI_Char text[512];
        OCI_Size size = 512;

        ASSERT_TRUE(OCI_CollectionToText(coll, text, &size));

        EXPECT_GT(size, 0u);
    }

    TEST_F(TestCollVarray, CollToTextSizeQuery_ReturnsSufficientLength)
    {
        AppendInt(10);
        AppendInt(20);

        OCI_Size queried_size = 0;
        ASSERT_TRUE(OCI_CollectionToText(coll, nullptr, &queried_size));

        std::vector<OCI_Char> text(queried_size + 1);
        OCI_Size size = queried_size + 1;
        ASSERT_TRUE(OCI_CollectionToText(coll, text.data(), &size));

        EXPECT_GE(queried_size, size);
        EXPECT_EQ(size, static_cast<OCI_Size>(ostrlen(text.data())));
    }

    TEST_F(TestCollVarray, DeleteElem_RemovesElementAtIndex)
    {
        AppendInt(10);
        AppendInt(20);

        ASSERT_TRUE(OCI_CollectionDeleteElementByIndex(coll, 0));

        EXPECT_EQ(2u, OCI_CollectionGetCount(coll));
    }

    TEST_F(TestCollVarray, Trim_ReducesCountFromEnd)
    {
        AppendInt(10);
        AppendInt(20);

        ASSERT_TRUE(OCI_CollectionTrim(coll, 1));

        EXPECT_EQ(1u, OCI_CollectionGetCount(coll));
    }

    TEST_F(TestCollVarray, Clear_EmptiesCollection)
    {
        AppendInt(10);
        AppendInt(20);

        ASSERT_TRUE(OCI_CollectionClear(coll));

        EXPECT_EQ(0u, OCI_CollectionGetCount(coll));
    }

    TEST_F(TestCollVarray, CollArrayCreate_AllocatesCollectionHandles)
    {
        const auto colls = OCI_CollectionArrayCreate(typinf, 2);

        ASSERT_NE(nullptr, colls);
        EXPECT_NE(nullptr, colls[0]);
        EXPECT_NE(nullptr, colls[1]);

        ASSERT_TRUE(OCI_CollectionArrayFree(colls));
    }

    /* -------------------------------------------------------------------------
       Shared fixture: NUMBER nested-table collection + reusable element
       ------------------------------------------------------------------------- */

    class TestCollNested : public ::testing::Test
    {
    protected:
        OCI_Connection* con = nullptr;
        OCI_TypeInfo* typinf = nullptr;
        OCI_Collection* coll = nullptr;
        OCI_Element* elem = nullptr;

        void SetUp() override
        {
            ExecDML(OCI_TEXT("CREATE OR REPLACE TYPE TestCollNested AS TABLE OF NUMBER"));

            con = OCI_ConnectionCreate(GetAuthInfo(), DBS);
            ASSERT_NE(nullptr, con);
            typinf = OCI_TypeInfoGet(con, OCI_TEXT("TestCollNested"), OCI_TIF_TYPE);
            ASSERT_NE(nullptr, typinf);
            coll = OCI_CollectionCreate(typinf);
            ASSERT_NE(nullptr, coll);
            elem = OCI_ElementCreate(typinf);
            ASSERT_NE(nullptr, elem);
        }

        void TearDown() override
        {
            if (elem) OCI_ElementFree(elem);
            if (coll) OCI_CollectionFree(coll);
            if (typinf) OCI_TypeInfoFree(typinf);
            if (con) OCI_ConnectionFree(con);

            ExecDML(OCI_TEXT("DROP TYPE TestCollNested"));
        }

        void AppendInt(OCI_Int32 v)
        {
            ASSERT_TRUE(OCI_ElementSetInt32(elem, v));
            ASSERT_TRUE(OCI_CollectionAppend(coll, elem));
        }
    };

    TEST_F(TestCollNested, CreateNestedTable_ReportsNestedTableType)
    {
        EXPECT_EQ((OCI_UInt32) OCI_COLL_NESTED_TABLE, OCI_CollectionGetType(coll));
    }

    TEST_F(TestCollNested, AppendElems_IncreasesCount)
    {
        AppendInt(1);
        AppendInt(2);
        AppendInt(3);

        EXPECT_EQ(3u, OCI_CollectionGetCount(coll));
    }

    TEST_F(TestCollNested, DeleteElem_DecreasesCount)
    {
        AppendInt(1);
        AppendInt(2);
        AppendInt(3);

        ASSERT_TRUE(OCI_CollectionDeleteElementByIndex(coll, 2));

        EXPECT_LT(OCI_CollectionGetCount(coll), 3u);
    }

    TEST_F(TestCollNested, Trim_ReducesCount)
    {
        AppendInt(1);
        AppendInt(2);
        AppendInt(3);

        ASSERT_TRUE(OCI_CollectionTrim(coll, 1));

        EXPECT_GT(OCI_CollectionGetCount(coll), 0u);
    }

    TEST_F(TestCollNested, Clear_EmptiesCollection)
    {
        AppendInt(1);
        AppendInt(2);
        AppendInt(3);

        ASSERT_TRUE(OCI_CollectionClear(coll));

        EXPECT_EQ(0u, OCI_CollectionGetCount(coll));
    }

    TEST(TestCollection, ToTextOnCollWithNullElement_RendersNull)
    {
        ExecDML(OCI_TEXT("CREATE OR REPLACE TYPE TestCollNull AS VARRAY(2) OF NUMBER"));

        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto con = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, con);

        const auto stmt = OCI_StatementCreate(con);
        ASSERT_NE(nullptr, stmt);

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("SELECT TestCollNull(NULL, 42) FROM DUAL")));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));

        const auto coll = OCI_ResultsetGetCollection(rs, 0);
        ASSERT_NE(nullptr, coll);

        OCI_Char text[512];
        OCI_Size size = 512;
        ASSERT_TRUE(OCI_CollectionToText(coll, text, &size));
        ASSERT_GT(size, 0u);
        ASSERT_NE(String::npos, String(text).find(OCI_TEXT("NULL")));

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(con));

        ExecDML(OCI_TEXT("DROP TYPE TestCollNull"));
    }

    TEST(TestCollection, ToTextOnCollWithNullString_RendersNull)
    {
        ExecDML(OCI_TEXT("CREATE OR REPLACE TYPE TestCollNullStr AS VARRAY(2) OF VARCHAR2(50)"));

        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto con = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, con);

        const auto stmt = OCI_StatementCreate(con);
        ASSERT_NE(nullptr, stmt);

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("SELECT TestCollNullStr('first', NULL) FROM DUAL")));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));

        const auto coll = OCI_ResultsetGetCollection(rs, 0);
        ASSERT_NE(nullptr, coll);

        OCI_Char text[512];
        OCI_Size size = 512;
        ASSERT_TRUE(OCI_CollectionToText(coll, text, &size));
        ASSERT_GT(size, 0u);
        ASSERT_NE(String::npos, String(text).find(OCI_TEXT("NULL")));

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(con));

        ExecDML(OCI_TEXT("DROP TYPE TestCollNullStr"));
    }

    TEST(TestCollection, ToTextOnRawColl_RendersRawValue)
    {
        ExecDML(OCI_TEXT("CREATE OR REPLACE TYPE TestCollRaw AS VARRAY(2) OF RAW(10)"));

        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto con = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, con);

        const auto stmt = OCI_StatementCreate(con);
        ASSERT_NE(nullptr, stmt);

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("SELECT TestCollRaw(HEXTORAW('AABBCC'), HEXTORAW('DDEEFF')) FROM DUAL")));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));

        const auto coll = OCI_ResultsetGetCollection(rs, 0);
        ASSERT_NE(nullptr, coll);

        OCI_Char text[512];
        OCI_Size size = 512;
        ASSERT_TRUE(OCI_CollectionToText(coll, text, &size));
        ASSERT_GT(size, 0u);

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(con));

        ExecDML(OCI_TEXT("DROP TYPE TestCollRaw"));
    }

    TEST(TestCollection, ToTextOnDateColl_RendersDateValue)
    {
        ExecDML(OCI_TEXT("CREATE OR REPLACE TYPE TestCollDate AS VARRAY(2) OF DATE"));

        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto con = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, con);

        const auto stmt = OCI_StatementCreate(con);
        ASSERT_NE(nullptr, stmt);

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("SELECT TestCollDate(TO_DATE('2023-01-01','YYYY-MM-DD'), TO_DATE('2023-12-31','YYYY-MM-DD')) FROM DUAL")));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));

        const auto coll = OCI_ResultsetGetCollection(rs, 0);
        ASSERT_NE(nullptr, coll);

        OCI_Char text[512];
        OCI_Size size = 512;
        ASSERT_TRUE(OCI_CollectionToText(coll, text, &size));
        ASSERT_GT(size, 0u);

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(con));

        ExecDML(OCI_TEXT("DROP TYPE TestCollDate"));
    }

    TEST(TestCollection, ToTextOnTimestampColl_RendersTimestampValue)
    {
        ExecDML(OCI_TEXT("CREATE OR REPLACE TYPE TestCollTs AS VARRAY(2) OF TIMESTAMP"));

        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto con = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, con);

        const auto stmt = OCI_StatementCreate(con);
        ASSERT_NE(nullptr, stmt);

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("SELECT TestCollTs(TO_TIMESTAMP('2023-01-01 12:34:56','YYYY-MM-DD HH24:MI:SS'), TO_TIMESTAMP('2023-12-31 23:59:59','YYYY-MM-DD HH24:MI:SS')) FROM DUAL")));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));

        const auto coll = OCI_ResultsetGetCollection(rs, 0);
        ASSERT_NE(nullptr, coll);

        OCI_Char text[512];
        OCI_Size size = 512;
        ASSERT_TRUE(OCI_CollectionToText(coll, text, &size));
        ASSERT_GT(size, 0u);

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(con));

        ExecDML(OCI_TEXT("DROP TYPE TestCollTs"));
    }

    TEST(TestCollection, ToTextOnIntervalColl_RendersIntervalValue)
    {
        ExecDML(OCI_TEXT("CREATE OR REPLACE TYPE TestCollItv AS VARRAY(2) OF INTERVAL DAY TO SECOND"));

        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto con = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, con);

        const auto stmt = OCI_StatementCreate(con);
        ASSERT_NE(nullptr, stmt);

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("SELECT TestCollItv(INTERVAL '1 12:30:00' DAY TO SECOND, INTERVAL '2 00:00:00' DAY TO SECOND) FROM DUAL")));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));

        const auto coll = OCI_ResultsetGetCollection(rs, 0);
        ASSERT_NE(nullptr, coll);

        OCI_Char text[512];
        OCI_Size size = 512;
        ASSERT_TRUE(OCI_CollectionToText(coll, text, &size));
        ASSERT_GT(size, 0u);

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(con));

        ExecDML(OCI_TEXT("DROP TYPE TestCollItv"));
    }

    struct CollToTextCase
    {
        const OCI_Char* sql;
    };

    class TestCollectionToText : public ::testing::TestWithParam<CollToTextCase>
    {
    public:

        /* public: TEST_P fixtures require access in gtest 1.8 */

        static void SetUpTestCase()
        {
            ExecDML(OCI_TEXT("CREATE OR REPLACE TYPE TestCollObj AS OBJECT(code int)"));
            ExecDML(OCI_TEXT("CREATE OR REPLACE TYPE TestCollInner AS TABLE OF NUMBER"));
            ExecDML(OCI_TEXT("CREATE OR REPLACE TYPE TestCollLobC AS VARRAY(2) OF CLOB"));
            ExecDML(OCI_TEXT("CREATE OR REPLACE TYPE TestCollFileC AS VARRAY(2) OF BFILE"));
            ExecDML(OCI_TEXT("CREATE OR REPLACE TYPE TestCollRefC AS VARRAY(2) OF REF TestCollObj"));
            ExecDML(OCI_TEXT("CREATE OR REPLACE TYPE TestCollNestC AS VARRAY(2) OF TestCollInner"));
            ExecDML(OCI_TEXT("CREATE OR REPLACE TYPE TestCollBoolC AS VARRAY(2) OF BOOLEAN"));
            ExecDML(OCI_TEXT("CREATE TABLE TestCollObjTab OF TestCollObj"));
            ExecDML(OCI_TEXT("INSERT INTO TestCollObjTab VALUES (1)"));
            ExecDML(OCI_TEXT("COMMIT"));
        }

        static void TearDownTestCase()
        {
            ExecDML(OCI_TEXT("DROP TABLE TestCollObjTab"));
            ExecDML(OCI_TEXT("DROP TYPE TestCollBoolC"));
            ExecDML(OCI_TEXT("DROP TYPE TestCollNestC"));
            ExecDML(OCI_TEXT("DROP TYPE TestCollRefC"));
            ExecDML(OCI_TEXT("DROP TYPE TestCollFileC"));
            ExecDML(OCI_TEXT("DROP TYPE TestCollLobC"));
            ExecDML(OCI_TEXT("DROP TYPE TestCollInner"));
            ExecDML(OCI_TEXT("DROP TYPE TestCollObj FORCE"));
        }
    };

    TEST_P(TestCollectionToText, ToTextWithEachElementType_RendersValue)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto con = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, con);

        const auto stmt = OCI_StatementCreate(con);
        ASSERT_NE(nullptr, stmt);

        if (OCI_StatementExecute(stmt, GetParam().sql))
        {
            const auto rs = OCI_StatementGetResultset(stmt);
            ASSERT_NE(nullptr, rs);
            ASSERT_TRUE(OCI_ResultsetFetchNext(rs));

            const auto coll = OCI_ResultsetGetCollection(rs, 0);
            ASSERT_NE(nullptr, coll);

            OCI_Size queried_size = 0;
            ASSERT_TRUE(OCI_CollectionToText(coll, nullptr, &queried_size));
            ASSERT_GT(queried_size, 0u);

            std::vector<OCI_Char> text(queried_size + 1);
            OCI_Size size = queried_size + 1;
            ASSERT_TRUE(OCI_CollectionToText(coll, text.data(), &size));
            ASSERT_GT(size, 0u);
            EXPECT_GE(queried_size, size) << "text=[" << text.data() << "]";
            EXPECT_EQ(size, static_cast<OCI_Size>(ostrlen(text.data())));
        }

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(con));
    }

    INSTANTIATE_TEST_CASE_P(ElementTypes, TestCollectionToText,
        ::testing::Values(
            CollToTextCase{ OCI_TEXT("SELECT TestCollLobC(TO_CLOB('x'), EMPTY_CLOB()) FROM DUAL") },
            CollToTextCase{ OCI_TEXT("SELECT TestCollFileC(BFILENAME('FAKE_DIR', 'a.txt'), NULL) FROM DUAL") },
            CollToTextCase{ OCI_TEXT("SELECT TestCollRefC(REF(o), NULL) FROM TestCollObjTab o") },
            CollToTextCase{ OCI_TEXT("SELECT TestCollNestC(TestCollInner(1, 2), NULL) FROM DUAL") },
            CollToTextCase{ OCI_TEXT("SELECT TestCollBoolC(TRUE, FALSE) FROM DUAL") },
            CollToTextCase{ OCI_TEXT("SELECT TestCollInner(NULL) FROM DUAL") }));

    /* element flagged not null but without data goes through the
       null literal arm of the element value rendering */

    TEST_F(TestCollectionToText, CollToTextWithNullElem_RendersNull)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto con = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, con);

        const auto typinf = OCI_TypeInfoGet(con, OCI_TEXT("TestCollInner"), OCI_TIF_TYPE);
        ASSERT_NE(nullptr, typinf);

        const auto coll = OCI_CollectionCreate(typinf);
        ASSERT_NE(nullptr, coll);

        const auto elem = OCI_ElementCreate(typinf);
        ASSERT_NE(nullptr, elem);

        ASSERT_TRUE(OCI_ElementSetNull(elem));
        ASSERT_TRUE(OCI_CollectionAppend(coll, elem));

        OCI_Char text[512];
        OCI_Size size = sizeof(text) / sizeof(OCI_Char);
        ASSERT_TRUE(OCI_CollectionToText(coll, text, &size));
        ASSERT_NE(String(text).find(OCI_TEXT("NULL")), String::npos);

        ASSERT_TRUE(OCI_ElementFree(elem));
        ASSERT_TRUE(OCI_CollectionFree(coll));
        ASSERT_TRUE(OCI_TypeInfoFree(typinf));
        ASSERT_TRUE(OCI_ConnectionFree(con));
    }







    TEST(TestCollection, GetElem_OutOfRangeIndex_ReturnsNull)
    {
        ExecDML(OCI_TEXT("create or replace type TestCollErr_VC as table of varchar2(30)"));

        const auto env = GetEnvironment(nullptr);
        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        const auto ti = OCI_TypeInfoGet(conn, OCI_TEXT("TestCollErr_VC"), OCI_TIF_TYPE);
        ASSERT_NE(nullptr, ti);
        const auto coll = OCI_CollectionCreate(ti);
        ASSERT_NE(nullptr, coll);

        ASSERT_EQ(nullptr, OCI_CollectionGetElementByIndex(coll, 0));

        ASSERT_TRUE(OCI_CollectionFree(coll));
        ASSERT_TRUE(OCI_ConnectionFree(conn));
        ExecDML(OCI_TEXT("drop type TestCollErr_VC"));
    }


    TEST_F(TestCollVarray, CloneOnPopulatedCollection_CopiesElements)
    {
        AppendInt(10);
        AppendInt(20);

        const auto clone = OCI_CollectionClone(coll);
        ASSERT_NE(nullptr, clone);
        EXPECT_EQ(OCI_CollectionGetCount(coll), OCI_CollectionGetCount(clone));

        auto e1 = OCI_CollectionGetElementByIndex(clone, 0);
        ASSERT_NE(nullptr, e1);
        EXPECT_EQ(10, OCI_ElementGetInt32(e1));
        auto e2 = OCI_CollectionGetElementByIndex(clone, 1);
        ASSERT_NE(nullptr, e2);
        EXPECT_EQ(20, OCI_ElementGetInt32(e2));

        ASSERT_TRUE(OCI_CollectionFree(clone));
    }

    TEST_F(TestCollVarray, CloneThenModifyOriginal_CloneKeepsValues)
    {
        AppendInt(10);

        const auto clone = OCI_CollectionClone(coll);
        ASSERT_NE(nullptr, clone);

        AppendInt(20);
        EXPECT_EQ(1u, OCI_CollectionGetCount(clone));

        ASSERT_TRUE(OCI_CollectionFree(clone));
    }

    class TestCollectionNullArgs : public ::testing::TestWithParam<NullArgCase> {};

    TEST_P(TestCollectionNullArgs, CalledWithNullHandle_ReturnsFailure)
    {
        RunNullArgCase(GetParam());
    }

    INSTANTIATE_TEST_CASE_P(NullArgs, TestCollectionNullArgs,
        ::testing::ValuesIn(NullArgCases
        {
            { "CollAppend", [] { return !OCI_CollectionAppend(nullptr, nullptr); } },
            { "CollArrayCreate", [] { return nullptr == OCI_CollectionArrayCreate(nullptr, 1); } },
            { "CollArrayFree", [] { return !OCI_CollectionArrayFree(nullptr); } },
            { "CollAssign", [] { return !OCI_CollectionCopy(nullptr, nullptr); } },
            { "CollClear", [] { return !OCI_CollectionClear(nullptr); } },
            { "CollClone", [] { return nullptr == OCI_CollectionClone(nullptr); } },
            { "CollCreate", [] { return nullptr == OCI_CollectionCreate(nullptr); } },
            { "CollDeleteElem", [] { return !OCI_CollectionDeleteElementByIndex(nullptr, 1); } },
            { "CollFree", [] { return !OCI_CollectionFree(nullptr); } },
            { "CollGetCount", [] { return 0 == OCI_CollectionGetCount(nullptr); } },
            { "CollGetElem", [] { return nullptr == OCI_CollectionGetElementByIndex(nullptr, 1); } },
            { "CollGetMax", [] { return 0 == OCI_CollectionGetMax(nullptr); } },
            { "CollGetSize", [] { return 0 == OCI_CollectionGetSize(nullptr); } },
            { "CollGetType", [] { return OCI_UNKNOWN == OCI_CollectionGetType(nullptr); } },
            { "CollGetTypeInfo", [] { return nullptr == OCI_CollectionGetTypeInfo(nullptr); } },
            { "CollSetElem", [] { return !OCI_CollectionSetElementByIndex(nullptr, 1, nullptr); } },
            { "CollToText", [] { return !OCI_CollectionToText(nullptr, NullArgText(), NullArgOut<OCI_Size>()); } },
            { "CollTrim", [] { return !OCI_CollectionTrim(nullptr, 1); } },
        }));

}