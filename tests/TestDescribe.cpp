#include "ocilib_tests.h"

namespace TestCApi
{
    void CheckColumnType
    (
        OCI_Int32 index,
        OCI_TypeInfo* typinf,
        const String& name,
        const String& typeName,
        OCI_UInt32 type
    )
    {
        const auto col = OCI_TypeInfoGetColumn(typinf, index);
        ASSERT_NE(nullptr, col);

        ASSERT_EQ(name, String(OCI_ColumnGetName(col)));
        ASSERT_EQ(typeName, String(OCI_ColumnGetSqlType(col)));
        ASSERT_EQ(type, OCI_ColumnGetType(col));
    }

    TEST(TestDescribe, DescribeNamedType_ReturnsTypeInfo)
    {
        ExecDML
        (
            OCI_TEXT("create type TestDescribeSubType as OBJECT (id int, name varchar2(50))")
        );

        ExecDML
        (
            OCI_TEXT("create type TestDescribeType as object ")
            OCI_TEXT("( ")
            OCI_TEXT("    val_int  number, ")
            OCI_TEXT("    val_flt  float, ")
            OCI_TEXT("    val_str  varchar2(30), ")
            OCI_TEXT("    val_date date, ")
            OCI_TEXT("    val_tsmp timestamp, ")
            OCI_TEXT("    val_itv interval year to month, ")
            OCI_TEXT("    val_lob  clob, ")
            OCI_TEXT("    val_file bfile, ")
            OCI_TEXT("    val_raw  raw(10), ")
            OCI_TEXT("    val_obj  TestDescribeSubType")
            OCI_TEXT(")")
        );

        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, conn);

        const auto typinf = OCI_TypeInfoGet(conn, OCI_TEXT("TestDescribeType"), OCI_TIF_TYPE);
        ASSERT_NE(nullptr, typinf);

        const OCI_Int32 typepPropCount = 10;

        ASSERT_EQ(typepPropCount, OCI_TypeInfoGetColumnCount(typinf));

        CheckColumnType(0, typinf, OCI_TEXT("VAL_INT"), OCI_TEXT("NUMBER"), OCI_CDT_NUMERIC);
        CheckColumnType(1, typinf, OCI_TEXT("VAL_FLT"), OCI_TEXT("FLOAT"), OCI_CDT_NUMERIC);
        CheckColumnType(2, typinf, OCI_TEXT("VAL_STR"), OCI_TEXT("VARCHAR2"), OCI_CDT_TEXT);
        CheckColumnType(3, typinf, OCI_TEXT("VAL_DATE"), OCI_TEXT("DATE"), OCI_CDT_DATETIME);
        CheckColumnType(4, typinf, OCI_TEXT("VAL_TSMP"), OCI_TEXT("TIMESTAMP"), OCI_CDT_TIMESTAMP);
        CheckColumnType(5, typinf, OCI_TEXT("VAL_ITV"), OCI_TEXT("INTERVAL YEAR TO MONTH"), OCI_CDT_INTERVAL);
        CheckColumnType(6, typinf, OCI_TEXT("VAL_LOB"), OCI_TEXT("CLOB"), OCI_CDT_LOB);
        CheckColumnType(7, typinf, OCI_TEXT("VAL_FILE"), OCI_TEXT("BINARY FILE LOB"), OCI_CDT_FILE);
        CheckColumnType(8, typinf, OCI_TEXT("VAL_RAW"), OCI_TEXT("RAW"), OCI_CDT_RAW);
        CheckColumnType(9, typinf, OCI_TEXT("VAL_OBJ"), OCI_TEXT("TESTDESCRIBESUBTYPE"), OCI_CDT_OBJECT);

        ASSERT_TRUE(OCI_ConnectionFree(conn));

        ExecDML(OCI_TEXT("drop type TestDescribeType"));
        ExecDML(OCI_TEXT("drop type TestDescribeSubType"));
    }


    TEST(TestDescribe, DescribeTable_ReturnsColumns)
    {
        ExecDML
        (
            OCI_TEXT("create type TestDescribeTableSubType as OBJECT (id int, name varchar2(50))")
        );

        ExecDML
        (
            OCI_TEXT("create table TestDescribeTable ")
            OCI_TEXT("( ")
            OCI_TEXT("    val_int  number NOT NULL, ")
            OCI_TEXT("    val_flt  float, ")
            OCI_TEXT("    val_str  varchar2(30), ")
            OCI_TEXT("    val_date date, ")
            OCI_TEXT("    val_tsmp timestamp, ")
            OCI_TEXT("    val_itv interval year to month, ")
            OCI_TEXT("    val_lob  clob, ")
            OCI_TEXT("    val_file bfile, ")
            OCI_TEXT("    val_raw  raw(10), ")
            OCI_TEXT("    val_obj  TestDescribeTableSubType")
            OCI_TEXT(")")
        );

        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, conn);

        const auto typinf = OCI_TypeInfoGet(conn, OCI_TEXT("TestDescribeTable"), OCI_TIF_TABLE);
        ASSERT_NE(nullptr, typinf);

        const OCI_Int32 typepPropCount = 10;

        ASSERT_EQ(typepPropCount, OCI_TypeInfoGetColumnCount(typinf));

        CheckColumnType(0, typinf, OCI_TEXT("VAL_INT"), OCI_TEXT("NUMBER"), OCI_CDT_NUMERIC);
        CheckColumnType(1, typinf, OCI_TEXT("VAL_FLT"), OCI_TEXT("FLOAT"), OCI_CDT_NUMERIC);
        CheckColumnType(2, typinf, OCI_TEXT("VAL_STR"), OCI_TEXT("VARCHAR2"), OCI_CDT_TEXT);
        CheckColumnType(3, typinf, OCI_TEXT("VAL_DATE"), OCI_TEXT("DATE"), OCI_CDT_DATETIME);
        CheckColumnType(4, typinf, OCI_TEXT("VAL_TSMP"), OCI_TEXT("TIMESTAMP"), OCI_CDT_TIMESTAMP);
        CheckColumnType(5, typinf, OCI_TEXT("VAL_ITV"), OCI_TEXT("INTERVAL YEAR TO MONTH"), OCI_CDT_INTERVAL);
        CheckColumnType(6, typinf, OCI_TEXT("VAL_LOB"), OCI_TEXT("CLOB"), OCI_CDT_LOB);
        CheckColumnType(7, typinf, OCI_TEXT("VAL_FILE"), OCI_TEXT("BINARY FILE LOB"), OCI_CDT_FILE);
        CheckColumnType(8, typinf, OCI_TEXT("VAL_RAW"), OCI_TEXT("RAW"), OCI_CDT_RAW);
        CheckColumnType(9, typinf, OCI_TEXT("VAL_OBJ"), OCI_TEXT("TESTDESCRIBETABLESUBTYPE"), OCI_CDT_OBJECT);

        const auto col1 = OCI_TypeInfoGetColumn(typinf, 0);
        ASSERT_NE(nullptr, col1);
        ASSERT_EQ(FALSE, OCI_ColumnGetNullable(col1));

        const auto col2 = OCI_TypeInfoGetColumn(typinf, 1);
        ASSERT_NE(nullptr, col2);
        ASSERT_EQ(TRUE, OCI_ColumnGetNullable(col2));

        ASSERT_TRUE(OCI_ConnectionFree(conn));

        ExecDML(OCI_TEXT("drop type TestDescribeTableSubType"));
        ExecDML(OCI_TEXT("drop type TestDescribeTable"));
    }     
}