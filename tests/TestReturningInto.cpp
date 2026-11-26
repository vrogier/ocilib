#include "ocilib_tests.h"
#include "NullArgs.h"

namespace TestCApi
{
    TEST(TestReturningInto, RegisterIntReturningInto_ReturnsValue)
    {
        ExecDML(OCI_TEXT("create table TestReturningIntoRegisterInt(code int, name varchar2(50))"));
        ExecDML(OCI_TEXT("truncate table TestReturningIntoRegisterInt"));
        ExecDML(OCI_TEXT("insert into TestReturningIntoRegisterInt values (1, 'name 1')"));
        ExecDML(OCI_TEXT("insert into TestReturningIntoRegisterInt values (2, 'name 2')"));

        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, conn);

        const auto stmt = OCI_StatementCreate(conn);
        ASSERT_NE(nullptr, stmt);

        ASSERT_TRUE(OCI_StatementPrepare(stmt, OCI_TEXT("update TestReturningIntoRegisterInt set code = code + 10, name = name || ' updated' returning code into :code")));
        ASSERT_TRUE(OCI_StatementRegisterInt32(stmt, OCI_TEXT(":code")));
        ASSERT_TRUE(OCI_StatementExecutePrepared(stmt));

        auto rslt = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rslt);

        /* Oracle does not guarantee the row order of a RETURNING resultset:
           collect the values and compare them order-insensitively */

        std::vector<OCI_Int32> codes;
        while (OCI_ResultsetFetchNext(rslt))
        {
            codes.push_back(OCI_ResultsetGetInt32(rslt, 0));
        }

        std::sort(codes.begin(), codes.end());
        ASSERT_EQ((std::vector<OCI_Int32>{ 11, 12 }), codes);

        ASSERT_EQ(2, OCI_StatementGetAffectedRows(stmt));

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("select count(*) from TestReturningIntoRegisterInt where name like '%updated'")));

        rslt = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rslt);

        ASSERT_TRUE(OCI_ResultsetFetchNext(rslt));
        ASSERT_EQ(2, OCI_ResultsetGetInt32(rslt, 0));

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

        ExecDML(OCI_TEXT("drop table TestReturningIntoRegisterInt"));
    }

    class TestReturningIntoNullArgs : public ::testing::TestWithParam<NullArgCase> {};

    TEST_P(TestReturningIntoNullArgs, CalledWithNullHandle_ReturnsFailure)
    {
        RunNullArgCase(GetParam());
    }

    INSTANTIATE_TEST_CASE_P(NullArgs, TestReturningIntoNullArgs,
        ::testing::ValuesIn(NullArgCases
        {
            { "RegisterBigInt", [] { return !OCI_StatementRegisterInt64(nullptr, OCI_TEXT("x")); } },
            { "RegisterDate", [] { return !OCI_StatementRegisterDate(nullptr, OCI_TEXT("x")); } },
            { "RegisterDouble", [] { return !OCI_StatementRegisterDouble(nullptr, OCI_TEXT("x")); } },
            { "RegisterFile", [] { return !OCI_StatementRegisterFile(nullptr, OCI_TEXT("x"), 1); } },
            { "RegisterFloat", [] { return !OCI_StatementRegisterFloat(nullptr, OCI_TEXT("x")); } },
            { "RegisterInt", [] { return !OCI_StatementRegisterInt32(nullptr, OCI_TEXT("x")); } },
            { "RegisterInterval", [] { return !OCI_StatementRegisterInterval(nullptr, OCI_TEXT("x"), 1); } },
            { "RegisterJson", [] { return !OCI_StatementRegisterJson(nullptr, OCI_TEXT("x")); } },
            { "RegisterLob", [] { return !OCI_StatementRegisterLob(nullptr, OCI_TEXT("x"), 1); } },
            { "RegisterNumber", [] { return !OCI_StatementRegisterNumber(nullptr, OCI_TEXT("x")); } },
            { "RegisterObject", [] { return !OCI_StatementRegisterObject(nullptr, OCI_TEXT("x"), nullptr); } },
            { "RegisterRaw", [] { return !OCI_StatementRegisterRaw(nullptr, OCI_TEXT("x"), 1); } },
            { "RegisterRef", [] { return !OCI_StatementRegisterReference(nullptr, OCI_TEXT("x"), nullptr); } },
            { "RegisterShort", [] { return !OCI_StatementRegisterInt16(nullptr, OCI_TEXT("x")); } },
            { "RegisterString", [] { return !OCI_StatementRegisterString(nullptr, OCI_TEXT("x"), 1); } },
            { "RegisterTimestamp", [] { return !OCI_StatementRegisterTimestamp(nullptr, OCI_TEXT("x"), 1); } },
            { "RegisterUnsignedBigInt", [] { return !OCI_StatementRegisterUInt64(nullptr, OCI_TEXT("x")); } },
            { "RegisterUnsignedInt", [] { return !OCI_StatementRegisterUInt32(nullptr, OCI_TEXT("x")); } },
            { "RegisterUnsignedShort", [] { return !OCI_StatementRegisterUInt16(nullptr, OCI_TEXT("x")); } },
            { "RegisterVector", [] { return !OCI_StatementRegisterVector(nullptr, OCI_TEXT("x")); } },
        }));

}