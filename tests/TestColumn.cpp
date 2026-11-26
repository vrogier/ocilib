#include "ocilib_tests.h"
#include "TestFeatures.h"
#include "NullArgs.h"


namespace TestCApi
{
    TEST(TestColumn, ColumnGettersOnSelectedColumns_ReturnNameAndType)
    {
        ExecDML(OCI_TEXT("CREATE TABLE TestCApiCovColInfo(id NUMBER, name VARCHAR2(50))"));

        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto con = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, con);

        const auto stmt = OCI_StatementCreate(con);
        ASSERT_NE(nullptr, stmt);

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("SELECT * FROM TestCApiCovColInfo")));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_EQ(2u, OCI_ResultsetGetColumnCount(rs));

        auto col = OCI_ResultsetGetColumn(rs, 0);
        ASSERT_NE(nullptr, col);
        ASSERT_NE(nullptr, OCI_ColumnGetName(col));
        ASSERT_EQ(OCI_CDT_NUMERIC, OCI_ColumnGetType(col));

        col = OCI_ResultsetGetColumnByName(rs, OCI_TEXT("name"));
        ASSERT_NE(nullptr, col);
        ASSERT_EQ(OCI_CDT_TEXT, OCI_ColumnGetType(col));

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(con));

        ExecDML(OCI_TEXT("DROP TABLE TestCApiCovColInfo"));
    }

    struct ColumnTypeSpec
    {
        OCI_UInt32 index;
        const OCI_Char* sqlType;
        OCI_SqlType  datatype;
    };

    static void CheckColumnSqlTypes(OCI_Statement* stmt, const OCI_Char* sql, const std::vector<ColumnTypeSpec>& specs)
    {
        ASSERT_TRUE(OCI_StatementExecute(stmt, sql));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_EQ(specs.size(), OCI_ResultsetGetColumnCount(rs));

        OCI_Char buffer[OCI_SIZE_BUFFER];

        for (const auto& spec : specs)
        {
            const auto col = OCI_ResultsetGetColumn(rs, spec.index);
            ASSERT_NE(nullptr, col);
            ASSERT_EQ(String(spec.sqlType), String(OCI_ColumnGetSqlType(col)));
            ASSERT_EQ(spec.datatype, OCI_ColumnGetType(col));
            ASSERT_GT(OCI_ColumnGetFullSqlType(col, buffer, sizeof(buffer) / sizeof(OCI_Char)), 0u);
        }
    }

    TEST(TestColumn, GetSQLTypeOnCharColumns_ReturnsTypeNames)
    {
        ExecDML(OCI_TEXT("CREATE TABLE TestColCharTypes("
                      "c_char CHAR(10), c_nchar NCHAR(10), c_varchar VARCHAR2(20), "
                      "c_nvarchar NVARCHAR2(20), c_vcharchr VARCHAR2(30 CHAR))"));

        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto con = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, con);

        const auto stmt = OCI_StatementCreate(con);
        ASSERT_NE(nullptr, stmt);

        CheckColumnSqlTypes
        (
            stmt, OCI_TEXT("SELECT * FROM TestColCharTypes"),
            {
                {0, OCI_TEXT("CHAR"),      OCI_CDT_TEXT},
                {1, OCI_TEXT("NCHAR"),     OCI_CDT_TEXT},
                {2, OCI_TEXT("VARCHAR2"),  OCI_CDT_TEXT},
                {3, OCI_TEXT("NVARCHAR2"), OCI_CDT_TEXT},
                {4, OCI_TEXT("VARCHAR2"),  OCI_CDT_TEXT},
            }
        );

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(con));

        ExecDML(OCI_TEXT("DROP TABLE TestColCharTypes"));
    }

    TEST(TestColumn, GetCharsetInfoOnCharColumns_ReturnsExpectedForms)
    {
        ExecDML(OCI_TEXT("CREATE TABLE TestColCharForms("
                      "c_char CHAR(10), c_nchar NCHAR(10), c_vchar VARCHAR2(30 CHAR), "
                      "c_number NUMBER)"));

        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto con = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, con);

        const auto stmt = OCI_StatementCreate(con);
        ASSERT_NE(nullptr, stmt);

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("SELECT * FROM TestColCharForms")));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);

        auto col = OCI_ResultsetGetColumn(rs, 0);
        ASSERT_EQ(OCI_CSF_DEFAULT, OCI_ColumnGetCharsetForm(col));
        ASSERT_EQ(FALSE, OCI_ColumnGetCharUsed(col));

        col = OCI_ResultsetGetColumn(rs, 1);
        ASSERT_EQ(OCI_CSF_NATIONAL, OCI_ColumnGetCharsetForm(col));

        col = OCI_ResultsetGetColumn(rs, 2);
        ASSERT_EQ(OCI_CSF_DEFAULT, OCI_ColumnGetCharsetForm(col));
        ASSERT_EQ(TRUE, OCI_ColumnGetCharUsed(col));
        ASSERT_EQ(30u, OCI_ColumnGetSize(col));

        col = OCI_ResultsetGetColumn(rs, 3);
        ASSERT_EQ(OCI_CSF_NONE, OCI_ColumnGetCharsetForm(col));

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(con));

        ExecDML(OCI_TEXT("DROP TABLE TestColCharForms"));
    }

    TEST(TestColumn, GetSQLTypeOnNumericColumns_ReturnsTypeNames)
    {
        ExecDML(OCI_TEXT("CREATE TABLE TestColNumTypes("
                      "c_number NUMBER, c_numprec NUMBER(10), c_numscale NUMBER(10,3), "
                      "c_float FLOAT(24), c_bfloat BINARY_FLOAT, c_bdouble BINARY_DOUBLE)"));

        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto con = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, con);

        const auto stmt = OCI_StatementCreate(con);
        ASSERT_NE(nullptr, stmt);

        CheckColumnSqlTypes
        (
            stmt, OCI_TEXT("SELECT * FROM TestColNumTypes"),
            {
                {0, OCI_TEXT("NUMBER"),        OCI_CDT_NUMERIC},
                {1, OCI_TEXT("NUMBER"),        OCI_CDT_NUMERIC},
                {2, OCI_TEXT("NUMBER"),        OCI_CDT_NUMERIC},
                {3, OCI_TEXT("FLOAT"),         OCI_CDT_NUMERIC},
                {4, OCI_TEXT("BINARY FLOAT"),  OCI_CDT_NUMERIC},
                {5, OCI_TEXT("BINARY DOUBLE"), OCI_CDT_NUMERIC},
            }
        );

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);

        auto col = OCI_ResultsetGetColumn(rs, 1);
        ASSERT_EQ(10, OCI_ColumnGetPrecision(col));
        ASSERT_EQ(0, OCI_ColumnGetScale(col));

        col = OCI_ResultsetGetColumn(rs, 2);
        ASSERT_EQ(10, OCI_ColumnGetPrecision(col));
        ASSERT_EQ(3, OCI_ColumnGetScale(col));

        col = OCI_ResultsetGetColumn(rs, 4);
        ASSERT_EQ(OCI_NUM_FLOAT, OCI_ColumnGetSubType(col));

        col = OCI_ResultsetGetColumn(rs, 5);
        ASSERT_EQ(OCI_NUM_DOUBLE, OCI_ColumnGetSubType(col));

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(con));

        ExecDML(OCI_TEXT("DROP TABLE TestColNumTypes"));
    }

    TEST(TestColumn, GetSQLTypeOnDateTimeColumns_ReturnsTypeNames)
    {
        ExecDML(OCI_TEXT("CREATE TABLE TestColDateTypes("
                      "c_date DATE, c_ts TIMESTAMP(6), c_tstz TIMESTAMP(3) WITH TIME ZONE, "
                      "c_tsltz TIMESTAMP(2) WITH LOCAL TIME ZONE, "
                      "c_iym INTERVAL YEAR(4) TO MONTH, c_ids INTERVAL DAY(2) TO SECOND(3))"));

        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto con = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, con);

        const auto stmt = OCI_StatementCreate(con);
        ASSERT_NE(nullptr, stmt);

        CheckColumnSqlTypes
        (
            stmt, OCI_TEXT("SELECT * FROM TestColDateTypes"),
            {
                {0, OCI_TEXT("DATE"),                            OCI_CDT_DATETIME},
                {1, OCI_TEXT("TIMESTAMP"),                       OCI_CDT_TIMESTAMP},
                {2, OCI_TEXT("TIMESTAMP WITH TIME ZONE"),        OCI_CDT_TIMESTAMP},
                {3, OCI_TEXT("TIMESTAMP WITH LOCAL TIME ZONE"),  OCI_CDT_TIMESTAMP},
                {4, OCI_TEXT("INTERVAL YEAR TO MONTH"),          OCI_CDT_INTERVAL},
                {5, OCI_TEXT("INTERVAL DAY TO SECOND"),          OCI_CDT_INTERVAL},
            }
        );

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);

        auto col = OCI_ResultsetGetColumn(rs, 1);
        ASSERT_EQ(6, OCI_ColumnGetFractionalPrecision(col));
        ASSERT_EQ(0, OCI_ColumnGetLeadingPrecision(col));
        ASSERT_EQ(OCI_TIMESTAMP, OCI_ColumnGetSubType(col));

        col = OCI_ResultsetGetColumn(rs, 2);
        ASSERT_EQ(3, OCI_ColumnGetFractionalPrecision(col));
        ASSERT_EQ(OCI_TIMESTAMP_TZ, OCI_ColumnGetSubType(col));

        col = OCI_ResultsetGetColumn(rs, 3);
        ASSERT_EQ(2, OCI_ColumnGetFractionalPrecision(col));
        ASSERT_EQ(OCI_TIMESTAMP_LTZ, OCI_ColumnGetSubType(col));

        col = OCI_ResultsetGetColumn(rs, 4);
        ASSERT_EQ(4, OCI_ColumnGetLeadingPrecision(col));
        ASSERT_EQ(OCI_INTERVAL_YM, OCI_ColumnGetSubType(col));

        col = OCI_ResultsetGetColumn(rs, 5);
        ASSERT_EQ(2, OCI_ColumnGetLeadingPrecision(col));
        ASSERT_EQ(3, OCI_ColumnGetFractionalPrecision(col));
        ASSERT_EQ(OCI_INTERVAL_DS, OCI_ColumnGetSubType(col));

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(con));

        ExecDML(OCI_TEXT("DROP TABLE TestColDateTypes"));
    }

    TEST(TestColumn, GetSQLTypeOnLobAndLongColumns_ReturnsTypeNames)
    {
        ExecDML(OCI_TEXT("CREATE TABLE TestColLobTypes("
                      "c_clob CLOB, c_nclob NCLOB, c_blob BLOB, c_bfile BFILE, "
                      "c_raw RAW(16), c_lraw LONG RAW, c_urowid UROWID(100))"));

        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto con = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, con);

        const auto stmt = OCI_StatementCreate(con);
        ASSERT_NE(nullptr, stmt);

        CheckColumnSqlTypes
        (
            stmt, OCI_TEXT("SELECT * FROM TestColLobTypes"),
            {
                {0, OCI_TEXT("CLOB"),            OCI_CDT_LOB},
                {1, OCI_TEXT("NCLOB"),           OCI_CDT_LOB},
                {2, OCI_TEXT("BLOB"),            OCI_CDT_LOB},
                {3, OCI_TEXT("BINARY FILE LOB"), OCI_CDT_FILE},
                {4, OCI_TEXT("RAW"),             OCI_CDT_RAW},
                {5, OCI_TEXT("LONG RAW"),        OCI_CDT_LONG},
                {6, OCI_TEXT("ROWID"),           OCI_CDT_TEXT},
            }
        );

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);

        ASSERT_EQ(OCI_CLOB, OCI_ColumnGetSubType(OCI_ResultsetGetColumn(rs, 0)));
        ASSERT_EQ(OCI_NCLOB, OCI_ColumnGetSubType(OCI_ResultsetGetColumn(rs, 1)));
        ASSERT_EQ(OCI_BLOB, OCI_ColumnGetSubType(OCI_ResultsetGetColumn(rs, 2)));
        ASSERT_EQ(OCI_BFILE, OCI_ColumnGetSubType(OCI_ResultsetGetColumn(rs, 3)));
        ASSERT_EQ(OCI_BLONG, OCI_ColumnGetSubType(OCI_ResultsetGetColumn(rs, 5)));

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(con));

        ExecDML(OCI_TEXT("DROP TABLE TestColLobTypes"));
    }

    TEST(TestColumn, DescribeXmlTypeColumn_ReturnsXmlTypeInfo)
    {
        ExecDML(OCI_TEXT("CREATE TABLE TestColXml(id NUMBER, c_xml XMLTYPE)"));

        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto con = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, con);

        const auto stmt = OCI_StatementCreate(con);
        ASSERT_NE(nullptr, stmt);

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("SELECT c_xml FROM TestColXml")));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);

        const auto col = OCI_ResultsetGetColumn(rs, 0);
        ASSERT_NE(nullptr, col);
        ASSERT_EQ(OCI_CDT_XMLTYPE, OCI_ColumnGetType(col));
        ASSERT_EQ(String(OCI_TEXT("XMLTYPE")), String(OCI_ColumnGetSqlType(col)));

        OCI_Char buffer[OCI_SIZE_BUFFER];
        ASSERT_GT(OCI_ColumnGetFullSqlType(col, buffer, sizeof(buffer) / sizeof(OCI_Char)), 0u);
        ASSERT_EQ(String(OCI_TEXT("XMLTYPE")), String(buffer));

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(con));

        ExecDML(OCI_TEXT("DROP TABLE TestColXml"));
    }

    TEST(TestColumn, FlagsOnGeneratedColumns_ReportIdentityAndVirtual)
    {
        ExecDML(OCI_TEXT("CREATE TABLE TestColProps("
                      "c_ident NUMBER GENERATED ALWAYS AS IDENTITY, "
                      "c_base NUMBER, "
                      "c_gen NUMBER GENERATED ALWAYS AS (c_base * 10) VIRTUAL)"));
        ExecDML(OCI_TEXT("CREATE TABLE TestColProps2("
                      "c_ident_null NUMBER GENERATED BY DEFAULT ON NULL AS IDENTITY, "
                      "c_base NUMBER)"));

        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto con = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, con);

        const auto stmt = OCI_StatementCreate(con);
        ASSERT_NE(nullptr, stmt);

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("SELECT * FROM TestColProps")));

        auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);

        auto col = OCI_ResultsetGetColumn(rs, 0);
        ASSERT_TRUE(OCI_ColumnGetPropertyFlags(col) & OCI_CPF_IS_IDENTITY);
        ASSERT_TRUE(OCI_ColumnGetPropertyFlags(col) & OCI_CPF_IS_GEN_ALWAYS);

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("SELECT * FROM TestColProps2")));

        rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);

        col = OCI_ResultsetGetColumn(rs, 0);
        ASSERT_TRUE(OCI_ColumnGetPropertyFlags(col) & OCI_CPF_IS_IDENTITY);
        ASSERT_TRUE(OCI_ColumnGetPropertyFlags(col) & OCI_CPF_IS_GEN_BY_DEFAULT_ON_NULL);

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(con));

        ExecDML(OCI_TEXT("DROP TABLE TestColProps"));
        ExecDML(OCI_TEXT("DROP TABLE TestColProps2"));
    }

    TEST(TestColumn, LongColumnInEachFetchMode_MapsToExpectedType)
    {
        ExecDML(OCI_TEXT("CREATE TABLE TestColLong(id NUMBER, txt LONG)"));

        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto con = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, con);

        const auto stmt = OCI_StatementCreate(con);
        ASSERT_NE(nullptr, stmt);

        /* default explicit mode maps LONG to OCI_CDT_LONG */

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("SELECT * FROM TestColLong")));

        auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);

        auto col = OCI_ResultsetGetColumn(rs, 1);
        ASSERT_NE(nullptr, col);
        ASSERT_EQ(OCI_CDT_LONG, OCI_ColumnGetType(col));
        ASSERT_EQ(OCI_CLONG, OCI_ColumnGetSubType(col));
        ASSERT_EQ(String(OCI_TEXT("LONG")), String(OCI_ColumnGetSqlType(col)));

        OCI_Char buffer[OCI_SIZE_BUFFER];
        ASSERT_GT(OCI_ColumnGetFullSqlType(col, buffer, sizeof(buffer) / sizeof(OCI_Char)), 0u);
        ASSERT_EQ(String(OCI_TEXT("LONG")), String(buffer));

        /* implicit mode maps LONG to OCI_CDT_TEXT */

        ASSERT_TRUE(OCI_StatementSetLongMode(stmt, OCI_LONG_IMPLICIT));
        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("SELECT * FROM TestColLong")));

        rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);

        col = OCI_ResultsetGetColumn(rs, 1);
        ASSERT_NE(nullptr, col);
        ASSERT_EQ(OCI_CDT_TEXT, OCI_ColumnGetType(col));

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(con));

        ExecDML(OCI_TEXT("DROP TABLE TestColLong"));
    }

    TEST(TestColumn, DescribeCursorExpressionColumn_ReturnsCursorType)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto con = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, con);

        const auto stmt = OCI_StatementCreate(con);
        ASSERT_NE(nullptr, stmt);

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("SELECT CURSOR(SELECT 1 FROM dual) FROM dual")));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);

        const auto col = OCI_ResultsetGetColumn(rs, 0);
        ASSERT_NE(nullptr, col);
        ASSERT_EQ(OCI_CDT_CURSOR, OCI_ColumnGetType(col));
        ASSERT_EQ(String(OCI_TEXT("RESULTSET")), String(OCI_ColumnGetSqlType(col)));

        OCI_Char buffer[OCI_SIZE_BUFFER];
        ASSERT_GT(OCI_ColumnGetFullSqlType(col, buffer, sizeof(buffer) / sizeof(OCI_Char)), 0u);
        ASSERT_EQ(String(OCI_TEXT("RESULTSET")), String(buffer));

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(con));
    }

    TEST(TestColumn, DescribeNamedTypeColumns_ReturnsObjectRefAndCollInfo)
    {
        ExecDML(OCI_TEXT("CREATE OR REPLACE TYPE TestColObj AS OBJECT(id NUMBER, name VARCHAR2(20))"));
        ExecDML(OCI_TEXT("CREATE OR REPLACE TYPE TestColObjTab AS TABLE OF TestColObj"));
        ExecDML(OCI_TEXT("CREATE TABLE TestColNamed(c_obj TestColObj, c_ref REF TestColObj, c_coll TestColObjTab) "
                      "NESTED TABLE c_coll STORE AS TestColNamed_st"));

        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto con = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, con);

        const auto stmt = OCI_StatementCreate(con);
        ASSERT_NE(nullptr, stmt);

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("SELECT * FROM TestColNamed")));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);

        OCI_Char buffer[OCI_SIZE_BUFFER];

        auto col = OCI_ResultsetGetColumn(rs, 0);
        ASSERT_EQ(OCI_CDT_OBJECT, OCI_ColumnGetType(col));
        ASSERT_EQ(ToUpper(String(OCI_TEXT("TestColObj"))), ToUpper(String(OCI_ColumnGetSqlType(col))));
        ASSERT_NE(nullptr, OCI_ColumnGetTypeInfo(col));
        ASSERT_GT(OCI_ColumnGetFullSqlType(col, buffer, sizeof(buffer) / sizeof(OCI_Char)), 0u);

        col = OCI_ResultsetGetColumn(rs, 1);
        ASSERT_EQ(OCI_CDT_REF, OCI_ColumnGetType(col));
        ASSERT_EQ(String(OCI_TEXT("REF")), String(OCI_ColumnGetSqlType(col)));
        ASSERT_GT(OCI_ColumnGetFullSqlType(col, buffer, sizeof(buffer) / sizeof(OCI_Char)), 0u);
        ASSERT_NE(nullptr, OCI_ColumnGetTypeInfo(col));

        col = OCI_ResultsetGetColumn(rs, 2);
        ASSERT_EQ(OCI_CDT_COLLECTION, OCI_ColumnGetType(col));
        ASSERT_EQ(ToUpper(String(OCI_TEXT("TestColObjTab"))), ToUpper(String(OCI_ColumnGetSqlType(col))));
        ASSERT_GT(OCI_ColumnGetFullSqlType(col, buffer, sizeof(buffer) / sizeof(OCI_Char)), 0u);

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(con));

        ExecDML(OCI_TEXT("DROP TABLE TestColNamed"));
        ExecDML(OCI_TEXT("DROP TYPE TestColObjTab"));
        ExecDML(OCI_TEXT("DROP TYPE TestColObj"));
    }

    TEST(TestColumn, GetSQLTypeOnOracle23Columns_ReturnsTypeNames)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        auto con = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, con);

        if (OCI_ConnectionGetVersion(con) < OCI_23_4 || OCI_EnvironmentGetOCIRuntimeVersion(env) < OCI_23_4)
        {
            ASSERT_TRUE(OCI_ConnectionFree(con));
            return;
        }
        ASSERT_TRUE(OCI_ConnectionFree(con));

        ExecDML(OCI_TEXT("CREATE TABLE TestCol23Types("
                      "c_json JSON, c_bool BOOLEAN, c_vec VECTOR(4, FLOAT32), "
                      "c_vec64 VECTOR(8, FLOAT64), c_vec8 VECTOR(16, INT8), c_vexf VECTOR, "
                      "c_text VARCHAR2(10))"));

        con = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, con);

        const auto stmt = OCI_StatementCreate(con);
        ASSERT_NE(nullptr, stmt);

        CheckColumnSqlTypes
        (
            stmt, OCI_TEXT("SELECT * FROM TestCol23Types"),
            {
                {0, OCI_TEXT("?"),              OCI_CDT_JSON},
                {1, OCI_TEXT("PL/SQL BOOLEAN"), OCI_CDT_BOOLEAN},
                {2, OCI_TEXT("VECTOR"),         OCI_CDT_VECTOR},
                {3, OCI_TEXT("VECTOR"),         OCI_CDT_VECTOR},
                {4, OCI_TEXT("VECTOR"),         OCI_CDT_VECTOR},
                {5, OCI_TEXT("VECTOR"),         OCI_CDT_VECTOR},
                {6, OCI_TEXT("VARCHAR2"),       OCI_CDT_TEXT},
            }
        );

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);

        OCI_Char buffer[OCI_SIZE_BUFFER];

        auto col = OCI_ResultsetGetColumn(rs, 2);
        ASSERT_GT(OCI_ColumnGetFullSqlType(col, buffer, sizeof(buffer) / sizeof(OCI_Char)), 0u);
        ASSERT_EQ(String(OCI_TEXT("VECTOR(4, FLOAT32)")), String(buffer));
        ASSERT_EQ(4u, OCI_ColumnGetDimension(col));

        col = OCI_ResultsetGetColumn(rs, 3);
        ASSERT_GT(OCI_ColumnGetFullSqlType(col, buffer, sizeof(buffer) / sizeof(OCI_Char)), 0u);
        ASSERT_EQ(String(OCI_TEXT("VECTOR(8, FLOAT64)")), String(buffer));

        col = OCI_ResultsetGetColumn(rs, 4);
        ASSERT_GT(OCI_ColumnGetFullSqlType(col, buffer, sizeof(buffer) / sizeof(OCI_Char)), 0u);
        ASSERT_EQ(String(OCI_TEXT("VECTOR(16, INT8)")), String(buffer));

        col = OCI_ResultsetGetColumn(rs, 5);
        ASSERT_GT(OCI_ColumnGetFullSqlType(col, buffer, sizeof(buffer) / sizeof(OCI_Char)), 0u);
        ASSERT_EQ(String(OCI_TEXT("VECTOR(*, *)")), String(buffer));
        ASSERT_EQ(0u, OCI_ColumnGetDimension(col));

        col = OCI_ResultsetGetColumn(rs, 6);
        ASSERT_NE(OCI_CCI_NONE, OCI_ColumnGetCollationID(col));

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(con));

        ExecDML(OCI_TEXT("DROP TABLE TestCol23Types"));
    }



    TEST(TestColumn, GetStructOnTypedColumns_FillsStructFields)
    {
        ExecDML(OCI_TEXT("CREATE TABLE TestColStruct(id NUMBER, fval BINARY_FLOAT, dval BINARY_DOUBLE)"));
        ExecDML(OCI_TEXT("INSERT INTO TestColStruct VALUES(1, 1.5, 2.5)"));

        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto con = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, con);

        const auto stmt = OCI_StatementCreate(con);
        ASSERT_NE(nullptr, stmt);

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("SELECT * FROM TestColStruct")));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);

        ASSERT_TRUE(OCI_ResultsetSetStructNumericType(rs, 0, OCI_NUM_INT32));

        struct Row { OCI_Int64 id; OCI_Float fval; OCI_Double dval; };
        struct RowInd { OCI_Boolean id; OCI_Boolean fval; OCI_Boolean dval; };

        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));

        Row    row{};
        RowInd ind{};

        ASSERT_TRUE(OCI_ResultsetGetStruct(rs, &row, &ind));
        ASSERT_TRUE(ind.id);
        ASSERT_EQ(1, row.id);

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(con));

        ExecDML(OCI_TEXT("DROP TABLE TestColStruct"));
    }

    /* --- public-API coverage of the dropped OcilibColumn* internals
       (OcilibColumnMapInfo / OcilibColumnGetAttributeInfo /
       OcilibColumnGetSqlType / OcilibColumnGetFullSqlType /
       OcilibColumnVectorFormat / OcilibColumnAllocate /
       OcilibColumnDescribe): describe a table and walk every column getter
       on the describe'd columns --- */

    /* -------------------------------------------------------------------------
       Parameterized: per-column attribute getter returns sane value per getter
       ------------------------------------------------------------------------- */

    struct ColAttrCase
    {
        const char* name;
        void (*run)(OCI_Column*);
    };

    void PrintTo(const ColAttrCase& c, std::ostream* os) { *os << c.name; }

    static void ColAttrName(OCI_Column* c)        { EXPECT_NE(nullptr, OCI_ColumnGetName(c)); }
    static void ColAttrSqlType(OCI_Column* c)     { EXPECT_NE(nullptr, OCI_ColumnGetSqlType(c)); }
    static void ColAttrType(OCI_Column* c)        { EXPECT_NE(0u, OCI_ColumnGetType(c)); }
    static void ColAttrCharset(OCI_Column* c)     { EXPECT_GE((OCI_Int32)OCI_ColumnGetCharsetForm(c), 0); }
    static void ColAttrSize(OCI_Column* c)        { EXPECT_GE((OCI_Int64)OCI_ColumnGetSize(c), 0); }
    static void ColAttrScale(OCI_Column* c)       { EXPECT_GE((OCI_Int32)OCI_ColumnGetScale(c), -127); }
    static void ColAttrPrecision(OCI_Column* c)   { EXPECT_GE((OCI_Int32)OCI_ColumnGetPrecision(c), -1); }
    static void ColAttrFracPrec(OCI_Column* c)    { EXPECT_GE((OCI_Int32)OCI_ColumnGetFractionalPrecision(c), -1); }
    static void ColAttrLeadPrec(OCI_Column* c)    { EXPECT_GE((OCI_Int32)OCI_ColumnGetLeadingPrecision(c), -1); }
    static void ColAttrNullable(OCI_Column* c)    { EXPECT_GE((OCI_Int32)OCI_ColumnGetNullable(c), 0); }
    static void ColAttrCharUsed(OCI_Column* c)    { EXPECT_GE((OCI_Int32)OCI_ColumnGetCharUsed(c), 0); }
    static void ColAttrPropFlags(OCI_Column* c)   { EXPECT_GE((OCI_Int32)OCI_ColumnGetPropertyFlags(c), 0); }
    static void ColAttrCollation(OCI_Column* c)   { EXPECT_GE((OCI_Int32)OCI_ColumnGetCollationID(c), 0); }
    static void ColAttrDimension(OCI_Column* c)   { EXPECT_GE((OCI_Int32)OCI_ColumnGetDimension(c), 0); }
    static void ColAttrFullType(OCI_Column* c)
    {
        OCI_Char buf[128] = { 0 };
        EXPECT_GE((OCI_Int32)OCI_ColumnGetFullSqlType(c, buf, (OCI_UInt32)(sizeof(buf) / sizeof(OCI_Char))), 0);
    }
    static void ColAttrSubType(OCI_Column* c)     { EXPECT_GE((OCI_Int32)OCI_ColumnGetSubType(c), 0); }

    class TestColAttr : public ::testing::TestWithParam<ColAttrCase>
    {
    protected:
        OCI_Connection* conn = nullptr;
        OCI_Statement* stmt = nullptr;
        OCI_Resultset* rs = nullptr;

        void SetUp() override
        {
            conn = OCI_ConnectionCreate(GetEnvironment(nullptr), DBS, USR, PWD, OCI_SESSION_DEFAULT);
            ASSERT_NE(nullptr, conn);
            stmt = OCI_StatementCreate(conn);
            ASSERT_NE(nullptr, stmt);
            ASSERT_TRUE(OCI_StatementDescribe(stmt, OCI_TEXT("select * from TestColMapTbl")));
            rs = OCI_StatementGetResultset(stmt);
            ASSERT_NE(nullptr, rs);
            ASSERT_EQ(FeatureAvailableCaps(OCI_FEATURE_VECTOR) ? 10u : 9u,
                      OCI_ResultsetGetColumnCount(rs));
        }

        void TearDown() override
        {
            if (stmt) OCI_StatementFree(stmt);
            if (conn) OCI_ConnectionFree(conn);
        }

    public:
        static void SetUpTestCase()
        {
            ExecDML(OCI_TEXT("drop table TestColMapTbl"));
            /* the vec column exists only on client+server >= 23.4 */
            ExecDML(FeatureAvailableCaps(OCI_FEATURE_VECTOR)
                ? OCI_TEXT("create table TestColMapTbl (num number(10,2), str varchar2(30), rawc raw(8), dt date, cl clob, bl blob, ts timestamp, iv interval day to second, rowid_col rowid, vec vector)")
                : OCI_TEXT("create table TestColMapTbl (num number(10,2), str varchar2(30), rawc raw(8), dt date, cl clob, bl blob, ts timestamp, iv interval day to second, rowid_col rowid)"));
        }

        static void TearDownTestCase()
        {
            ExecDML(OCI_TEXT("drop table TestColMapTbl"));
        }
    };

    TEST_P(TestColAttr, GetterOnEachColumn_ReturnsSaneValue)
    {
        for (OCI_UInt32 i = 0; i < OCI_ResultsetGetColumnCount(rs); ++i)
        {
            const auto col = OCI_ResultsetGetColumn(rs, i);
            ASSERT_NE(nullptr, col);
            GetParam().run(col);
        }
    }

    INSTANTIATE_TEST_CASE_P(ColAttr, TestColAttr,
        ::testing::Values(
            ColAttrCase{ "Name",            ColAttrName },
            ColAttrCase{ "SQLType",         ColAttrSqlType },
            ColAttrCase{ "Type",            ColAttrType },
            ColAttrCase{ "CharsetForm",     ColAttrCharset },
            ColAttrCase{ "Size",            ColAttrSize },
            ColAttrCase{ "Scale",           ColAttrScale },
            ColAttrCase{ "Precision",       ColAttrPrecision },
            ColAttrCase{ "FractionalPrec",  ColAttrFracPrec },
            ColAttrCase{ "LeadingPrec",     ColAttrLeadPrec },
            ColAttrCase{ "Nullable",        ColAttrNullable },
            ColAttrCase{ "CharUsed",        ColAttrCharUsed },
            ColAttrCase{ "PropertyFlags",   ColAttrPropFlags },
            ColAttrCase{ "CollationID",     ColAttrCollation },
            ColAttrCase{ "Dimension",       ColAttrDimension },
            ColAttrCase{ "FullSQLType",     ColAttrFullType },
            ColAttrCase{ "SubType",         ColAttrSubType }));

    class TestColumnNullArgs : public ::testing::TestWithParam<NullArgCase> {};

    TEST_P(TestColumnNullArgs, CalledWithNullHandle_ReturnsFailure)
    {
        RunNullArgCase(GetParam());
    }

    INSTANTIATE_TEST_CASE_P(NullArgs, TestColumnNullArgs,
        ::testing::ValuesIn(NullArgCases
        {
            { "ColumnGetCharUsed", [] { return !OCI_ColumnGetCharUsed(nullptr); } },
            { "ColumnGetCharsetForm", [] { return OCI_CSF_NONE == OCI_ColumnGetCharsetForm(nullptr); } },
            { "ColumnGetCollationID", [] { return OCI_CCI_NONE == OCI_ColumnGetCollationID(nullptr); } },
            { "ColumnGetDimension", [] { return 0 == OCI_ColumnGetDimension(nullptr); } },
            { "ColumnGetFractionalPrecision", [] { return 0 == OCI_ColumnGetFractionalPrecision(nullptr); } },
            { "ColumnGetFullSQLType", [] { return 0 == OCI_ColumnGetFullSqlType(nullptr, NullArgText(), 1); } },
            { "ColumnGetLeadingPrecision", [] { return 0 == OCI_ColumnGetLeadingPrecision(nullptr); } },
            { "ColumnGetName", [] { return nullptr == OCI_ColumnGetName(nullptr); } },
            { "ColumnGetNullable", [] { return !OCI_ColumnGetNullable(nullptr); } },
            { "ColumnGetPrecision", [] { return 0 == OCI_ColumnGetPrecision(nullptr); } },
            { "ColumnGetPropertyFlags", [] { return 0 == OCI_ColumnGetPropertyFlags(nullptr); } },
            { "ColumnGetSQLType", [] { return nullptr == OCI_ColumnGetSqlType(nullptr); } },
            { "ColumnGetScale", [] { return 0 == OCI_ColumnGetScale(nullptr); } },
            { "ColumnGetSize", [] { return 0 == OCI_ColumnGetSize(nullptr); } },
            { "ColumnGetSubType", [] { return OCI_UNKNOWN == OCI_ColumnGetSubType(nullptr); } },
            { "ColumnGetType", [] { return OCI_UNKNOWN == OCI_ColumnGetType(nullptr); } },
            { "ColumnGetTypeInfo", [] { return nullptr == OCI_ColumnGetTypeInfo(nullptr); } },
            { "ColumnHasJsonSchema", [] { return !OCI_ColumnHasJsonSchema(nullptr); } },
            { "ColumnIsVectorSparse", [] { return !OCI_ColumnIsVectorSparse(nullptr); } },
        }));

}
