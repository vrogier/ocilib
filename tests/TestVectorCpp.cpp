#include "ocilib_tests.h"
#include "TestFeatures.h"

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

namespace TestCppApi
{
    TEST(TestVectorCpp, DescribeTableVectorColumn_ReturnsVectorInfo)
    {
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
     
        Environment& env = GetEnvironmentCpp();

        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        SKIP_IF_FEATURE_UNAVAILABLE(env, &con, OCI_FEATURE_VECTOR);
        auto tif = TypeInfo(con,  OCI_TEXT("TestDescribeVector"), TypeInfo::Table);

        CheckColumnFullType(0, tif, OCI_TEXT("V1"), OCI_TEXT("VECTOR(*, *)"), TypeVector, Vector::Flex, 0);
        CheckColumnFullType(1, tif, OCI_TEXT("V2"), OCI_TEXT("VECTOR(64, *)"), TypeVector, Vector::Flex,64);
        CheckColumnFullType(2, tif, OCI_TEXT("V3"), OCI_TEXT("VECTOR(*, INT8)"), TypeVector, Vector::Int8, 0);
        CheckColumnFullType(3, tif, OCI_TEXT("V4"), OCI_TEXT("VECTOR(128, INT8)"), TypeVector, Vector::Int8, 128);
        CheckColumnFullType(4, tif, OCI_TEXT("V5"), OCI_TEXT("VECTOR(256, FLOAT32)"), TypeVector, Vector::Float32, 256);
        CheckColumnFullType(5, tif, OCI_TEXT("V6"), OCI_TEXT("VECTOR(256, FLOAT64)"), TypeVector, Vector::Float64, 256);
        CheckColumnFullType(6, tif, OCI_TEXT("V7"), OCI_TEXT("VECTOR(512, BINARY)"), TypeVector, Vector::Binary, 512);

        

        ExecDML(OCI_TEXT("DROP TABLE TestDescribeVector"));
    }

    TEST(TestVectorCpp, CreateVector_ReturnsTypedVector)
    {
        Environment& env = GetEnvironmentCpp();

        SKIP_UNLESS(GetTestCaps().client_ver >= OCI_23_4, "vector descriptors require Oracle client 23.4+");

        Vector vect(env);

        
    }

    TEST(TestVectorCpp, CreateVectorWithoutConnection_ReturnsVector)
    {
        SKIP_UNLESS(GetTestCaps().client_ver >= OCI_23_4, "vector descriptors require Oracle client 23.4+");

        Environment& env = GetEnvironmentCpp();
        Vector vect(env);
    }

    TEST(TestVectorCpp, SetValuesFromVector_StoresValues)
    {
        Environment& env = GetEnvironmentCpp();

        SKIP_UNLESS(GetTestCaps().client_ver >= OCI_23_4, "vector descriptors require Oracle client 23.4+");

        Vector vect(env);

        static std::vector<char> values1 = { 1, 3, 2, 4 };


        vect.Set(values1);

        auto values2 = vect.Get<char>();
        ASSERT_EQ(values1.size(), values2.size());

        for (OCI_Int32 i = 0; i < 4; i++)
        {
            ASSERT_EQ(values1[i], values2[i]);
        }

        
    }

    TEST(TestVectorCpp, SetBinaryValuesFromPackedBytes_RoundTripsPackedLayout)
    {
        SKIP_UNLESS(GetTestCaps().client_ver >= OCI_23_5, "binary vector descriptors require Oracle client 23.5+");

        Environment& env = GetEnvironmentCpp();
        Vector vect(env);

        const std::vector<unsigned char> packed = { 0x80, 0x01 };

        vect.Set(packed);

        EXPECT_EQ(16, vect.GetDimensionCount());
        EXPECT_EQ(Vector::Binary, vect.GetFormat());

        const auto values = vect.Get<unsigned char>();

        ASSERT_EQ(packed.size(), values.size());
        EXPECT_EQ(packed[0], values[0]);
        EXPECT_EQ(packed[1], values[1]);
    }


    TEST(TestVectorCpp, ToStringOnVector_RendersValues)
    {
        Environment& env = GetEnvironmentCpp();

        SKIP_UNLESS(GetTestCaps().client_ver >= OCI_23_4, "vector descriptors require Oracle client 23.4+");

        SKIP_VECTOR_TEXT_IF_TRUNCATING(env.GetHandle());

        Vector vect(env);

        static std::vector<char> values1 = { 1, 3, 2, 4 };
    
        vect.Set(values1);

        ASSERT_EQ(String(OCI_TEXT("[1,3,2,4]")), vect.ToString());
    
        
    }

