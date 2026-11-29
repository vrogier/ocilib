#include "ocilib_tests.h"

namespace TestCppApi
{
    using namespace ocilib;

    TEST(TestColumnCpp, ColumnGettersOnSelectedColumn_ReturnMetadata)
    {
        ExecDML(OCI_TEXT("CREATE TABLE TestCppApiCovColInfo(id NUMBER, name VARCHAR2(50), dt DATE)"));

        Environment& env = GetEnvironmentCpp();
        auto conn = Connection(AuthInfo(env, USR, PWD), DBS);

        auto st = Statement(conn);
        st.Execute(OCI_TEXT("SELECT * FROM TestCppApiCovColInfo"));
        auto rs = st.GetResultset();

        ASSERT_EQ(3u, rs.GetColumnCount());

        auto col = rs.GetColumn(0);
        ASSERT_EQ(String(OCI_TEXT("ID")), col.GetName());
        ASSERT_TRUE(col.GetType() == TypeNumeric);
        ASSERT_FALSE(col.GetSQLType().empty());
        ASSERT_FALSE(col.GetFullSQLType().empty());
        ASSERT_GE(col.GetSize(), 0u);
        ASSERT_GE(col.GetPrecision(), 0);
        ASSERT_EQ(-127, col.GetScale());
        ASSERT_TRUE(col.IsNullable());
        ASSERT_FALSE(col.IsCharSemanticUsed());

        col = rs.GetColumn(1);
        ASSERT_EQ(String(OCI_TEXT("NAME")), col.GetName());
        ASSERT_TRUE(col.GetType() == TypeString);
        ASSERT_GE(col.GetSize(), 0u);
        ASSERT_TRUE(col.IsNullable());

        col = rs.GetColumn(2);
        ASSERT_EQ(String(OCI_TEXT("DT")), col.GetName());
        ASSERT_TRUE(col.GetType() == TypeDate);

        ASSERT_TRUE(col.GetPropertyFlags() == Column::NoFlags);

        ExecDML(OCI_TEXT("DROP TABLE TestCppApiCovColInfo"));
    }
}
