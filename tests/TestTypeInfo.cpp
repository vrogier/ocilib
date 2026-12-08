#include "ocilib_tests.h"
#include "NullArgs.h"

namespace TestCApi
{
    TEST(TestTypeInfo, TypeInfoGetters_ReturnMetadata)
    {
        ExecDML(OCI_TEXT("CREATE OR REPLACE TYPE TestCApiCovType AS OBJECT(code NUMBER, name VARCHAR2(50))"));

        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto con = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, con);

        auto typinf = OCI_TypeInfoGet(con, OCI_TEXT("TestCApiCovType"), OCI_TIF_TYPE);
        ASSERT_NE(nullptr, typinf);

        ASSERT_EQ(OCI_TIF_TYPE, OCI_TypeInfoGetType(typinf));
        ASSERT_EQ(con, OCI_TypeInfoGetConnection(typinf));
        ASSERT_NE(nullptr, OCI_TypeInfoGetName(typinf));
        ASSERT_EQ(2u, OCI_TypeInfoGetColumnCount(typinf));
        ASSERT_TRUE(OCI_TypeInfoIsFinalType(typinf));

        auto col = OCI_TypeInfoGetColumn(typinf, 0);
        ASSERT_NE(nullptr, col);
        ASSERT_NE(nullptr, OCI_ColumnGetName(col));

        ASSERT_EQ(0, OCI_TypeInfoGetColumnIndex(typinf, OCI_TEXT("code")));
        ASSERT_EQ(1, OCI_TypeInfoGetColumnIndex(typinf, OCI_TEXT("NAME")));
        ASSERT_EQ(-1, OCI_TypeInfoGetColumnIndex(typinf, OCI_TEXT("NOSUCHCOL")));

        col = OCI_TypeInfoGetColumnByName(typinf, OCI_TEXT("name"));
        ASSERT_NE(nullptr, col);
        ASSERT_NE(nullptr, OCI_ColumnGetName(col));

        ASSERT_TRUE(OCI_TypeInfoFree(typinf));
        ASSERT_TRUE(OCI_ConnectionFree(con));