    TEST(TestVectorCpp, FromTextOnVector_ParsesValues)
    {
        Environment& env = GetEnvironmentCpp();

        SKIP_UNLESS(GetTestCaps().client_ver >= OCI_23_4, "vector descriptors require Oracle client 23.4+");

        Vector vect(env);

        vect.FromString(OCI_TEXT("[1.1,2.2,3.3,4.4]"), Vector::Float32, 4);

        ASSERT_EQ(4, vect.GetDimensionCount());
        ASSERT_EQ(Vector::Float32, vect.GetFormat());

        auto values = vect.Get<OCI_Float>();

        ASSERT_FLOAT_EQ(1.1f, values[0]);        
        ASSERT_FLOAT_EQ(2.2f, values[1]);
        ASSERT_FLOAT_EQ(3.3f, values[2]);
        ASSERT_FLOAT_EQ(4.4f, values[3]);        
    }

    TEST(TestVectorCpp, BindVectorOnInsert_BindsValues)
    {
        ExecDML(OCI_TEXT("CREATE TABLE TestBindVector (value VECTOR(*, FLOAT32))"));

        Environment& env = GetEnvironmentCpp();

        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        SKIP_IF_FEATURE_UNAVAILABLE(env, &con, OCI_FEATURE_VECTOR);
        Vector vect(env);

        static std::vector<char> values1 = { 1, 3, 2, 4 };
        vect.Set(values1);

        auto stmt = Statement(con);
        stmt.Prepare(OCI_TEXT("INSERT INTO TestBindVector values(:v)"));
        stmt.Bind( OCI_TEXT(":v"), vect, BindInfo::In);
        stmt.ExecutePrepared();
    
        stmt.Execute(OCI_TEXT("select value from TestBindVector"));

        auto rs = stmt.GetResultset();
        rs.Next();
        vect = rs.Get<Vector>(0);

        ASSERT_EQ(4, vect.GetDimensionCount());
        ASSERT_EQ(Vector::Float32, vect.GetFormat());
            
        auto values2 = vect.Get<OCI_Float>();
        ASSERT_EQ(4, values2.size());
    
        ASSERT_FLOAT_EQ(values1[0], values2[0]);        
        ASSERT_FLOAT_EQ(values1[1], values2[1]);
        ASSERT_FLOAT_EQ(values1[2], values2[2]);
        ASSERT_FLOAT_EQ(values1[3], values2[3]);  

        ExecDML(OCI_TEXT("DROP TABLE  TestBindVector"));
    }

    TEST(TestVectorCpp, FetchVectorColumn_ReturnsVector)
    {
        ExecDML(OCI_TEXT("CREATE TABLE TestFetchVector (value VECTOR(*, FLOAT32))"));
        ExecDML(OCI_TEXT("INSERT INTO TestFetchVector values('[1.1, 2.2, 3.3, 4.4]')"));

        ExecDML(OCI_TEXT("CREATE TABLE TestBindVector (value VECTOR(*, FLOAT32))"));

        Environment& env = GetEnvironmentCpp();

        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        SKIP_IF_FEATURE_UNAVAILABLE(env, &con, OCI_FEATURE_VECTOR);
        auto stmt = Statement(con);

        stmt.Execute(OCI_TEXT("select value from TestFetchVector"));

        auto rs = stmt.GetResultset();
        rs.Next();
        auto vect = rs.Get<Vector>(0);

        ASSERT_EQ(4, vect.GetDimensionCount());
        ASSERT_EQ(Vector::Float32, vect.GetFormat());
    
        auto values = vect.Get<OCI_Float>();    
        ASSERT_EQ(4, values.size());
    
        ASSERT_FLOAT_EQ(1.1f, values[0]);        
        ASSERT_FLOAT_EQ(2.2f, values[1]);
        ASSERT_FLOAT_EQ(3.3f, values[2]);
        ASSERT_FLOAT_EQ(4.4f, values[3]);

        ExecDML(OCI_TEXT("DROP TABLE  TestFetchVector"));
    }

