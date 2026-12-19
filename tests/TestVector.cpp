#include "ocilib_tests.h"
#include "TestFeatures.h"
#include "NullArgs.h"

using namespace ocilib;

static void CheckColumnFullType
(
    OCI_Int32 index,
    OCI_TypeInfo* typinf,
    const String& name,
    const String& typeName,
    OCI_UInt32 type,
    OCI_UInt32 subtype,
    OCI_UInt32 dimension
)
{
    const auto col = OCI_TypeInfoGetColumn(typinf, index);
    ASSERT_NE(nullptr, col);

    ASSERT_EQ(type, OCI_ColumnGetType(col));
    ASSERT_EQ(name, String(OCI_ColumnGetName(col)));
    ASSERT_EQ(subtype, OCI_ColumnGetSubType(col));
    ASSERT_EQ(dimension, OCI_ColumnGetDimension(col));

    OCI_Char buffer[256] = OCI_TEXT("");

    OCI_ColumnGetFullSqlType(col, buffer, 256);

    ASSERT_EQ(typeName, String(buffer));  
}

namespace TestCApi
{
    TEST(TestVector, DescribeTableVectorColumn_ReturnsVectorInfo)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_VECTOR);
        ExecDML(OCI_TEXT("DROP TABLE TestDescribeVector"));
        ExecDML
        (
            OCI_TEXT("CREATE TABLE TestDescribeVector")
            OCI_TEXT("(")
            OCI_TEXT("    v1 VECTOR,")
            OCI_TEXT("    v2 VECTOR(64, *),")
            OCI_TEXT("    v3 VECTOR(*, INT8),")
            OCI_TEXT("    v4 VECTOR(128, INT8),")
            OCI_TEXT("    v5 VECTOR(256, FLOAT32),")
            OCI_TEXT("    v6 VECTOR(256, FLOAT64),")
            OCI_TEXT("    v7 VECTOR(512, BINARY)")
            OCI_TEXT(")")
        );
     
        auto env = GetEnvironment(nullptr);
     
        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, conn);

        const auto typinf = OCI_TypeInfoGet(conn, OCI_TEXT("TestDescribeVector"), OCI_TIF_TABLE);
        ASSERT_NE(nullptr, typinf);

        CheckColumnFullType(0, typinf, OCI_TEXT("V1"), OCI_TEXT("VECTOR(*, *)"), OCI_CDT_VECTOR, OCI_VEC_FLEX, 0);
        CheckColumnFullType(1, typinf, OCI_TEXT("V2"), OCI_TEXT("VECTOR(64, *)"), OCI_CDT_VECTOR, OCI_VEC_FLEX, 64);
        CheckColumnFullType(2, typinf, OCI_TEXT("V3"), OCI_TEXT("VECTOR(*, INT8)"), OCI_CDT_VECTOR, OCI_VEC_INT8, 0);
        CheckColumnFullType(3, typinf, OCI_TEXT("V4"), OCI_TEXT("VECTOR(128, INT8)"), OCI_CDT_VECTOR, OCI_VEC_INT8, 128);
        CheckColumnFullType(4, typinf, OCI_TEXT("V5"), OCI_TEXT("VECTOR(256, FLOAT32)"), OCI_CDT_VECTOR, OCI_VEC_FLOAT32, 256);
        CheckColumnFullType(5, typinf, OCI_TEXT("V6"), OCI_TEXT("VECTOR(256, FLOAT64)"), OCI_CDT_VECTOR, OCI_VEC_FLOAT64, 256);
        CheckColumnFullType(6, typinf, OCI_TEXT("V7"), OCI_TEXT("VECTOR(512, BINARY)"), OCI_CDT_VECTOR, OCI_VEC_BINARY, 512);

        ASSERT_TRUE(OCI_TypeInfoFree(typinf));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

        ExecDML(OCI_TEXT("DROP TABLE TestDescribeVector"));
    }

    TEST(TestVector, CreateVector_ReturnsTypedVector)
    {
        SKIP_UNLESS(GetTestCaps().client_ver >= OCI_23_4, "vector descriptors require Oracle client 23.4+");
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto vect = OCI_VectorCreate(env);
        ASSERT_NE(nullptr, vect);

        ASSERT_TRUE(OCI_VectorFree(vect));

    }

    TEST(TestVector, CreateVectorWithoutConnection_ReturnsVector)
    {
        SKIP_UNLESS(GetTestCaps().client_ver >= OCI_23_4, "vector descriptors require Oracle client 23.4+");

        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto vect = OCI_VectorCreate(env);
        ASSERT_NE(nullptr, vect);
        EXPECT_EQ(env, OCI_HandleGetEnvironment(vect));

        ASSERT_TRUE(OCI_VectorFree(vect));
    }

    TEST(TestVector, ArrayCreate_ReturnsVectorArray)
    {
        SKIP_UNLESS(GetTestCaps().client_ver >= OCI_23_4, "vector descriptors require Oracle client 23.4+");
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

         const auto vects = OCI_VectorArrayCreate(env, ARRAY_SIZE);
        ASSERT_TRUE(nullptr != vects);

        for (OCI_Int32 i = 0; i < ARRAY_SIZE; i++)
        {
            ASSERT_TRUE(nullptr != vects[i]);
        }
        ASSERT_TRUE(OCI_VectorArrayFree(vects));

    }

    TEST(TestVector, SetValueOnVector_StoresValues)
    {
        SKIP_UNLESS(GetTestCaps().client_ver >= OCI_23_4, "vector descriptors require Oracle client 23.4+");
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto vect = OCI_VectorCreate(env);
        ASSERT_NE(nullptr, vect);

        char values1[4] = { 1, 3, 2, 4 };
        char values2[4] = { 0, 0, 0, 0 };

        OCI_UInt32 dimensions1 = 4;
        OCI_UInt32 format1 = OCI_VEC_INT8;

        ASSERT_TRUE(OCI_VectorSetValues(vect, format1, dimensions1, values1));

        OCI_UInt32 dimensions2 = 0;
        OCI_UInt32 format2 = OCI_VEC_FLEX;

        ASSERT_TRUE(OCI_VectorGetInfo(vect, &format2, &dimensions2));

        ASSERT_EQ(dimensions1, dimensions2);
        ASSERT_EQ(format1, format2);

        ASSERT_TRUE(OCI_VectorGetValues(vect, values2));

        for (OCI_Int32 i = 0; i < 4; i++)
        {
            ASSERT_EQ(values1[i], values2[i]);
        }

        ASSERT_TRUE(OCI_VectorFree(vect));

    }

    TEST(TestVector, GetValuesSizeOnDenseFormats_ReturnsPackedStorageSize)
    {
        SKIP_UNLESS(GetTestCaps().client_ver >= OCI_23_5, "binary vector descriptors require Oracle client 23.5+");

        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto vect = OCI_VectorCreate(env);
        ASSERT_NE(nullptr, vect);

        char      int8_values[5]    = {};
        OCI_Float float32_values[5] = {};
        OCI_Double float64_values[5] = {};
        unsigned char binary_values[2] = {};

        ASSERT_TRUE(OCI_VectorSetValues(vect, OCI_VEC_INT8, 5, int8_values));
        EXPECT_EQ(5, OCI_VectorGetValuesSize(vect));

        ASSERT_TRUE(OCI_VectorSetValues(vect, OCI_VEC_FLOAT32, 5, float32_values));
        EXPECT_EQ(20, OCI_VectorGetValuesSize(vect));

        ASSERT_TRUE(OCI_VectorSetValues(vect, OCI_VEC_FLOAT64, 5, float64_values));
        EXPECT_EQ(40, OCI_VectorGetValuesSize(vect));

        ASSERT_TRUE(OCI_VectorSetValues(vect, OCI_VEC_BINARY, 16, binary_values));
        EXPECT_EQ(2, OCI_VectorGetValuesSize(vect));

        ASSERT_TRUE(OCI_VectorFree(vect));
    }

    TEST(TestVector, BinaryVectorFromText_UsesPackedMostSignificantBitFirstLayout)
    {
        SKIP_UNLESS(GetTestCaps().client_ver >= OCI_23_5, "binary vector descriptors require Oracle client 23.5+");

        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto vect = OCI_VectorCreate(env);
        ASSERT_NE(nullptr, vect);

        unsigned char values[2] = {};

        ASSERT_TRUE(OCI_VectorFromText(vect, OCI_TEXT("[128,0]"), 0, OCI_VEC_BINARY, 16));
        ASSERT_EQ(2, OCI_VectorGetValuesSize(vect));
        ASSERT_TRUE(OCI_VectorGetValues(vect, values));
        EXPECT_EQ(0x80, values[0]);
        EXPECT_EQ(0x00, values[1]);

        ASSERT_TRUE(OCI_VectorFromText(vect, OCI_TEXT("[0,1]"), 0, OCI_VEC_BINARY, 16));
        ASSERT_TRUE(OCI_VectorGetValues(vect, values));
        EXPECT_EQ(0x00, values[0]);
        EXPECT_EQ(0x01, values[1]);

        ASSERT_TRUE(OCI_VectorFree(vect));
    }

    TEST(TestVector, SetSparseValuesWithBinaryFormat_Fails)
    {
        SKIP_UNLESS(GetTestCaps().client_ver >= OCI_23_7, "sparse vector descriptors require Oracle client 23.7+");

        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto vect = OCI_VectorCreate(env);
        ASSERT_NE(nullptr, vect);

        OCI_UInt32 indices[1] = { 0 };
        unsigned char values[1] = { 0x80 };

        EXPECT_FALSE(OCI_VectorSetSparseValues(vect, OCI_VEC_BINARY, 8, 1, indices, values));

        ASSERT_TRUE(OCI_VectorFree(vect));
    }

    TEST(TestVector, ToTextOnVector_RendersValues)
    {
        SKIP_UNLESS(GetTestCaps().client_ver >= OCI_23_4, "vector descriptors require Oracle client 23.4+");
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        SKIP_VECTOR_TEXT_IF_TRUNCATING(env);

        const auto vect = OCI_VectorCreate(env);
        ASSERT_NE(nullptr, vect);

        char values[4] = { 1, 3, 2, 4 };

        ASSERT_TRUE(OCI_VectorSetValues(vect, OCI_VEC_INT8, 4, values));

        OCI_Size size = 0;
        ASSERT_TRUE(OCI_VectorToText(vect, nullptr, &size));

        auto buffer = new OCI_Char[size+1];
        size += 1;
        ASSERT_TRUE(OCI_VectorToText(vect, buffer, &size));
        ASSERT_EQ(9u, size);

        ASSERT_EQ(String(OCI_TEXT("[1,3,2,4]")), String(buffer));

        delete[] buffer;
    
        ASSERT_TRUE(OCI_VectorFree(vect));

    }

    TEST(TestVector, ToTextOnFloat64Vector_SizeQueryIsLargeEnough)
    {
        SKIP_UNLESS(GetTestCaps().client_ver >= OCI_23_4, "vector descriptors require Oracle client 23.4+");
        /* the size returned by a NULL buffer query must be large enough for
           OCIVectorToText to succeed, including for long FLOAT64 values */

        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        SKIP_VECTOR_TEXT_IF_TRUNCATING(env);

        const auto vect = OCI_VectorCreate(env);
        ASSERT_NE(nullptr, vect);

        OCI_Double values1[8] = { -1.1, -2.2, -3.3, -4.4, -5.5, -6.6, -7.7, -8.8 };

        ASSERT_TRUE(OCI_VectorSetValues(vect, OCI_VEC_FLOAT64, 8, values1));

        OCI_Size size = 0;
        ASSERT_TRUE(OCI_VectorToText(vect, nullptr, &size));
        ASSERT_GT(size, 0u);

        std::vector<OCI_Char> buffer(size + 1);
        size += 1;
        ASSERT_TRUE(OCI_VectorToText(vect, buffer.data(), &size));

        const String text(buffer.data());
        ASSERT_EQ(text.size(), static_cast<size_t>(size));

        const auto vect2 = OCI_VectorCreate(env);
        ASSERT_NE(nullptr, vect2);

        ASSERT_TRUE(OCI_VectorFromText(vect2, text.c_str(), 0, OCI_VEC_FLOAT64, 8));

        OCI_Double values2[8] = { 0 };
        ASSERT_TRUE(OCI_VectorGetValues(vect2, values2));

        for (int i = 0; i < 8; i++)
        {
            ASSERT_DOUBLE_EQ(values1[i], values2[i]);
        }

        ASSERT_TRUE(OCI_VectorFree(vect2));

        ASSERT_TRUE(OCI_VectorFree(vect));
    }

    TEST(TestVector, FromTextOnVector_ParsesValues)
    {
        SKIP_UNLESS(GetTestCaps().client_ver >= OCI_23_4, "vector descriptors require Oracle client 23.4+");
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto vect = OCI_VectorCreate(env);
        ASSERT_NE(nullptr, vect);

        ASSERT_TRUE(OCI_VectorFromText(vect, OCI_TEXT("[1.1,2.2,3.3,4.4]"), 0,  OCI_VEC_FLOAT32,  4));
        
        OCI_UInt32 dimensions = 0;
        OCI_UInt32 format = OCI_VEC_FLEX;

        ASSERT_TRUE(OCI_VectorGetInfo(vect, &format, &dimensions));

        ASSERT_EQ(4, dimensions);
        ASSERT_EQ(OCI_VEC_FLOAT32, format);

        OCI_Float values[4] = { 1.1f,2.2f,3.3f,4.4f };
        ASSERT_TRUE(OCI_VectorGetValues(vect, values));

        ASSERT_FLOAT_EQ(1.1f, values[0]);        
        ASSERT_FLOAT_EQ(2.2f, values[1]);
        ASSERT_FLOAT_EQ(3.3f, values[2]);
        ASSERT_FLOAT_EQ(4.4f, values[3]);


        ASSERT_TRUE(OCI_VectorFree(vect));

    }

    TEST(TestVector, BindVectorOnInsert_BindsValues)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_VECTOR);
        ExecDML(OCI_TEXT("CREATE TABLE TestBindVector (value VECTOR(*, FLOAT32))"));

        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, conn);

        auto vect = OCI_VectorCreate(env);
        ASSERT_NE(nullptr, vect);

        char values1[4] = { 1, 3, 2, 4 };

        ASSERT_TRUE(OCI_VectorSetValues(vect, OCI_VEC_INT8, 4, values1));

        const auto stmt = OCI_StatementCreate(conn);
        ASSERT_NE(nullptr, stmt);

        ASSERT_TRUE(OCI_StatementPrepare(stmt, OCI_TEXT("INSERT INTO TestBindVector values(:v)")));
        ASSERT_NE(nullptr, OCI_StatementBindVector(stmt, OCI_TEXT(":v"), vect, OCI_BDM_IN));
        ASSERT_TRUE(OCI_StatementExecutePrepared(stmt));
    
        ASSERT_TRUE(OCI_VectorFree(vect));

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("select value from TestBindVector")));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);

        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));

        vect = OCI_ResultsetGetVector(rs, 0);
        ASSERT_NE(nullptr, vect);

        OCI_UInt32 dimensions = 0;
        OCI_UInt32 format = OCI_VEC_FLEX;

        ASSERT_TRUE(OCI_VectorGetInfo(vect, &format, &dimensions));
        ASSERT_EQ(OCI_VEC_FLOAT32, format);
        ASSERT_EQ(4, dimensions);
    
        OCI_Float values2[4];

        ASSERT_TRUE(OCI_VectorGetValues(vect, values2));
    
        ASSERT_FLOAT_EQ(values1[0], values2[0]);        
        ASSERT_FLOAT_EQ(values1[1], values2[1]);
        ASSERT_FLOAT_EQ(values1[2], values2[2]);
        ASSERT_FLOAT_EQ(values1[3], values2[3]);

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

        ExecDML(OCI_TEXT("DROP TABLE  TestBindVector"));
    }

    TEST(TestVector, FetchVectorColumn_ReturnsVector)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_VECTOR);
        ExecDML(OCI_TEXT("CREATE TABLE TestFetchVector (value VECTOR(*, FLOAT32))"));
        ExecDML(OCI_TEXT("INSERT INTO TestFetchVector values('[1.1, 2.2, 3.3, 4.4]')"));

        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, conn);

        const auto stmt = OCI_StatementCreate(conn);
        ASSERT_NE(nullptr, stmt);

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("select value from TestFetchVector")));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);

        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));

        auto vect = OCI_ResultsetGetVector(rs, 0);
        ASSERT_NE(nullptr, vect);

        OCI_UInt32 dimensions = 0;
        OCI_UInt32 format = OCI_VEC_FLEX;

        ASSERT_TRUE(OCI_VectorGetInfo(vect, &format, &dimensions));
        ASSERT_EQ(OCI_VEC_FLOAT32, format);
        ASSERT_EQ(4, dimensions);
    
        OCI_Float values[4];

        ASSERT_TRUE(OCI_VectorGetValues(vect, values));
    
        ASSERT_FLOAT_EQ(1.1f, values[0]);        
        ASSERT_FLOAT_EQ(2.2f, values[1]);
        ASSERT_FLOAT_EQ(3.3f, values[2]);
        ASSERT_FLOAT_EQ(4.4f, values[3]);

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

        ExecDML(OCI_TEXT("DROP TABLE  TestFetchVector"));
    }

    TEST(TestVector, FetchVectorAsString_ReturnsText)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_VECTOR);

        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        SKIP_VECTOR_TEXT_IF_TRUNCATING(env);

        ExecDML(OCI_TEXT("CREATE TABLE TestFetchVectorAsString (value VECTOR(*, INT8))"));
        ExecDML(OCI_TEXT("INSERT INTO TestFetchVectorAsString values('[1, 2, 3, 4]')"));

        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, conn);

        const auto stmt = OCI_StatementCreate(conn);
        ASSERT_NE(nullptr, stmt);

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("select value from TestFetchVectorAsString")));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);

        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));

        auto str = OCI_ResultsetGetString(rs, 0);

        ASSERT_EQ(String(OCI_TEXT("[1,2,3,4]")), String(str));

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

        ExecDML(OCI_TEXT("DROP TABLE  TestFetchVectorAsString"));
    }

    TEST(TestVector, RegisterVectorOnReturningInto_ReturnsVector)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_VECTOR);
        auto env0 = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env0);
        SKIP_VECTOR_TEXT_IF_TRUNCATING(env0);
         ExecDML(OCI_TEXT("CREATE TABLE TestRegisterVector (code int, value VECTOR(*, INT8))"));
        ExecDML(OCI_TEXT("TRUNCATE TABLE TestRegisterVector"));
        ExecDML(OCI_TEXT("INSERT INTO TestRegisterVector values(1, '[1, 2, 3, 4]')"));

        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, conn);

        const auto stmt = OCI_StatementCreate(conn);
        ASSERT_NE(nullptr, stmt);

        ASSERT_TRUE(OCI_StatementPrepare(stmt, OCI_TEXT("update TestRegisterVector set code = 2 returning value into :value")));
        ASSERT_TRUE(OCI_StatementRegisterVector(stmt, OCI_TEXT(":value")));
        ASSERT_TRUE(OCI_StatementExecutePrepared(stmt));

        auto rslt = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rslt);

          ASSERT_TRUE(OCI_ResultsetFetchNext(rslt));

        auto str = OCI_ResultsetGetString(rslt, 0);

        ASSERT_EQ(String(OCI_TEXT("[1,2,3,4]")), str);

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

        ExecDML(OCI_TEXT("DROP TABLE TestRegisterVector"));
    }

    TEST(TestVector, Create_PreClient23_4_Fails)
    {
        /* vector descriptors require a 23.4+ Oracle client */

        const auto env = GetSpecificEnvironment(nullptr, OCI_12_1);
        ASSERT_NE(nullptr, env);

        ASSERT_EQ(nullptr, OCI_VectorCreate(env));

        const auto err = OCI_GetLastError();
        ASSERT_NE(nullptr, err);
        EXPECT_EQ(OCI_ERR_NOT_AVAILABLE, OCI_ErrorGetCode(err));

        ASSERT_TRUE(OCI_EnvironmentFree(env));
    }

    TEST(TestVector, Create_PreServer23_4_SucceedsLocally)
    {
        SKIP_UNLESS(GetTestCaps().client_ver >= OCI_23_4, "requires Oracle client 23.4+");
        SKIP_UNLESS(GetTestCaps().server_ver < OCI_23_4, "requires a pre-23.4 server");

        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto vect = OCI_VectorCreate(env);
        ASSERT_NE(nullptr, vect);

        ASSERT_TRUE(OCI_VectorFree(vect));
    }

    TEST(TestVector, BindVector_PreServer23_4_Fails)
    {
        SKIP_UNLESS(GetTestCaps().client_ver >= OCI_23_4, "requires Oracle client 23.4+");
        SKIP_UNLESS(GetTestCaps().server_ver < OCI_23_4, "requires a pre-23.4 server");

        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, conn);

        const auto vect = OCI_VectorCreate(env);
        ASSERT_NE(nullptr, vect);

        const auto stmt = OCI_StatementCreate(conn);
        ASSERT_NE(nullptr, stmt);
        ASSERT_TRUE(OCI_StatementPrepare(stmt, OCI_TEXT("begin null; end;")));

        EXPECT_EQ(nullptr, OCI_StatementBindVector(stmt, OCI_TEXT(":v"), vect, OCI_BDM_IN));

        const auto err = OCI_GetLastError();
        EXPECT_NE(nullptr, err);
        EXPECT_EQ(OCI_ERR_NOT_AVAILABLE, OCI_ErrorGetCode(err));

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_VectorFree(vect));
        ASSERT_TRUE(OCI_ConnectionFree(conn));
    }

    /* sparse vectors require both client and server >= Oracle 23.7 */

    static bool IsSparseVectorSupported(OCI_Environment* env, OCI_Connection* conn)
    {
        return OCI_EnvironmentGetOCIRuntimeVersion(env) >= OCI_23_7 &&
               OCI_ConnectionGetVersion(conn) >= OCI_23_7;
    }

    TEST(TestVector, IsSparseOnDenseVector_ReturnsFalse)
    {
        SKIP_UNLESS(GetTestCaps().client_ver >= OCI_23_4, "vector descriptors require Oracle client 23.4+");
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto vect = OCI_VectorCreate(env);
        ASSERT_NE(nullptr, vect);

        char values[4] = { 1, 3, 2, 4 };

        ASSERT_TRUE(OCI_VectorSetValues(vect, OCI_VEC_INT8, 4, values));

        EXPECT_FALSE(OCI_VectorIsSparse(vect));

        ASSERT_TRUE(OCI_VectorFree(vect));
    }

    TEST(TestVector, SetSparseValuesThenIsSparse_ReturnsTrue)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        SKIP_UNLESS(GetTestCaps().client_ver >= OCI_23_7, "sparse vector descriptors require Oracle client 23.7+");

        const auto vect = OCI_VectorCreate(env);
        ASSERT_NE(nullptr, vect);

        OCI_UInt32 indices[2] = { 0, 3 };
        OCI_Float  values[2]  = { 1.5f, 2.5f };

        ASSERT_TRUE(OCI_VectorSetSparseValues(vect, OCI_VEC_FLOAT32, 5, 2, indices, values));

        EXPECT_TRUE(OCI_VectorIsSparse(vect));

        OCI_UInt32 dimensions = 0;
        OCI_UInt32 format     = OCI_VEC_FLEX;

        ASSERT_TRUE(OCI_VectorGetInfo(vect, &format, &dimensions));
        EXPECT_EQ(5u, dimensions);
        EXPECT_EQ(static_cast<OCI_UInt32>(OCI_VEC_FLOAT32), format);

        ASSERT_TRUE(OCI_VectorFree(vect));
    }

    TEST(TestVector, GetSparseValuesOnSparseVector_ReturnsNonZeroEntries)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        SKIP_UNLESS(GetTestCaps().client_ver >= OCI_23_7, "sparse vector descriptors require Oracle client 23.7+");

        const auto vect = OCI_VectorCreate(env);
        ASSERT_NE(nullptr, vect);

        OCI_UInt32 indices_in[2] = { 0, 3 };
        OCI_Float  values_in[2]  = { 1.5f, 2.5f };

        ASSERT_TRUE(OCI_VectorSetSparseValues(vect, OCI_VEC_FLOAT32, 5, 2, indices_in, values_in));

        OCI_UInt32 indices_out[5] = { 0 };
        OCI_Float  values_out[5]  = { 0.0f };
        OCI_UInt32 count          = 5;

        ASSERT_TRUE(OCI_VectorGetSparseValues(vect, indices_out, values_out, &count));

        EXPECT_EQ(2u, count);
        EXPECT_EQ(0u, indices_out[0]);
        EXPECT_EQ(3u, indices_out[1]);
        EXPECT_FLOAT_EQ(1.5f, values_out[0]);
        EXPECT_FLOAT_EQ(2.5f, values_out[1]);

        ASSERT_TRUE(OCI_VectorFree(vect));
    }

    TEST(TestVector, GetSparseValuesWithInsufficientCapacity_Fails)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        SKIP_UNLESS(GetTestCaps().client_ver >= OCI_23_7, "sparse vector descriptors require Oracle client 23.7+");

        const auto vect = OCI_VectorCreate(env);
        ASSERT_NE(nullptr, vect);

        OCI_UInt32 indices_in[2] = { 0, 3 };
        OCI_Float  values_in[2]  = { 1.5f, 2.5f };

        ASSERT_TRUE(OCI_VectorSetSparseValues(vect, OCI_VEC_FLOAT32, 5, 2, indices_in, values_in));

        OCI_UInt32 indices_out[1] = { 0 };
        OCI_Float  values_out[1]  = { 0.0f };
        OCI_UInt32 count          = 1; /* capacity < actual non-zero count */

        EXPECT_FALSE(OCI_VectorGetSparseValues(vect, indices_out, values_out, &count));

        ASSERT_TRUE(OCI_VectorFree(vect));
    }

    TEST(TestVector, SetSparseValuesWithFloat16Format_Fails)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        SKIP_UNLESS(GetTestCaps().client_ver >= OCI_23_7, "sparse vector descriptors require Oracle client 23.7+");

        const auto vect = OCI_VectorCreate(env);
        ASSERT_NE(nullptr, vect);

        OCI_UInt32 indices[1] = { 1 };
        OCI_Float  values[1]  = { 1.5f };

        /* FLOAT16 is not a valid format for sparse vectors */

        EXPECT_FALSE(OCI_VectorSetSparseValues(vect, OCI_VEC_FLOAT16, 1, 1, indices, values));

        ASSERT_TRUE(OCI_VectorFree(vect));
    }

    TEST(TestVector, DescribeSparseVectorColumn_ReportsSparseFlag)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_VECTOR);
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, conn);

        if (!IsSparseVectorSupported(env, conn))
        {
            ASSERT_TRUE(OCI_ConnectionFree(conn));
            return; /* sparse vectors require Oracle 23.7+ */
        }

        ExecDML(OCI_TEXT("CREATE TABLE TestDescribeSparseVector (value VECTOR(8, FLOAT32, SPARSE))"));

        const auto typinf = OCI_TypeInfoGet(conn, OCI_TEXT("TestDescribeSparseVector"), OCI_TIF_TABLE);
        ASSERT_NE(nullptr, typinf);

        CheckColumnFullType(0, typinf, OCI_TEXT("VALUE"), OCI_TEXT("VECTOR(8, FLOAT32, SPARSE)"),
                            OCI_CDT_VECTOR, OCI_VEC_FLOAT32, 8);

        const auto col = OCI_TypeInfoGetColumn(typinf, 0);
        ASSERT_NE(nullptr, col);

        EXPECT_TRUE(OCI_ColumnIsVectorSparse(col));

        ASSERT_TRUE(OCI_TypeInfoFree(typinf));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

        ExecDML(OCI_TEXT("DROP TABLE TestDescribeSparseVector"));
    }

    TEST(TestVector, BindSparseVectorOnInsert_PreservesSparseStorage)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_VECTOR);
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, conn);

        if (!IsSparseVectorSupported(env, conn))
        {
            ASSERT_TRUE(OCI_ConnectionFree(conn));
            return; /* sparse vectors require Oracle 23.7+ */
        }

        ExecDML(OCI_TEXT("CREATE TABLE TestBindSparseVector (value VECTOR(8, FLOAT32, SPARSE))"));

        auto vect = OCI_VectorCreate(env);
        ASSERT_NE(nullptr, vect);

        OCI_UInt32 indices[2] = { 2, 5 };
        OCI_Float  values[2]  = { 1.5f, 2.5f };

        ASSERT_TRUE(OCI_VectorSetSparseValues(vect, OCI_VEC_FLOAT32, 8, 2, indices, values));

        const auto stmt = OCI_StatementCreate(conn);
        ASSERT_NE(nullptr, stmt);

        ASSERT_TRUE(OCI_StatementPrepare(stmt, OCI_TEXT("INSERT INTO TestBindSparseVector values(:v)")));
        ASSERT_NE(nullptr, OCI_StatementBindVector(stmt, OCI_TEXT(":v"), vect, OCI_BDM_IN));
        ASSERT_TRUE(OCI_StatementExecutePrepared(stmt));

        ASSERT_TRUE(OCI_VectorFree(vect));

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("select value from TestBindSparseVector")));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);

        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));

        vect = OCI_ResultsetGetVector(rs, 0);
        ASSERT_NE(nullptr, vect);

        EXPECT_TRUE(OCI_VectorIsSparse(vect));

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

        ExecDML(OCI_TEXT("DROP TABLE TestBindSparseVector"));
    }

    TEST(TestVector, ImmediateWithBinaryVectorArg_CopiesPackedBytes)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_VECTOR);
        SKIP_UNLESS(GetTestCaps().client_ver >= OCI_23_5 && GetTestCaps().server_ver >= OCI_23_5,
                    "binary vectors require Oracle client and server 23.5+");

        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, conn);

        ExecDML(OCI_TEXT("CREATE TABLE TestAssignBinaryVector (value VECTOR(16, BINARY))"));
        ExecDML(OCI_TEXT("INSERT INTO TestAssignBinaryVector values('[128,1]')"));

        const auto vect = OCI_VectorCreate(env);
        ASSERT_NE(nullptr, vect);

        /* OCI_ARG_VECTOR fetch goes through OcilibVectorAssign */

        ASSERT_TRUE(OCI_ConnectionImmediate(conn,
            OCI_TEXT("select value from TestAssignBinaryVector"),
            OCI_ARG_VECTOR, vect));

        OCI_VectorFormat format = OCI_VEC_FLEX;
        OCI_UInt32 dimensions = 0;
        ASSERT_TRUE(OCI_VectorGetInfo(vect, &format, &dimensions));
        EXPECT_EQ(OCI_VEC_BINARY, format);
        EXPECT_EQ(16, dimensions);
        EXPECT_EQ(2, OCI_VectorGetValuesSize(vect));

        unsigned char values[2] = {};
        ASSERT_TRUE(OCI_VectorGetValues(vect, values));
        EXPECT_EQ(0x80, values[0]);
        EXPECT_EQ(0x01, values[1]);

        ASSERT_TRUE(OCI_VectorFree(vect));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

        ExecDML(OCI_TEXT("DROP TABLE TestAssignBinaryVector"));
    }

    TEST(TestVector, ImmediateWithSparseVectorArg_PreservesSparsity)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_VECTOR);
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
        ASSERT_NE(nullptr, conn);

        if (!IsSparseVectorSupported(env, conn))
        {
            ASSERT_TRUE(OCI_ConnectionFree(conn));
            return; /* sparse vectors require Oracle 23.7+ */
        }

        ExecDML(OCI_TEXT("CREATE TABLE TestAssignSparseVector (value VECTOR(8, FLOAT32, SPARSE))"));
        ExecDML(OCI_TEXT("INSERT INTO TestAssignSparseVector values('[8,[2,5],[1.5,2.5]]')"));

        const auto vect = OCI_VectorCreate(env);
        ASSERT_NE(nullptr, vect);

        /* OCI_ARG_VECTOR fetch goes through OcilibVectorAssign */

        ASSERT_TRUE(OCI_ConnectionImmediate(conn,
            OCI_TEXT("select value from TestAssignSparseVector"),
            OCI_ARG_VECTOR, vect));

        EXPECT_TRUE(OCI_VectorIsSparse(vect));

        ASSERT_TRUE(OCI_VectorFree(vect));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

        ExecDML(OCI_TEXT("DROP TABLE TestAssignSparseVector"));
    }

    TEST(TestVector, SetSparseValues_PreClient23_7_Fails)
    {
        /* sparse vectors are a 23.7 feature */

        SKIP_UNLESS(GetTestCaps().client_ver >= OCI_23_4, "vector descriptors require Oracle client 23.4+");

        /* emulate 23.4: vector works, sparse (23.7) does not — safe because the
           gate above ensures the real client is 23.4+ */

        const auto env = GetSpecificEnvironment(nullptr, OCI_23_4);
        ASSERT_NE(nullptr, env);
        const auto vect = OCI_VectorCreate(env);
        ASSERT_NE(nullptr, vect);

        OCI_UInt32 indices[1] = { 1 };
        OCI_Float  values[1]  = { 1.5f };

        EXPECT_FALSE(OCI_VectorSetSparseValues(vect, OCI_VEC_FLOAT32, 1, 1, indices, values));

        const auto err = OCI_GetLastError();
        EXPECT_NE(nullptr, err);
        EXPECT_EQ(OCI_ERR_NOT_AVAILABLE, OCI_ErrorGetCode(err));
        EXPECT_EQ(nullptr, OCI_ErrorGetConnection(err));

        ASSERT_TRUE(OCI_VectorFree(vect));
        ASSERT_TRUE(OCI_EnvironmentFree(env));
    }

    TEST(TestVector, GetSparseValues_PreClient23_7_Fails)
    {
        /* sparse vectors are a 23.7 feature */

        SKIP_UNLESS(GetTestCaps().client_ver >= OCI_23_4, "vector descriptors require Oracle client 23.4+");

        /* emulate 23.4: vector works, sparse (23.7) does not — safe because the
           gate above ensures the real client is 23.4+ */

        const auto env = GetSpecificEnvironment(nullptr, OCI_23_4);
        ASSERT_NE(nullptr, env);
        const auto vect = OCI_VectorCreate(env);
        ASSERT_NE(nullptr, vect);

        OCI_UInt32 indices[1] = { 0 };
        OCI_Float  values[1]  = { 0.0f };
        OCI_UInt32 count      = 1;

        EXPECT_FALSE(OCI_VectorGetSparseValues(vect, indices, values, &count));

        const auto err = OCI_GetLastError();
        EXPECT_NE(nullptr, err);
        EXPECT_EQ(OCI_ERR_NOT_AVAILABLE, OCI_ErrorGetCode(err));

        ASSERT_TRUE(OCI_VectorFree(vect));
        ASSERT_TRUE(OCI_EnvironmentFree(env));
    }



    TEST(TestVector, CopyIntoExistingVector_CopiesContent)
    {
        SKIP_UNLESS(GetTestCaps().client_ver >= OCI_23_4, "vector descriptors require Oracle client 23.4+");
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto vect = OCI_VectorCreate(env);
        const auto copy = OCI_VectorCreate(env);
        ASSERT_NE(nullptr, vect);
        ASSERT_NE(nullptr, copy);

        char values1[4] = { 1, 3, 2, 4 };
        char values2[4] = { 0, 0, 0, 0 };

        ASSERT_TRUE(OCI_VectorSetValues(vect, OCI_VEC_INT8, 4, values1));
        ASSERT_TRUE(OCI_VectorCopy(copy, vect));
        ASSERT_TRUE(OCI_VectorGetValues(copy, values2));

        for (OCI_Int32 i = 0; i < 4; i++)
        {
            EXPECT_EQ(values1[i], values2[i]);
        }

        ASSERT_TRUE(OCI_VectorFree(copy));
        ASSERT_TRUE(OCI_VectorFree(vect));

    }

    TEST(TestVector, CloneOnPopulatedVector_CopiesContent)
    {
        SKIP_UNLESS(GetTestCaps().client_ver >= OCI_23_4, "vector descriptors require Oracle client 23.4+");
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto vect = OCI_VectorCreate(env);
        ASSERT_NE(nullptr, vect);

        float values1[3] = { 1.5f, -2.5f, 3.5f };
        float values2[3] = { 0.0f, 0.0f, 0.0f };

        ASSERT_TRUE(OCI_VectorSetValues(vect, OCI_VEC_FLOAT32, 3, values1));

        const auto clone = OCI_VectorClone(vect);
        ASSERT_NE(nullptr, clone);

        OCI_UInt32 dimensions = 0;
        OCI_UInt32 format = OCI_VEC_FLEX;
        ASSERT_TRUE(OCI_VectorGetInfo(clone, &format, &dimensions));
        EXPECT_EQ(3u, dimensions);
        EXPECT_EQ((OCI_UInt32) OCI_VEC_FLOAT32, format);

        ASSERT_TRUE(OCI_VectorGetValues(clone, values2));
        for (OCI_Int32 i = 0; i < 3; i++)
        {
            EXPECT_EQ(values1[i], values2[i]);
        }

        ASSERT_TRUE(OCI_VectorFree(clone));
        ASSERT_TRUE(OCI_VectorFree(vect));

    }

    TEST(TestVector, CloneThenModifyOriginal_CloneKeepsContent)
    {
        SKIP_UNLESS(GetTestCaps().client_ver >= OCI_23_4, "vector descriptors require Oracle client 23.4+");
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto vect = OCI_VectorCreate(env);
        ASSERT_NE(nullptr, vect);

        char values1[2] = { 1, 2 };
        char values2[2] = { 0, 0 };

        ASSERT_TRUE(OCI_VectorSetValues(vect, OCI_VEC_INT8, 2, values1));

        const auto clone = OCI_VectorClone(vect);
        ASSERT_NE(nullptr, clone);

        char values3[2] = { 9, 9 };
        ASSERT_TRUE(OCI_VectorSetValues(vect, OCI_VEC_INT8, 2, values3));
        ASSERT_TRUE(OCI_VectorGetValues(clone, values2));
        EXPECT_EQ(1, values2[0]);
        EXPECT_EQ(2, values2[1]);

        ASSERT_TRUE(OCI_VectorFree(clone));
        ASSERT_TRUE(OCI_VectorFree(vect));

    }


    TEST(TestVector, CloneOnSparseVector_PreservesSparseStorage)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        SKIP_UNLESS(GetTestCaps().client_ver >= OCI_23_7, "sparse vector descriptors require Oracle client 23.7+");

        const auto vect = OCI_VectorCreate(env);
        ASSERT_NE(nullptr, vect);

        OCI_UInt32 indices_in[2] = { 0, 3 };
        OCI_Float  values_in[2]  = { 1.5f, 2.5f };

        ASSERT_TRUE(OCI_VectorSetSparseValues(vect, OCI_VEC_FLOAT32, 5, 2, indices_in, values_in));

        const auto clone = OCI_VectorClone(vect);
        ASSERT_NE(nullptr, clone);
        EXPECT_TRUE(OCI_VectorIsSparse(clone));

        OCI_UInt32 indices_out[5] = { 0 };
        OCI_Float  values_out[5]  = { 0.0f };
        OCI_UInt32 count          = 5;

        ASSERT_TRUE(OCI_VectorGetSparseValues(clone, indices_out, values_out, &count));

        EXPECT_EQ(2u, count);
        EXPECT_EQ(0u, indices_out[0]);
        EXPECT_EQ(3u, indices_out[1]);
        EXPECT_FLOAT_EQ(1.5f, values_out[0]);
        EXPECT_FLOAT_EQ(2.5f, values_out[1]);

        ASSERT_TRUE(OCI_VectorFree(clone));
        ASSERT_TRUE(OCI_VectorFree(vect));

    }

    class TestVectorNullArgs : public ::testing::TestWithParam<NullArgCase> {};

    TEST_P(TestVectorNullArgs, CalledWithNullHandle_ReturnsFailure)
    {
        RunNullArgCase(GetParam());
    }

    INSTANTIATE_TEST_CASE_P(NullArgs, TestVectorNullArgs,
        ::testing::ValuesIn(NullArgCases
        {
            { "VectorArrayCreate", [] { return nullptr == OCI_VectorArrayCreate(nullptr, 1); } },
            { "VectorArrayFree", [] { return !OCI_VectorArrayFree(nullptr); } },
            { "VectorClone", [] { return nullptr == OCI_VectorClone(nullptr); } },
            { "VectorCopy", [] { return !OCI_VectorCopy(nullptr, nullptr); } },
            { "VectorCreate", [] { return nullptr == OCI_VectorCreate(nullptr); } },
            { "VectorFree", [] { return !OCI_VectorFree(nullptr); } },
            { "VectorFromText", [] { return !OCI_VectorFromText(nullptr, OCI_TEXT("x"), 1, 1, 1); } },
            { "VectorGetInfo", [] { return !OCI_VectorGetInfo(nullptr, nullptr /* OCI_VectorFormat * */, NullArgOut<OCI_UInt32>()); } },
            { "VectorGetSparseValues", [] { return !OCI_VectorGetSparseValues(nullptr, NullArgOut<OCI_UInt32>(), NullArgBuffer(), NullArgOut<OCI_UInt32>()); } },
            { "VectorGetValues", [] { return !OCI_VectorGetValues(nullptr, NullArgBuffer()); } },
            { "VectorGetValuesSize", [] { return 0 == OCI_VectorGetValuesSize(nullptr); } },
            { "VectorIsSparse", [] { return !OCI_VectorIsSparse(nullptr); } },
            { "VectorSetSparseValues", [] { return !OCI_VectorSetSparseValues(nullptr, 1, 1, 1, NullArgOut<OCI_UInt32>(), NullArgBuffer()); } },
            { "VectorSetValues", [] { return !OCI_VectorSetValues(nullptr, 1, 1, NullArgBuffer()); } },
            { "VectorToText", [] { return !OCI_VectorToText(nullptr, NullArgText(), NullArgOut<OCI_Size>()); } },
        }));

}