        ExecDML(OCI_TEXT("DROP TYPE TestCApiCovType"));
    }

    TEST(TestTypeInfo, GetTypeInfoOnCollectionType_ReturnsCollectionAttrs)
    {
        /* named collection types hit the SQLT_NCO arm of OcilibTypeInfoGet() */

        ExecDML(OCI_TEXT("CREATE OR REPLACE TYPE TestCApiCovColl AS TABLE OF NUMBER"));

        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto con = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, con);

        const auto typinf = OCI_TypeInfoGet(con, OCI_TEXT("TestCApiCovColl"), OCI_TIF_TYPE);
        ASSERT_NE(nullptr, typinf);
        ASSERT_EQ(OCI_TIF_TYPE, OCI_TypeInfoGetType(typinf));

        ASSERT_TRUE(OCI_TypeInfoFree(typinf));
        ASSERT_TRUE(OCI_ConnectionFree(con));

        ExecDML(OCI_TEXT("DROP TYPE TestCApiCovColl"));
    }

    TEST(TestTypeInfo, GetTypeInfoOnSynonym_ResolvesType)
    {
        /* describing a synonym walks the OCI_PTYPE_SYN arm and resolves
           the underlying object */

        ExecDML(OCI_TEXT("drop table TestCApiCovSynTab"));
        ExecDML(OCI_TEXT("create table TestCApiCovSynTab(code number, name varchar2(30))"));
        ExecDML(OCI_TEXT("create or replace synonym TestCApiCovSyn for TestCApiCovSynTab"));

        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto con = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, con);

        const auto typinf = OCI_TypeInfoGet(con, OCI_TEXT("TestCApiCovSyn"), OCI_TIF_TABLE);
        ASSERT_NE(nullptr, typinf);
        ASSERT_EQ(OCI_TIF_TABLE, OCI_TypeInfoGetType(typinf));
        ASSERT_EQ(2u, OCI_TypeInfoGetColumnCount(typinf));

        ASSERT_TRUE(OCI_TypeInfoFree(typinf));
        ASSERT_TRUE(OCI_ConnectionFree(con));

        ExecDML(OCI_TEXT("drop synonym TestCApiCovSyn"));
        ExecDML(OCI_TEXT("drop table TestCApiCovSynTab"));
    }

    /* a type UNDER another covers the supertype resolution arm;
       asking a table for OCI_TIF_TYPE covers the wrong-type error */

    class TestTypeInfoSub : public ::testing::Test
    {
    protected:

        static void SetUpTestCase()
        {
            ExecDML(OCI_TEXT("CREATE OR REPLACE TYPE TestCApiCovSuper AS OBJECT(a NUMBER) NOT FINAL"));
            ExecDML(OCI_TEXT("CREATE OR REPLACE TYPE TestCApiCovSub UNDER TestCApiCovSuper (b NUMBER)"));
            ExecDML(OCI_TEXT("drop table TestCApiCovWrongTab"));
            ExecDML(OCI_TEXT("create table TestCApiCovWrongTab(code number)"));
        }

        static void TearDownTestCase()
        {
            ExecDML(OCI_TEXT("drop table TestCApiCovWrongTab"));
            ExecDML(OCI_TEXT("DROP TYPE TestCApiCovSub"));
            ExecDML(OCI_TEXT("DROP TYPE TestCApiCovSuper"));
        }

        void SetUp() override
        {
            const auto env = GetEnvironment(nullptr);
            ASSERT_NE(nullptr, env);

            con = OCI_ConnectionCreate(GetAuthInfo(), DBS);
            ASSERT_NE(nullptr, con);
        }

        void TearDown() override
        {
            OCI_ConnectionFree(con);
        }

        OCI_Connection* con{ nullptr };
    };

    TEST_F(TestTypeInfoSub, SubtypeTableDescribe_ResolvesColumns)
    {
        const auto typinf = OCI_TypeInfoGet(con, OCI_TEXT("TestCApiCovSub"), OCI_TIF_TYPE);
        ASSERT_NE(nullptr, typinf);
        ASSERT_EQ(OCI_TIF_TYPE, OCI_TypeInfoGetType(typinf));
        ASSERT_EQ(2u, OCI_TypeInfoGetColumnCount(typinf));

        ASSERT_TRUE(OCI_TypeInfoFree(typinf));
    }

    TEST_F(TestTypeInfoSub, Supertype_IsNotFinal)
    {
        /* the supertype is NOT FINAL (a leaf subtype is FINAL by default) */

        const auto super = OCI_TypeInfoGet(con, OCI_TEXT("TestCApiCovSuper"), OCI_TIF_TYPE);
        ASSERT_NE(nullptr, super);
        ASSERT_FALSE(OCI_TypeInfoIsFinalType(super));

        ASSERT_TRUE(OCI_TypeInfoFree(super));
    }

    TEST_F(TestTypeInfoSub, TypeInfoOnWrongType_Fails)
    {
        /* describing a table as a type fails */

        ASSERT_EQ(nullptr, OCI_TypeInfoGet(con, OCI_TEXT("TestCApiCovWrongTab"), OCI_TIF_TYPE));
    }

    /* --- public-API error paths: NULL handles, bad describe SQL and invalid
       args hit the CHECK_PTR / CHECK_OCI arms the dropped fault tests
       covered --- */

    TEST(TestTypeInfo, Get_WrongKind_ReturnsNullAndRaisesError)
    {
        /* OCI_TypeInfoGet with a kind that doesn't match the named object
           -> OcilibExceptionTypeInfoWrongType */

        ExecDML(OCI_TEXT("create or replace type TestTiErr_Type as object(code number)"));

        const auto env = GetEnvironment(nullptr);
        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, conn);

        ASSERT_EQ(nullptr, OCI_TypeInfoGet(conn, OCI_TEXT("TestTiErr_Type"), OCI_TIF_TABLE));
        ASSERT_NE(nullptr, OCI_GetLastError());
        ASSERT_EQ(OCI_ERR_CAT_LIB, OCI_ErrorGetCategory(OCI_GetLastError()));
        ASSERT_EQ(OCI_ERR_TYPEINFO_DATATYPE, OCI_ErrorGetCode(OCI_GetLastError()));

        ASSERT_TRUE(OCI_ConnectionFree(conn));
        ExecDML(OCI_TEXT("drop type TestTiErr_Type"));
    }

    TEST(TestTypeInfo, Get_WrongTableViewKind_RaisesError)
    {
        /* probing a view as a table (or the reverse) fails with
           OcilibExceptionTypeInfoWrongType - the describe itself succeeds,
           so the mismatch must not be a silent NULL like it was before the fix */

        ExecDML(OCI_TEXT("create table TestTiWkTab(code number)"));
        ExecDML(OCI_TEXT("create or replace view TestTiWkView as select * from TestTiWkTab"));

        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, conn);

        /* wrong kind both ways: NULL handle + lib error recorded */

        ASSERT_EQ(nullptr, OCI_TypeInfoGet(conn, OCI_TEXT("TestTiWkTab"), OCI_TIF_VIEW));
        ASSERT_NE(nullptr, OCI_GetLastError());
        ASSERT_EQ(OCI_ERR_TYPEINFO_DATATYPE, OCI_ErrorGetCode(OCI_GetLastError()));

        ASSERT_EQ(nullptr, OCI_TypeInfoGet(conn, OCI_TEXT("TestTiWkView"), OCI_TIF_TABLE));
        ASSERT_NE(nullptr, OCI_GetLastError());
        ASSERT_EQ(OCI_ERR_TYPEINFO_DATATYPE, OCI_ErrorGetCode(OCI_GetLastError()));

        /* error state is not sticky: right-kind probes succeed afterwards */

        const auto tab = OCI_TypeInfoGet(conn, OCI_TEXT("TestTiWkTab"), OCI_TIF_TABLE);
        ASSERT_NE(nullptr, tab);
        ASSERT_EQ(nullptr, OCI_GetLastError());
        ASSERT_EQ(OCI_TIF_TABLE, OCI_TypeInfoGetType(tab));

        const auto view = OCI_TypeInfoGet(conn, OCI_TEXT("TestTiWkView"), OCI_TIF_VIEW);
        ASSERT_NE(nullptr, view);
        ASSERT_EQ(OCI_TIF_VIEW, OCI_TypeInfoGetType(view));

        ASSERT_TRUE(OCI_TypeInfoFree(tab));
        ASSERT_TRUE(OCI_TypeInfoFree(view));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

        ExecDML(OCI_TEXT("drop view TestTiWkView"));
        ExecDML(OCI_TEXT("drop table TestTiWkTab"));
    }

    TEST(TestTypeInfo, Get_TableAsType_RaisesError)
    {
        /* probing a plain table as OCI_TIF_TYPE hits the type-mismatch arm
           inside the describe switch - same WrongType error, never a silent NULL */

        ExecDML(OCI_TEXT("create table TestTiTaT(code number)"));

        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, conn);

        ASSERT_EQ(nullptr, OCI_TypeInfoGet(conn, OCI_TEXT("TestTiTaT"), OCI_TIF_TYPE));
        ASSERT_NE(nullptr, OCI_GetLastError());
        ASSERT_EQ(OCI_ERR_CAT_LIB, OCI_ErrorGetCategory(OCI_GetLastError()));
        ASSERT_EQ(OCI_ERR_TYPEINFO_DATATYPE, OCI_ErrorGetCode(OCI_GetLastError()));

        ASSERT_TRUE(OCI_ConnectionFree(conn));
        ExecDML(OCI_TEXT("drop table TestTiTaT"));
    }

    TEST(TestTypeInfo, Get_Nonexistent_RaisesOciError)
    {
        /* probing an object that does not exist: NULL handle + server-side
           ORA-04043 recorded as an OCI-category error */

        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, conn);

        ASSERT_EQ(nullptr, OCI_TypeInfoGet(conn, OCI_TEXT("TestTiNoSuchObjectXYZ"), OCI_TIF_TABLE));
        ASSERT_NE(nullptr, OCI_GetLastError());
        ASSERT_EQ(OCI_ERR_CAT_OCI, OCI_ErrorGetCategory(OCI_GetLastError()));
        ASSERT_EQ(4043, OCI_ErrorGetCode(OCI_GetLastError()));

        /* non-stickiness: a successful probe right after clears the error state */

        ExecDML(OCI_TEXT("create table TestTiNxT(code number)"));

        const auto tab = OCI_TypeInfoGet(conn, OCI_TEXT("TestTiNxT"), OCI_TIF_TABLE);
        ASSERT_NE(nullptr, tab);
        ASSERT_EQ(nullptr, OCI_GetLastError());

        ASSERT_TRUE(OCI_TypeInfoFree(tab));
        ASSERT_TRUE(OCI_ConnectionFree(conn));
        ExecDML(OCI_TEXT("drop table TestTiNxT"));
    }


    /* --- PL/SQL package level types (records and index by tables).

       These are only reachable through the fully qualified name "schema.package.type" and are
       described by name because OCITypeByName() does not support package level types.
       Nested attributes are resolved from the type descriptor they refer to, which is the only
       way to tell a package level type apart from a schema level one --- */

    class TestTypeInfoPlsql : public ::testing::Test
    {
    protected:

        static void SetUpTestCase()
        {
            ExecDML(OCI_TEXT("create or replace type TestTiPlsqlObj as object(x number, y varchar2(10))"));
            ExecDML(OCI_TEXT("create or replace type TestTiPlsqlColl as table of number"));
            ExecDML(OCI_TEXT("create or replace package TestTiPlsql_Pkg as "
                          "  type t_rec is record(id number, name varchar2(30));"
                          "  type t_tab is table of number index by pls_integer;"
                          "  type t_nested is record("
                          "     txt  varchar2(10),"
                          "     rec  t_rec,"
                          "     tab  t_tab,"
                          "     obj  TestTiPlsqlObj,"
                          "     coll TestTiPlsqlColl);"
                          "  type t_scalars is record("
                          "     bint binary_integer,"
                          "     pls  pls_integer,"
                          "     bf   binary_float,"
                          "     bd   binary_double);"
                          "end TestTiPlsql_Pkg;"));
        }

        static void TearDownTestCase()
        {
            ExecDML(OCI_TEXT("drop package TestTiPlsql_Pkg"));
            ExecDML(OCI_TEXT("drop type TestTiPlsqlColl"));
            ExecDML(OCI_TEXT("drop type TestTiPlsqlObj"));
        }

        void SetUp() override
        {
            const auto env = GetEnvironment(nullptr);
            ASSERT_NE(nullptr, env);

            con = OCI_ConnectionCreate(GetAuthInfo(), DBS);
            ASSERT_NE(nullptr, con);
        }

        void TearDown() override
        {
            OCI_ConnectionFree(con);
        }

        /* type info of the attribute at the given index */
        OCI_TypeInfo* AttributeTypeInfo(OCI_TypeInfo* typinf, OCI_UInt32 index) const
        {
            const auto col = OCI_TypeInfoGetColumn(typinf, index);
            return col ? OCI_ColumnGetTypeInfo(col) : nullptr;
        }

        OCI_Connection* con{ nullptr };
    };


    TEST_F(TestTypeInfoPlsql, ColumnSqlTypeNames_PlsqlTypeArms)
    {
        /* covers the PL/SQL-only sqltype-name arms of OcilibColumnGetSqlType
           and OcilibColumnGetFullSqlType: SQLT_REC, SQLT_TAB,
           SQLT_UNDOCUMENTED_BIN_INTEGER, OCI_TYPECODE_PLS_INTEGER */

        OCI_Char buf[64];

        const auto nest = OCI_TypeInfoGet(con, OCI_TEXT("usr.TestTiPlsql_Pkg.t_nested"), OCI_TIF_TYPE);
        ASSERT_NE(nullptr, nest);

        const auto rec = OCI_TypeInfoGetColumn(nest, 1);   /* rec  : SQLT_REC */
        ASSERT_NE(nullptr, rec);
        EXPECT_EQ(String(OCI_TEXT("TESTTIPLSQL_PKG.T_REC")), String(OCI_ColumnGetSqlType(rec)));
        memset(buf, 0, sizeof(buf));
        ASSERT_GT(OCI_ColumnGetFullSqlType(rec, buf, 64), (OCI_UInt32)0);
        EXPECT_EQ(String(OCI_TEXT("TESTTIPLSQL_PKG.T_REC")), String(buf));

        const auto tab = OCI_TypeInfoGetColumn(nest, 2);   /* tab  : SQLT_TAB */
        ASSERT_NE(nullptr, tab);
        EXPECT_EQ(String(OCI_TEXT("TESTTIPLSQL_PKG.T_TAB")), String(OCI_ColumnGetSqlType(tab)));
        memset(buf, 0, sizeof(buf));
        ASSERT_GT(OCI_ColumnGetFullSqlType(tab, buf, 64), (OCI_UInt32)0);
        EXPECT_EQ(String(OCI_TEXT("USR.TESTTIPLSQL_PKG.T_TAB")), String(buf));

        const auto scal = OCI_TypeInfoGet(con, OCI_TEXT("usr.TestTiPlsql_Pkg.t_scalars"), OCI_TIF_TYPE);
        ASSERT_NE(nullptr, scal);

        /* bint : SQLT_UNDOCUMENTED_BIN_INTEGER */
        EXPECT_EQ(String(OCI_TEXT("PL/SQL BINARY INTEGER")),
                  String(OCI_ColumnGetSqlType(OCI_TypeInfoGetColumn(scal, 0))));
        memset(buf, 0, sizeof(buf));
        ASSERT_GT(OCI_ColumnGetFullSqlType(OCI_TypeInfoGetColumn(scal, 0), buf, 64), (OCI_UInt32)0);
        EXPECT_EQ(String(OCI_TEXT("PL/SQL BINARY INTEGER")), String(buf));

        /* pls  : OCI_TYPECODE_PLS_INTEGER */
        EXPECT_EQ(String(OCI_TEXT("PL/SQL INTEGER")),
                  String(OCI_ColumnGetSqlType(OCI_TypeInfoGetColumn(scal, 1))));
        memset(buf, 0, sizeof(buf));
        ASSERT_GT(OCI_ColumnGetFullSqlType(OCI_TypeInfoGetColumn(scal, 1), buf, 64), (OCI_UInt32)0);
        EXPECT_EQ(String(OCI_TEXT("PL/SQL INTEGER")), String(buf));
    }

    TEST_F(TestTypeInfoPlsql, ColumnSqlTypeNames_FloatArm)
    {
        /* covers the SQLT_FLT arm ("FLOAT(%i)") of OcilibColumnGetFullSqlType */

        ExecDML(OCI_TEXT("begin execute immediate 'drop table TestTiFloat'; exception when others then null; end;"));
        ExecDML(OCI_TEXT("create table TestTiFloat (f float(20))"));

        const auto stmt = OCI_StatementCreate(con);
        ASSERT_NE(nullptr, stmt);
        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("select * from TestTiFloat")));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        const auto col = OCI_ResultsetGetColumn(rs, 0);
        ASSERT_NE(nullptr, col);

        OCI_Char buf[64];
        memset(buf, 0, sizeof(buf));
        EXPECT_EQ(String(OCI_TEXT("FLOAT")), String(OCI_ColumnGetSqlType(col)));
        ASSERT_GT(OCI_ColumnGetFullSqlType(col, buf, 64), (OCI_UInt32)0);
        EXPECT_EQ(String(OCI_TEXT("FLOAT(20)")), String(buf));

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ExecDML(OCI_TEXT("drop table TestTiFloat"));
    }

    TEST_F(TestTypeInfoPlsql, PackageRecord_DescribesAttributes)
    {
        const auto typinf = OCI_TypeInfoGet(con, OCI_TEXT("usr.TestTiPlsql_Pkg.t_rec"), OCI_TIF_TYPE);
        ASSERT_NE(nullptr, typinf);

        ASSERT_EQ(OCI_TIF_TYPE, OCI_TypeInfoGetType(typinf));
        ASSERT_EQ(String(OCI_TEXT("TESTTIPLSQL_PKG.T_REC")), String(OCI_TypeInfoGetName(typinf)));
        ASSERT_EQ(2u, OCI_TypeInfoGetColumnCount(typinf));

        const auto id = OCI_TypeInfoGetColumn(typinf, 0);
        ASSERT_NE(nullptr, id);
        ASSERT_EQ(String(OCI_TEXT("ID")), String(OCI_ColumnGetName(id)));
        ASSERT_EQ(OCI_CDT_NUMERIC, OCI_ColumnGetType(id));

        const auto name = OCI_TypeInfoGetColumn(typinf, 1);
        ASSERT_NE(nullptr, name);
        ASSERT_EQ(String(OCI_TEXT("NAME")), String(OCI_ColumnGetName(name)));
        ASSERT_EQ(OCI_CDT_TEXT, OCI_ColumnGetType(name));
        ASSERT_EQ(30u, OCI_ColumnGetSize(name));
    }

    TEST_F(TestTypeInfoPlsql, PackageIndexByTable_DescribesElement)
    {
        /* a PL/SQL index by table is reported by OCI as a named collection */

        const auto typinf = OCI_TypeInfoGet(con, OCI_TEXT("usr.TestTiPlsql_Pkg.t_tab"), OCI_TIF_TYPE);
        ASSERT_NE(nullptr, typinf);

        ASSERT_EQ(OCI_TIF_TYPE, OCI_TypeInfoGetType(typinf));
        ASSERT_EQ(String(OCI_TEXT("TESTTIPLSQL_PKG.T_TAB")), String(OCI_TypeInfoGetName(typinf)));
        ASSERT_EQ(1u, OCI_TypeInfoGetColumnCount(typinf));

        const auto elem = OCI_TypeInfoGetColumn(typinf, 0);
        ASSERT_NE(nullptr, elem);
        ASSERT_EQ(OCI_CDT_NUMERIC, OCI_ColumnGetType(elem));
    }

    TEST_F(TestTypeInfoPlsql, SchemaQualifiedPackageType_DescribesAttributes)
    {
        /* the schema may be supplied explicitly : "schema.package.type" */

        const auto typinf = OCI_TypeInfoGet(con, OCI_TEXT("USR.TestTiPlsql_Pkg.t_rec"), OCI_TIF_TYPE);
        ASSERT_NE(nullptr, typinf);
        ASSERT_EQ(2u, OCI_TypeInfoGetColumnCount(typinf));
    }

    TEST_F(TestTypeInfoPlsql, NestedPackageRecordAttribute_IsPackageQualified)
    {
        const auto typinf = OCI_TypeInfoGet(con, OCI_TEXT("usr.TestTiPlsql_Pkg.t_nested"), OCI_TIF_TYPE);
        ASSERT_NE(nullptr, typinf);
        ASSERT_EQ(5u, OCI_TypeInfoGetColumnCount(typinf));

        const auto rec = OCI_TypeInfoGetColumn(typinf, 1);
        ASSERT_NE(nullptr, rec);
        ASSERT_EQ(String(OCI_TEXT("REC")), String(OCI_ColumnGetName(rec)));
        ASSERT_EQ(OCI_CDT_OBJECT, OCI_ColumnGetType(rec));

        const auto nested = AttributeTypeInfo(typinf, 1);
        ASSERT_NE(nullptr, nested);
        ASSERT_EQ(String(OCI_TEXT("TESTTIPLSQL_PKG.T_REC")), String(OCI_TypeInfoGetName(nested)));
        ASSERT_EQ(2u, OCI_TypeInfoGetColumnCount(nested));
    }

    TEST_F(TestTypeInfoPlsql, NestedIndexByTableAttribute_IsPackageQualified)
    {
        const auto typinf = OCI_TypeInfoGet(con, OCI_TEXT("usr.TestTiPlsql_Pkg.t_nested"), OCI_TIF_TYPE);
        ASSERT_NE(nullptr, typinf);

        const auto tab = OCI_TypeInfoGetColumn(typinf, 2);
        ASSERT_NE(nullptr, tab);
        ASSERT_EQ(String(OCI_TEXT("TAB")), String(OCI_ColumnGetName(tab)));
        ASSERT_EQ(OCI_CDT_COLLECTION, OCI_ColumnGetType(tab));

        const auto nested = AttributeTypeInfo(typinf, 2);
        ASSERT_NE(nullptr, nested);
        ASSERT_EQ(String(OCI_TEXT("TESTTIPLSQL_PKG.T_TAB")), String(OCI_TypeInfoGetName(nested)));
    }

    TEST_F(TestTypeInfoPlsql, NestedSchemaObjectAttribute_IsNotPackageQualified)
    {
        /* a schema level object attribute is reported exactly like a package level one
           (SQLT_NTY, no package information), so it must not inherit the enclosing package */

        const auto typinf = OCI_TypeInfoGet(con, OCI_TEXT("usr.TestTiPlsql_Pkg.t_nested"), OCI_TIF_TYPE);
        ASSERT_NE(nullptr, typinf);

        const auto obj = OCI_TypeInfoGetColumn(typinf, 3);
        ASSERT_NE(nullptr, obj);
        ASSERT_EQ(String(OCI_TEXT("OBJ")), String(OCI_ColumnGetName(obj)));
        ASSERT_EQ(OCI_CDT_OBJECT, OCI_ColumnGetType(obj));

        const auto nested = AttributeTypeInfo(typinf, 3);
        ASSERT_NE(nullptr, nested);
        ASSERT_EQ(String(OCI_TEXT("TESTTIPLSQLOBJ")), String(OCI_TypeInfoGetName(nested)));
        ASSERT_EQ(2u, OCI_TypeInfoGetColumnCount(nested));
    }

    TEST_F(TestTypeInfoPlsql, NestedSchemaCollectionAttribute_IsNotPackageQualified)
    {
        const auto typinf = OCI_TypeInfoGet(con, OCI_TEXT("usr.TestTiPlsql_Pkg.t_nested"), OCI_TIF_TYPE);
        ASSERT_NE(nullptr, typinf);

        const auto coll = OCI_TypeInfoGetColumn(typinf, 4);
        ASSERT_NE(nullptr, coll);
        ASSERT_EQ(String(OCI_TEXT("COLL")), String(OCI_ColumnGetName(coll)));
        ASSERT_EQ(OCI_CDT_COLLECTION, OCI_ColumnGetType(coll));

        const auto nested = AttributeTypeInfo(typinf, 4);
        ASSERT_NE(nullptr, nested);
        ASSERT_EQ(String(OCI_TEXT("TESTTIPLSQLCOLL")), String(OCI_TypeInfoGetName(nested)));
    }

    TEST_F(TestTypeInfoPlsql, PlsqlOnlyScalarAttributes_MapToNumeric)
    {
        /* BINARY_INTEGER and PLS_INTEGER are PL/SQL only SQLT codes that only show up
           when describing a package level record */

        const auto typinf = OCI_TypeInfoGet(con, OCI_TEXT("usr.TestTiPlsql_Pkg.t_scalars"), OCI_TIF_TYPE);
        ASSERT_NE(nullptr, typinf);
        ASSERT_EQ(4u, OCI_TypeInfoGetColumnCount(typinf));

        for (OCI_UInt32 i = 0; i < OCI_TypeInfoGetColumnCount(typinf); i++)
        {
            const auto col = OCI_TypeInfoGetColumn(typinf, i);
            ASSERT_NE(nullptr, col);
            ASSERT_EQ(OCI_CDT_NUMERIC, OCI_ColumnGetType(col));
        }

        ASSERT_EQ(OCI_NUM_FLOAT, OCI_ColumnGetSubType(OCI_TypeInfoGetColumn(typinf, 2)));
        ASSERT_EQ(OCI_NUM_DOUBLE, OCI_ColumnGetSubType(OCI_TypeInfoGetColumn(typinf, 3)));
    }

    TEST_F(TestTypeInfoPlsql, PackageTypeWithoutSchemaQualifier_Fails)
    {
        /* a package level type is not reachable without the schema qualifier :
           "package.type" is interpreted by Oracle as "schema.object" and fails
           to describe, so it must be "schema.package.type" */

        ASSERT_EQ(nullptr, OCI_TypeInfoGet(con, OCI_TEXT("TestTiPlsql_Pkg.t_rec"), OCI_TIF_TYPE));
        ASSERT_EQ(nullptr, OCI_TypeInfoGet(con, OCI_TEXT("t_rec"), OCI_TIF_TYPE));
    }


    class TestTypeInfoNullArgs : public ::testing::TestWithParam<NullArgCase> {};

    TEST_P(TestTypeInfoNullArgs, CalledWithNullHandle_ReturnsFailure)
    {
        RunNullArgCase(GetParam());
    }

    INSTANTIATE_TEST_CASE_P(NullArgs, TestTypeInfoNullArgs,
        ::testing::ValuesIn(NullArgCases
        {
            { "TypeInfoFree", [] { return !OCI_TypeInfoFree(nullptr); } },
            { "TypeInfoGet", [] { return nullptr == OCI_TypeInfoGet(nullptr, OCI_TEXT("x"), 1); } },
            { "TypeInfoGetColumn", [] { return nullptr == OCI_TypeInfoGetColumn(nullptr, 1); } },
            { "TypeInfoGetColumnByName", [] { return nullptr == OCI_TypeInfoGetColumnByName(nullptr, OCI_TEXT("x")); } },
            { "TypeInfoGetColumnCount", [] { return 0 == OCI_TypeInfoGetColumnCount(nullptr); } },
            { "TypeInfoGetColumnIndex", [] { return -1 == OCI_TypeInfoGetColumnIndex(nullptr, OCI_TEXT("x")); } },
            { "TypeInfoGetConnection", [] { return nullptr == OCI_TypeInfoGetConnection(nullptr); } },
            { "TypeInfoGetName", [] { return nullptr == OCI_TypeInfoGetName(nullptr); } },
            { "TypeInfoGetSuperType", [] { return nullptr == OCI_TypeInfoGetSuperType(nullptr); } },
            { "TypeInfoGetType", [] { return OCI_UNKNOWN == OCI_TypeInfoGetType(nullptr); } },
            { "TypeInfoIsFinalType", [] { return !OCI_TypeInfoIsFinalType(nullptr); } },
        }));

}