    TEST(TestVectorCpp, FetchVectorAsString_ReturnsText)
    {
        SKIP_VECTOR_TEXT_IF_TRUNCATING(GetEnvironmentCpp().GetHandle());

        ExecDML(OCI_TEXT("CREATE TABLE TestFetchVectorAsString (value VECTOR(*, INT8))"));
        ExecDML(OCI_TEXT("INSERT INTO TestFetchVectorAsString values('[1, 2, 3, 4]')"));

        Environment& env = GetEnvironmentCpp();

        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        SKIP_IF_FEATURE_UNAVAILABLE(env, &con, OCI_FEATURE_VECTOR);
        auto stmt = Statement(con);

        stmt.Execute(OCI_TEXT("select value from TestFetchVectorAsString"));

        auto rs = stmt.GetResultset();
        rs.Next();

        ASSERT_EQ(String(OCI_TEXT("[1,2,3,4]")), rs.Get<String>(0));

        ExecDML(OCI_TEXT("DROP TABLE  TestFetchVectorAsString"));
    }

    TEST(TestVectorCpp, RegisterVectorOnReturningInto_ReturnsVector)
    {
        SKIP_VECTOR_TEXT_IF_TRUNCATING(GetEnvironmentCpp().GetHandle());

        ExecDML(OCI_TEXT("CREATE TABLE TestRegisterVector (code int, value VECTOR(*, INT8))"));
        ExecDML(OCI_TEXT("TRUNCATE TABLE TestRegisterVector"));
        ExecDML(OCI_TEXT("INSERT INTO TestRegisterVector values(1, '[1, 2, 3, 4]')"));

        Environment& env = GetEnvironmentCpp();

        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        SKIP_IF_FEATURE_UNAVAILABLE(env, &con, OCI_FEATURE_VECTOR);
        auto stmt = Statement(con);
        stmt.Prepare(OCI_TEXT("update TestRegisterVector set code = 2 returning value into :value"));
        stmt.Register<Vector>(OCI_TEXT(":value"));
        stmt.ExecutePrepared();

        auto rs = stmt.GetResultset();
        rs.Next();

        ASSERT_EQ(String(OCI_TEXT("[1,2,3,4]")), rs.Get<String>(0));

        ExecDML(OCI_TEXT("DROP TABLE TestRegisterVector"));
    }

    TEST(TestVectorCpp, ToStringOnNullVector_ReturnsEmptyString)
    {
        Vector v;
        ASSERT_EQ(String(OCI_TEXT("NULL")), v.ToString());
    }

    /* sparse vectors require both client and server >= Oracle 23.7 */

    static bool IsSparseVectorSupported(Environment& env, Connection& con)
    {
        return OCI_EnvironmentGetOCIRuntimeVersion(env.GetHandle()) >= OCI_23_7 &&
               OCI_ConnectionGetVersion(con) >= OCI_23_7;
    }

    TEST(TestVectorCpp, IsSparseOnDenseVector_ReturnsFalse)
    {
        Environment& env = GetEnvironmentCpp();

        SKIP_UNLESS(GetTestCaps().client_ver >= OCI_23_4, "vector descriptors require Oracle client 23.4+");

        Vector vect(env);

        static std::vector<char> values = { 1, 3, 2, 4 };
        vect.Set(values);

        EXPECT_FALSE(vect.IsSparse());
    }

    TEST(TestVectorCpp, SetSparseThenIsSparse_ReturnsTrue)
    {
        Environment& env = GetEnvironmentCpp();

        SKIP_UNLESS(GetTestCaps().client_ver >= OCI_23_7, "sparse vector descriptors require Oracle client 23.7+");

        Vector vect(env);

        static std::vector<OCI_UInt32> indices = { 0, 3 };
        static std::vector<OCI_Float>  values  = { 1.5f, 2.5f };

        vect.SetSparse(indices, values, 5);

        EXPECT_TRUE(vect.IsSparse());
        EXPECT_EQ(5, vect.GetDimensionCount());
        EXPECT_EQ(Vector::Float32, vect.GetFormat());
    }

