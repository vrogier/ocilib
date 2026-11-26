#include "ocilib_tests.h"
#include "NullArgs.h"

using namespace ocilib;

namespace TestCppApi
{

    void TestLongFetchCustom
    (
        OCI_UInt32 longSize,
        OCI_UInt32 pieceSize
    )
    {
        ExecDML(OCI_TEXT("create table TestLongFetchCustom (code int, content long raw)"));

        Environment& env = GetEnvironmentCpp();
        env.EnableWarnings(true);

        Raw longContent;

        for (auto i = 1u; i <= longSize; i++)
        {
            longContent.push_back('A' + (i % CHAR_MAX));
        }

        Connection con(env, DBS, USR, PWD);
        Statement st(con);

        Blong lng(st);

        st.SetPieceSize(pieceSize);

        st.Prepare(OCI_TEXT("insert into TestLongFetchCustom(code, content) values (1, :data)"));
        st.Bind<Blong>(OCI_TEXT(":data"), lng, longSize, BindInfo::In);
        st.ExecutePrepared();

        auto written = 0u;

        while (written < longSize)
        {
            auto remaining = (std::min)(longSize - written, longSize);
            Raw bytes(std::begin(longContent) + written, std::begin(longContent) + written + remaining);
            written += lng.Write(bytes);
        }

        con.Commit();

        st.Execute(OCI_TEXT("select * from TestLongFetchCustom"));
        auto rs = st.GetResultset();
        rs.Next();

        lng = rs.Get<Blong>(1);

        auto selectLongContent = lng.GetContent();

        ASSERT_EQ(longContent.size(), selectLongContent.size());

        unsigned char readBuf[16] = {};
        ASSERT_EQ(OCI_BLONG, OCI_LongGetType(lng));
        ASSERT_GT(OCI_LongRead(lng, readBuf, 4), 0u);

        ExecDML(OCI_TEXT("drop table TestLongFetchCustom"));
    }

    TEST(TestLongCpp, InsertThenFetchSmallBinaryWithBigLongSize_ReturnsData)
    {
        TestLongFetchCustom(50, OCI_SIZE_PIECE_DYNAMIC_FETCH);
    }

    TEST(TestLongCpp, InsertThenFetchSmallBinaryWithSmallLongSize_ReturnsData)
    {
        TestLongFetchCustom(50, 20);
    }

    TEST(TestLongCpp, InsertThenFetchBigBinaryWithSmallLongSize_ReturnsData)
    {
        TestLongFetchCustom(5000, 200);
    }

    TEST(TestLongCpp, WriteLongWithEmptyData_ReturnsZero)
    {
        Blong lng;
        Raw empty;
        ASSERT_EQ(0u, lng.Write(empty));
    }
}

namespace TestCApi
{
    class TestClong : public ::testing::Test
    {
    protected:

        static void SetUpTestCase()
        {
            ExecDML(OCI_TEXT("drop table TestClongData"));
            ExecDML(OCI_TEXT("create table TestClongData (code int, content long)"));
        }

        static void TearDownTestCase()
        {
            ExecDML(OCI_TEXT("drop table TestClongData"));
        }

        void SetUp() override
        {
            const auto env = GetEnvironment(nullptr);
            ASSERT_NE(nullptr, env);

            conn = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
            ASSERT_NE(nullptr, conn);

            stmt = OCI_StatementCreate(conn);
            ASSERT_NE(nullptr, stmt);
        }

        void TearDown() override
        {
            OCI_StatementFree(stmt);
            OCI_ConnectionFree(conn);
        }

        OCI_Connection* conn{ nullptr };
        OCI_Statement*  stmt{ nullptr };
    };

    TEST_F(TestClong, ClongCreate_ReturnsLongType)
    {
        const auto lg = OCI_LongCreate(stmt, OCI_CLONG);
        ASSERT_NE(nullptr, lg);
        ASSERT_EQ(OCI_CLONG, OCI_LongGetType(lg));

        ASSERT_TRUE(OCI_LongFree(lg));
    }

