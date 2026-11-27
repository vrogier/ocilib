#include "ocilib_tests.h"
#include "TestFeatures.h"

/* OCILIB uses its own %i %s %t %n %m ... format tokens, not printf — silence GCC */
#if defined(__GNUC__)
    #pragma GCC diagnostic ignored "-Wformat"
    #pragma GCC diagnostic ignored "-Wformat-extra-args"
    #pragma GCC diagnostic ignored "-Wformat-overflow"
#endif

namespace TestCApi
{
    struct FormatSetGetCase
    {
        OCI_FormatType type;
        const OCI_Char*   format;
    };

    class TestFormatSetGet : public ::testing::TestWithParam<FormatSetGetCase> {};

    TEST_P(TestFormatSetGet, SetAttrThenGet_ReturnsSetValue)
    {
        auto env = GetEnvironment(nullptr);
        ASSERT_NE(nullptr, env);

        ASSERT_TRUE(OCI_EnvironmentSetFormat(env, GetParam().type, GetParam().format));
        ASSERT_EQ(String(GetParam().format), String(OCI_EnvironmentGetFormat(env, GetParam().type)));
    }

    INSTANTIATE_TEST_CASE_P(FormatTypes, TestFormatSetGet,
        ::testing::Values(
            FormatSetGetCase{ OCI_FMT_NUMERIC,   OCI_TEXT("999,999.99") },
            FormatSetGetCase{ OCI_FMT_DATE,      OCI_TEXT("YYYY-MM-DD") },
            FormatSetGetCase{ OCI_FMT_TIMESTAMP, OCI_TEXT("YYYY-MM-DD HH24:MI:SS.FF") }));

    /* --- shared statement fixture for token tests --- */

    class TestFormatTokens : public ::testing::Test
    {
    protected:

        void SetUp() override
        {
            const auto env = GetEnvironment(nullptr);
            ASSERT_NE(nullptr, env);

            con = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
            ASSERT_NE(nullptr, con);

            stmt = OCI_StatementCreate(con);
            ASSERT_NE(nullptr, stmt);
        }

        void TearDown() override
        {
            OCI_StatementFree(stmt);
            OCI_ConnectionFree(con);
        }

        OCI_Connection* con{ nullptr };
        OCI_Statement*  stmt{ nullptr };
    };

    TEST(TestFormat, ExecuteSqlWithFormatArgs_ExecutesStatement)
    {
        ExecDML(OCI_TEXT("create table TestFormatTable (id int, name varchar2(50), d date, val number)"));

        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto con = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, con);

        const auto stmt = OCI_StatementCreate(con);
        ASSERT_NE(nullptr, stmt);

        const auto date = OCI_DateCreate(env);
        const auto num = OCI_NumberCreate(env);

        ASSERT_NE(nullptr, date);
        ASSERT_NE(nullptr, num);

        OCI_Int32 n = 12345;

        ASSERT_TRUE(OCI_DateSetDateTime(date, 2020, 5, 12, 10, 20, 30));
        ASSERT_TRUE(OCI_NumberSetValue(num, OCI_NUM_INT32, &n));

        ASSERT_TRUE(OCI_EnvironmentSetFormat(env, OCI_FMT_NUMERIC, OCI_TEXT("FM9999999999")));