    TEST(TestVectorCpp, SetSparseThenGetSparse_ReturnsNonZeroEntries)
    {
        Environment& env = GetEnvironmentCpp();

        SKIP_UNLESS(GetTestCaps().client_ver >= OCI_23_7, "sparse vector descriptors require Oracle client 23.7+");

        Vector vect(env);

        static std::vector<OCI_UInt32> indices_in = { 0, 3 };
        static std::vector<OCI_Float>  values_in  = { 1.5f, 2.5f };

        vect.SetSparse(indices_in, values_in, 5);

        std::vector<OCI_UInt32> indices_out;
        std::vector<OCI_Float>  values_out;

        vect.GetSparse(indices_out, values_out);

        ASSERT_EQ(2, indices_out.size());
        ASSERT_EQ(2, values_out.size());
        EXPECT_EQ(0, indices_out[0]);
        EXPECT_EQ(3, indices_out[1]);
        EXPECT_FLOAT_EQ(1.5f, values_out[0]);
        EXPECT_FLOAT_EQ(2.5f, values_out[1]);
    }

    TEST(TestVectorCpp, SetSparseWithMismatchedArraySizes_UsesCommonPrefix)
    {
        Environment& env = GetEnvironmentCpp();

        SKIP_UNLESS(GetTestCaps().client_ver >= OCI_23_7, "sparse vector descriptors require Oracle client 23.7+");

        Vector vect(env);

        static std::vector<OCI_UInt32> indices = { 0, 3 };
        static std::vector<OCI_Float>  values  = { 1.5f };

        vect.SetSparse(indices, values, 5);

        std::vector<OCI_UInt32> indices_out;
        std::vector<OCI_Float>  values_out;

        vect.GetSparse(indices_out, values_out);

        ASSERT_EQ(1, indices_out.size());
        ASSERT_EQ(1, values_out.size());
        EXPECT_EQ(0, indices_out[0]);
        EXPECT_FLOAT_EQ(1.5f, values_out[0]);
    }

    TEST(TestVectorCpp, SetSparseWithBinaryFormat_ThrowsOcilibException)
    {
        Environment& env = GetEnvironmentCpp();

        SKIP_UNLESS(GetTestCaps().client_ver >= OCI_23_7, "sparse vector descriptors require Oracle client 23.7+");

        Vector vect(env);

        static std::vector<OCI_UInt32>   indices = { 0 };
        static std::vector<unsigned char> values = { 0x80 };

        EXPECT_THROW(vect.SetSparse(indices, values, 8), Exception);
    }

    TEST(TestVectorCpp, DescribeSparseVectorColumn_ReportsSparseFlag)
    {
        Environment& env = GetEnvironmentCpp();

        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        SKIP_IF_FEATURE_UNAVAILABLE(env, &con, OCI_FEATURE_VECTOR);

        if (!IsSparseVectorSupported(env, con))
        {
            return; /* sparse vectors require Oracle 23.7+ */
        }

        ExecDML(OCI_TEXT("CREATE TABLE TestDescribeSparseVector (value VECTOR(8, FLOAT32, SPARSE))"));

        auto tif = TypeInfo(con, OCI_TEXT("TestDescribeSparseVector"), TypeInfo::Table);

        CheckColumnFullType(0, tif, OCI_TEXT("VALUE"), OCI_TEXT("VECTOR(8, FLOAT32, SPARSE)"),
                            TypeVector, Vector::Float32, 8);

        const auto col = tif.GetColumn(0);

        EXPECT_TRUE(col.IsVectorSparse());

        ExecDML(OCI_TEXT("DROP TABLE TestDescribeSparseVector"));
    }

    /* VECTOR database usage requires client and server >= 23.4, but local
       descriptor creation only depends on the client */

    TEST(TestVectorCpp, Create_PreServer23_4_DoesNotThrow)
    {
        SKIP_UNLESS(GetTestCaps().client_ver >= OCI_23_4, "requires Oracle client 23.4+");
        SKIP_UNLESS(GetTestCaps().server_ver < OCI_23_4, "requires a pre-23.4 server");

        Environment& env = GetEnvironmentCpp();

        EXPECT_NO_THROW(Vector vect(env));
    }


    TEST(TestVectorCpp, CopyConstructOnPopulatedVector_CopiesContent)
    {
        SKIP_UNLESS(GetTestCaps().client_ver >= OCI_23_4, "vector descriptors require Oracle client 23.4+");
        Environment& env = GetEnvironmentCpp();

        Vector vect(env);
        static std::vector<float> values = { 1.5f, -2.5f, 3.5f };
        vect.Set(values);

        Vector copy(vect);
        ASSERT_FALSE(copy.IsNull());
        EXPECT_TRUE(values == copy.Get<float>());
    }

