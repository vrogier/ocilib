#include "ocilib_tests.h"

namespace TestCppApi
{
    using namespace ocilib;

    TEST(TestStatementCpp, GetBatchErrorsWithoutBatch_ReturnsEmpty)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto stmt = Statement(con);

        ASSERT_TRUE(stmt.GetBatchErrors().empty());
    }

    TEST(TestStatementCpp, GetBatchErrorsAfterArrayDmlFailure_ReturnsBatchErrors)
    {
        ExecDML(OCI_TEXT("drop table TestStatementCppBatch"));
        ExecDML(OCI_TEXT("create table TestStatementCppBatch (id int not null)"));

        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto stmt = Statement(con);

        static std::vector<OCI_Int32> values = { 2, 0, 3 };

        stmt.Prepare(OCI_TEXT("insert into TestStatementCppBatch values (:x)"));
        stmt.SetBindArraySize(static_cast<OCI_UInt32>(values.size()));
        auto bind = stmt.Bind(OCI_TEXT(":x"), values, BindInfo::In);
        bind.SetDataNull(true, 1);

        try
        {
            stmt.ExecutePrepared();
        }
        catch (const Exception&)
        {
        }

        const auto errors = stmt.GetBatchErrors();
        ASSERT_EQ(1u, errors.size());
        ASSERT_FALSE(errors[0].GetMessage().empty());

        ExecDML(OCI_TEXT("drop table TestStatementCppBatch"));
    }
}