        ASSERT_TRUE(OCI_StatementExecuteFormat(stmt,
            OCI_TEXT("insert into TestFormatTable values (%i, %s, %t, %n)"),
            1, OCI_TEXT("hello"), date, num));

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("select count(*) from TestFormatTable")));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));
        ASSERT_EQ(1, OCI_ResultsetGetInt32(rs, 0));

        ASSERT_TRUE(OCI_NumberFree(num));
        ASSERT_TRUE(OCI_DateFree(date));
        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(con));

        ExecDML(OCI_TEXT("drop table TestFormatTable"));
    }

    /* --- numeric tokens --- */

    TEST_F(TestFormatTokens, FormatSignedIntTokens_ProduceSignedValues)
    {
        ASSERT_TRUE(OCI_StatementExecuteFormat(stmt, OCI_TEXT("select %i, %hi from dual"), -5, -7));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));
        ASSERT_EQ(-5, OCI_ResultsetGetInt32(rs, 0));
        ASSERT_EQ(-7, OCI_ResultsetGetInt32(rs, 1));
    }

    TEST_F(TestFormatTokens, FormatUnsignedIntTokens_ProduceUnsignedValues)
    {
        ASSERT_TRUE(OCI_StatementExecuteFormat(stmt, OCI_TEXT("select %u, %hu from dual"), 42u, 8u));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));
        ASSERT_EQ(42, OCI_ResultsetGetInt32(rs, 0));
        ASSERT_EQ(8, OCI_ResultsetGetInt32(rs, 1));
    }

    TEST_F(TestFormatTokens, FormatBigIntTokens_ProduceBigIntValues)
    {
        ASSERT_TRUE(OCI_StatementExecuteFormat(stmt, OCI_TEXT("select %li, %lu from dual"),
            static_cast<OCI_Int64>(-1234567890123), static_cast<OCI_UInt64>(1234567890123)));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));
        ASSERT_EQ(-1234567890123, OCI_ResultsetGetInt64(rs, 0));
        ASSERT_EQ((OCI_UInt64)1234567890123, OCI_ResultsetGetUInt64(rs, 1));
    }

    TEST_F(TestFormatTokens, FormatDoubleToken_ProducesDoubleValue)
    {
        ASSERT_TRUE(OCI_StatementExecuteFormat(stmt, OCI_TEXT("select %g from dual"), 1.5));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));
        ASSERT_EQ(1.5, OCI_ResultsetGetDouble(rs, 0));
    }

    /* --- string / null / literal tokens --- */

    TEST_F(TestFormatTokens, FormatStringToken_ProducesQuotedString)
    {
        ASSERT_TRUE(OCI_StatementExecuteFormat(stmt, OCI_TEXT("select %s from dual"), OCI_TEXT("hello")));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));
        ASSERT_EQ(String(OCI_TEXT("hello")), String(OCI_ResultsetGetString(rs, 0)));
    }

    TEST_F(TestFormatTokens, FormatRawModeToken_InsertsTextVerbatim)
    {
        /* %m stays raw */

        ASSERT_TRUE(OCI_StatementExecuteFormat(stmt, OCI_TEXT("select %m from dual"), OCI_TEXT("1+1")));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));
        ASSERT_EQ(2, OCI_ResultsetGetInt32(rs, 0));
    }

    TEST_F(TestFormatTokens, FormatNullStringToken_ProducesNull)
    {
        /* NULL %s writes NULL */

        ASSERT_TRUE(OCI_StatementExecuteFormat(stmt, OCI_TEXT("select %s from dual"), static_cast<const OCI_Char*>(NULL)));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));
        ASSERT_TRUE(OCI_ResultsetIsColumnNull(rs, 0));
    }

    TEST_F(TestFormatTokens, FormatLiteralPercentToken_EmitsPercentChar)
    {
        /* %% emits a literal percent */

        ASSERT_TRUE(OCI_StatementExecuteFormat(stmt, OCI_TEXT("select 'x%%y' from dual")));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));
        ASSERT_EQ(String(OCI_TEXT("x%y")), String(OCI_ResultsetGetString(rs, 0)));
    }

    /* --- handle tokens --- */

    class TestFormatHandles : public TestFormatTokens
    {
    protected:

        static void SetUpTestCase()
        {
            ExecDML(OCI_TEXT("create or replace type TestFormatRefType as object(id number)"));
            ExecDML(OCI_TEXT("drop table TestFormatRefTab"));
            ExecDML(OCI_TEXT("create table TestFormatRefTab of TestFormatRefType"));
            ExecDML(OCI_TEXT("insert into TestFormatRefTab values (TestFormatRefType(1))"));
        }

        static void TearDownTestCase()
        {
            ExecDML(OCI_TEXT("drop table TestFormatRefTab"));
            ExecDML(OCI_TEXT("drop type TestFormatRefType"));
        }

        void SetUp() override
        {
            TestFormatTokens::SetUp();

            const auto env = GetEnvironment(nullptr);

            date = OCI_DateCreate(env);
            tmsp = OCI_TimestampCreate(env, OCI_TIMESTAMP);
            itv  = OCI_IntervalCreate(env, OCI_INTERVAL_DS);
            num  = OCI_NumberCreate(env);

            ASSERT_NE(nullptr, date);
            ASSERT_NE(nullptr, tmsp);
            ASSERT_NE(nullptr, itv);
            ASSERT_NE(nullptr, num);

            OCI_Int32 n = 7;
            ASSERT_TRUE(OCI_DateSetDateTime(date, 2020, 5, 12, 10, 20, 30));
            ASSERT_TRUE(OCI_TimestampConstruct(tmsp, 2021, 6, 15, 8, 30, 45, 0, nullptr));
            ASSERT_TRUE(OCI_IntervalSetDaySecond(itv, 0, 1, 2, 3, 0));
            ASSERT_TRUE(OCI_NumberSetValue(num, OCI_NUM_INT32, &n));
        }

        void TearDown() override
        {
            OCI_NumberFree(num);
            OCI_IntervalFree(itv);
            OCI_TimestampFree(tmsp);
            OCI_DateFree(date);
            TestFormatTokens::TearDown();
        }

        OCI_Date*      date{ nullptr };
        OCI_Timestamp* tmsp{ nullptr };
        OCI_Interval*  itv{ nullptr };
        OCI_Number*    num{ nullptr };
    };

    TEST_F(TestFormatHandles, FormatDateToken_ProducesDateLiteral)
    {
        /* %t -> to_date() */

        ASSERT_TRUE(OCI_StatementExecuteFormat(stmt, OCI_TEXT("select %t from dual"), date));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));
        ASSERT_FALSE(OCI_ResultsetIsColumnNull(rs, 0));
    }

    TEST_F(TestFormatHandles, FormatTimestampToken_ProducesTimestampLiteral)
    {
        /* %p -> to_timestamp() */

        ASSERT_TRUE(OCI_StatementExecuteFormat(stmt, OCI_TEXT("select %p from dual"), tmsp));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));
        ASSERT_FALSE(OCI_ResultsetIsColumnNull(rs, 0));
    }

    TEST_F(TestFormatHandles, FormatIntervalToken_ProducesIntervalLiteral)
    {
        /* %v -> interval text */

        ASSERT_TRUE(OCI_StatementExecuteFormat(stmt, OCI_TEXT("select to_dsinterval('%v') from dual"), itv));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));
        ASSERT_FALSE(OCI_ResultsetIsColumnNull(rs, 0));
    }

    TEST_F(TestFormatHandles, FormatRefToken_ProducesRefLiteral)
    {
        /* %r -> hex refid; fetch a real REF first */

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("select ref(t) from TestFormatRefTab t")));
        const auto refrs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, refrs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(refrs));

        const auto ref = OCI_ResultsetGetReference(refrs, 0);
        ASSERT_NE(nullptr, ref);

        ASSERT_TRUE(OCI_StatementExecuteFormat(stmt, OCI_TEXT("select '%r' from dual"), ref));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));
        ASSERT_FALSE(OCI_ResultsetIsColumnNull(rs, 0));
    }

    TEST_F(TestFormatHandles, FormatNumberToken_ProducesNumberLiteral)
    {
        /* %n -> number text */

        ASSERT_TRUE(OCI_StatementExecuteFormat(stmt, OCI_TEXT("select %n from dual"), num));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));
        ASSERT_EQ(7, OCI_ResultsetGetInt32(rs, 0));
    }

    TEST_F(TestFormatHandles, FormatNullDateToken_ProducesNull)
    {
        /* NULL handle arm: %t writes NULL */

        ASSERT_TRUE(OCI_StatementExecuteFormat(stmt, OCI_TEXT("select %t from dual"), static_cast<OCI_Date*>(NULL)));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));
        ASSERT_TRUE(OCI_ResultsetIsColumnNull(rs, 0));
    }

    TEST_F(TestFormatHandles, FormatNullTimestampToken_ProducesNull)
    {
        ASSERT_TRUE(OCI_StatementExecuteFormat(stmt, OCI_TEXT("select %p from dual"), static_cast<OCI_Timestamp*>(NULL)));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));
        ASSERT_TRUE(OCI_ResultsetIsColumnNull(rs, 0));
    }

    TEST_F(TestFormatHandles, FormatNullIntervalToken_ProducesNull)
    {
        ASSERT_TRUE(OCI_StatementExecuteFormat(stmt, OCI_TEXT("select %v from dual"), static_cast<OCI_Interval*>(NULL)));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));
        ASSERT_TRUE(OCI_ResultsetIsColumnNull(rs, 0));
    }

    TEST_F(TestFormatHandles, FormatNullRefToken_ProducesNull)
    {
        ASSERT_TRUE(OCI_StatementExecuteFormat(stmt, OCI_TEXT("select %r from dual"), static_cast<OCI_Reference*>(NULL)));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));
        ASSERT_TRUE(OCI_ResultsetIsColumnNull(rs, 0));
    }

    TEST_F(TestFormatHandles, FormatJsonToken_ProducesJsonLiteral)
    {
        /* %j -> quoted JSON text literal */

        SKIP_IF_FEATURE_UNAVAILABLE(GetEnvironment(nullptr), con, OCI_FEATURE_JSON);

        const auto json = OCI_JsonCreate(con);
        ASSERT_NE(nullptr, json);

        ASSERT_TRUE(OCI_JsonLoadText(json, OCI_TEXT("{\"a\":1}"), 0, OCI_JTV_ALLOW_NONE, OCI_JTE_DETECT));

        ASSERT_TRUE(OCI_StatementExecuteFormat(stmt, OCI_TEXT("select %j from dual"), json));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));
        ASSERT_FALSE(OCI_ResultsetIsColumnNull(rs, 0));

        ASSERT_TRUE(OCI_JsonFree(json));
    }

    TEST_F(TestFormatHandles, FormatVectorToken_ProducesVectorLiteral)
    {
        /* %V -> quoted '[...]' vector text literal */

        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_VECTOR);