    TEST(TestVectorCpp, AssignFromPopulatedVector_CopiesContent)
    {
        SKIP_UNLESS(GetTestCaps().client_ver >= OCI_23_4, "vector descriptors require Oracle client 23.4+");
        Environment& env = GetEnvironmentCpp();

        Vector vect(env);
        static std::vector<float> values = { 1.5f, -2.5f, 3.5f };
        vect.Set(values);

        Vector copy;
        copy = vect;
        ASSERT_FALSE(copy.IsNull());
        EXPECT_TRUE(values == copy.Get<float>());
    }

    TEST(TestVectorCpp, CloneOnPopulatedVector_CopiesContent)
    {
        SKIP_UNLESS(GetTestCaps().client_ver >= OCI_23_4, "vector descriptors require Oracle client 23.4+");
        Environment& env = GetEnvironmentCpp();

        Vector vect(env);
        static std::vector<float> values = { 1.5f, -2.5f, 3.5f };
        vect.Set(values);

        auto clone = vect.Clone();
        ASSERT_FALSE(clone.IsNull());
        EXPECT_TRUE(values == clone.Get<float>());
        EXPECT_EQ(vect.GetDimensionCount(), clone.GetDimensionCount());
        EXPECT_EQ(vect.GetFormat(), clone.GetFormat());
    }

    TEST(TestVectorCpp, CloneThenModifyOriginal_CloneKeepsContent)
    {
        SKIP_UNLESS(GetTestCaps().client_ver >= OCI_23_4, "vector descriptors require Oracle client 23.4+");
        Environment& env = GetEnvironmentCpp();

        Vector vect(env);
        static std::vector<float> values = { 1.5f, -2.5f, 3.5f };
        vect.Set(values);

        auto clone = vect.Clone();
        ASSERT_FALSE(clone.IsNull());

        static std::vector<float> others = { 9.0f, 9.0f, 9.0f };
        vect.Set(others);
        EXPECT_TRUE(values == clone.Get<float>());
    }


    TEST(TestVectorCpp, CloneOnSparseVector_PreservesSparseStorage)
    {
        Environment& env = GetEnvironmentCpp();

        SKIP_UNLESS(GetTestCaps().client_ver >= OCI_23_7, "sparse vector descriptors require Oracle client 23.7+");

        Vector vect(env);

        static std::vector<OCI_UInt32> indices_in = { 0, 3 };
        static std::vector<OCI_Float>  values_in  = { 1.5f, 2.5f };

        vect.SetSparse(indices_in, values_in, 5);

        auto clone = vect.Clone();
        ASSERT_FALSE(clone.IsNull());
        EXPECT_TRUE(clone.IsSparse());

        std::vector<OCI_UInt32> indices_out;
        std::vector<OCI_Float>  values_out;

        clone.GetSparse(indices_out, values_out);

        ASSERT_EQ(2, indices_out.size());
        ASSERT_EQ(2, values_out.size());
        EXPECT_EQ(0, indices_out[0]);
        EXPECT_EQ(3, indices_out[1]);
        EXPECT_FLOAT_EQ(1.5f, values_out[0]);
        EXPECT_FLOAT_EQ(2.5f, values_out[1]);
    }


    TEST(TestVectorCpp, CloneEmptyVector_YieldsValidEmptyClone)
    {
        Environment& env = GetEnvironmentCpp();

        Vector v(env);
        auto clone = v.Clone();

        ASSERT_FALSE(clone.IsNull());
    }

    TEST(TestVectorCpp, CopyAssignEmptyVector_ResetsTargetToEmpty)
    {
        Environment& env = GetEnvironmentCpp();

        Vector empty(env);
        Vector target(env);
        target.FromString(OCI_TEXT("[1,2,3]"), Vector::Float32, 3);
        ASSERT_EQ(3u, target.GetDimensionCount());

        target = empty;

        /* copying an empty vector must empty the target, not leave content behind */
        EXPECT_THROW((void)target.GetDimensionCount(), Exception);

        /* the reset descriptor must be fully reusable */
        target.FromString(OCI_TEXT("[4,5,6]"), Vector::Float32, 3);
        EXPECT_EQ(3u, target.GetDimensionCount());
    }

    TEST(TestVectorCpp, CopyConstructFromNullVector_YieldsNull)
    {
        Vector a;
        Vector b(a);
        EXPECT_TRUE(b.IsNull());
    }

}