    TEST_F(TestClong, SetLongModeAndPieceSize_RoundTrips)
    {
        ASSERT_TRUE(OCI_StatementSetLongMode(stmt, OCI_LONG_EXPLICIT));
        ASSERT_TRUE(OCI_StatementSetPieceSize(stmt, 8));
    }

    TEST_F(TestClong, WritePieces_WritesLongData)
    {
        /* write two pieces then terminate with an empty write
           (OCI_LAST_PIECE arm of OcilibLongWrite) */

        const auto lg = OCI_LongCreate(stmt, OCI_CLONG);
        ASSERT_NE(nullptr, lg);

        ASSERT_TRUE(OCI_StatementSetLongMode(stmt, OCI_LONG_EXPLICIT));
        ASSERT_TRUE(OCI_StatementSetPieceSize(stmt, 8));

        ASSERT_TRUE(OCI_StatementPrepare(stmt, OCI_TEXT("insert into TestClongData(code, content) values (1, :data)")));
        ASSERT_NE(nullptr, OCI_StatementBindLong(stmt, OCI_TEXT(":data"), lg, 40, OCI_BDM_IN));
        ASSERT_TRUE(OCI_StatementExecutePrepared(stmt));

        OCI_Char content[40] = OCI_TEXT("0123456789abcdefghij");

        ASSERT_EQ(8u, OCI_LongWrite(lg, content, 8));
        ASSERT_EQ(4u, OCI_LongWrite(lg, content + 8, 4));
        ASSERT_EQ(0u, OCI_LongWrite(lg, content, 0));

        ASSERT_TRUE(OCI_ConnectionCommit(conn));
        ASSERT_TRUE(OCI_LongFree(lg));
    }

    TEST_F(TestClong, ReadPieces_ReadsLongData)
    {
        /* fetch a character LONG and read it back with clamped reads */

        ExecDML(OCI_TEXT("delete from TestClongData"));
        ExecDML(OCI_TEXT("insert into TestClongData values (2, '0123456789ab')"));

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("select content from TestClongData")));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));

        const auto lg = OCI_ResultsetGetLong(rs, 0);
        ASSERT_NE(nullptr, lg);
        ASSERT_EQ(OCI_CLONG, OCI_LongGetType(lg));
        ASSERT_NE(nullptr, OCI_LongGetBuffer(lg));
        ASSERT_EQ(12u, OCI_LongGetSize(lg));

        OCI_Char buf[64] = {};

        OCI_UInt32 total = 0;
        OCI_UInt32 n     = 0;

        while (0 != (n = OCI_LongRead(lg, buf, 4)))
        {
            total += n;
        }

        ASSERT_EQ(12u, total);
        ASSERT_EQ(String(OCI_TEXT("0123456789ab")),
                  String(static_cast<const OCI_Char*>(OCI_LongGetBuffer(lg)), 12));
    }

    class TestLongNullArgs : public ::testing::TestWithParam<NullArgCase> {};

    TEST_P(TestLongNullArgs, CalledWithNullHandle_ReturnsFailure)
    {
        RunNullArgCase(GetParam());
    }

    INSTANTIATE_TEST_CASE_P(NullArgs, TestLongNullArgs,
        ::testing::ValuesIn(NullArgCases
        {
            { "LongCreate", [] { return nullptr == OCI_LongCreate(nullptr, 1); } },
            { "LongFree", [] { return !OCI_LongFree(nullptr); } },
            { "LongGetBuffer", [] { return nullptr == OCI_LongGetBuffer(nullptr); } },
            { "LongGetSize", [] { return 0 == OCI_LongGetSize(nullptr); } },
            { "LongGetType", [] { return OCI_UNKNOWN == OCI_LongGetType(nullptr); } },
            { "LongRead", [] { return 0 == OCI_LongRead(nullptr, NullArgBuffer(), 1); } },
            { "LongWrite", [] { return 0 == OCI_LongWrite(nullptr, NullArgBuffer(), 1); } },
        }));

}