#ifdef OCI_CHARSET_WIDE
        /* the formatted literal relies on OCIVectorToText, whose output is
           truncated by Oracle clients >= 23.7 in WIDE builds — a truncated
           literal cannot be parsed back by to_vector() */
        if (OCI_EnvironmentGetOCIRuntimeVersion(GetEnvironment(nullptr)) >= OCI_23_7)
        {
            return; /* vector text literal truncated on this client (known Oracle issue) */
        }
#endif

        const auto vect = OCI_VectorCreate(GetEnvironment(nullptr));
        ASSERT_NE(nullptr, vect);

        char values[4] = { 1, 2, 3, 4 };
        ASSERT_TRUE(OCI_VectorSetValues(vect, OCI_VEC_INT8, 4, values));

        ASSERT_TRUE(OCI_StatementExecuteFormat(stmt, OCI_TEXT("select to_vector(%V) from dual"), vect));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));
        ASSERT_FALSE(OCI_ResultsetIsColumnNull(rs, 0));

        ASSERT_TRUE(OCI_VectorFree(vect));
    }

    TEST_F(TestFormatHandles, FormatNullJsonToken_ProducesNull)
    {
        ASSERT_TRUE(OCI_StatementExecuteFormat(stmt, OCI_TEXT("select %j from dual"), static_cast<OCI_Json*>(NULL)));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));
        ASSERT_TRUE(OCI_ResultsetIsColumnNull(rs, 0));
    }

    TEST_F(TestFormatHandles, FormatNullVectorToken_ProducesNull)
    {
        ASSERT_TRUE(OCI_StatementExecuteFormat(stmt, OCI_TEXT("select %V from dual"), static_cast<OCI_Vector*>(NULL)));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));
        ASSERT_TRUE(OCI_ResultsetIsColumnNull(rs, 0));
    }

    /* --- invalid / unknown tokens --- */

    TEST_F(TestFormatTokens, UnknownFormatToken_FailsExecute)
    {
        ASSERT_FALSE(OCI_StatementPrepareFormat(stmt, OCI_TEXT("select %z from dual"), 0));
        ASSERT_NE(nullptr, OCI_GetLastError());
    }

    TEST_F(TestFormatTokens, ObjectFormatToken_FailsExecute)
    {
        /* documented but unimplemented token hits the same arm */

        ASSERT_FALSE(OCI_StatementPrepareFormat(stmt, OCI_TEXT("select %o from dual"), NULL));
    }

    TEST_F(TestFormatTokens, CollFormatToken_FailsExecute)
    {
        ASSERT_FALSE(OCI_StatementPrepareFormat(stmt, OCI_TEXT("select %c from dual"), NULL));
    }

    TEST_F(TestFormatTokens, TrailingPercentInFormat_FailsExecute)
    {
        ASSERT_FALSE(OCI_StatementPrepareFormat(stmt, OCI_TEXT("select 1 from dual where x = %")));
    }

    TEST_F(TestFormatTokens, UnknownLengthSuffix_ProducesEmptyExpansion)
    {
        /* %l / %h with unknown suffix expand to nothing (no parse error),
           leaving invalid SQL that fails when actually parsed */

        ASSERT_FALSE(OCI_StatementParseFormat(stmt, OCI_TEXT("select 1 from dual where dummy = %lx and 1 = 1")));
        ASSERT_FALSE(OCI_StatementParseFormat(stmt, OCI_TEXT("select 1 from dual where dummy = %hx and 1 = 1")));
    }
}
