#include "ocilib_tests.h"

namespace TestCApi
{
    TEST(TestPlSqlTables, BindInOutStringTable_RoundTripsStrings)
    {
        ExecDML
        (
            OCI_TEXT("create package test_plsqltables as")
            OCI_TEXT("  type string_tab is table of varchar2(50) index by binary_integer;")
            OCI_TEXT("  procedure combine_values(value1 in string_tab, value2 in string_tab, result out string_tab);")
            OCI_TEXT("end;")
        );

        ExecDML
        (
            OCI_TEXT("create package body test_plsqltables as")
            OCI_TEXT("  procedure combine_values(value1 in string_tab, value2 in string_tab, result out string_tab) is")
            OCI_TEXT("    begin")
            OCI_TEXT("      for i in 1 ..value1.count")
            OCI_TEXT("      loop")
            OCI_TEXT("        result(i) := value1(i) || ' - ' || value2(i);")
            OCI_TEXT("      end loop;")
            OCI_TEXT("    end;")
            OCI_TEXT("end;")
        );

        const OCI_UInt32 ArraySize = 10;
        const OCI_UInt32 StringSize = 50;

        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, conn);

        const auto stmt = OCI_StatementCreate(conn);
        ASSERT_NE(nullptr, stmt);

        OCI_Char tab_names[ArraySize][StringSize + 1];
        OCI_Char tab_values[ArraySize][StringSize + 1];
        OCI_Char tab_results[ArraySize][StringSize + 1];


        ASSERT_TRUE(OCI_StatementPrepare(stmt, OCI_TEXT("BEGIN test_plsqltables.combine_values(:tab_names, :tab_values, :tab_results); END;")));

        /* set values */

        for (OCI_UInt32 i = 0; i < ArraySize; i++)
        {
            osprintf(tab_names[i], OCI_TEXT("name  %03d"), i + 1);
            osprintf(tab_values[i], OCI_TEXT("value %03d"), i + 1);

            tab_results[i][0] = 0;
        }

        /* prepare call and bind local arrays */

        ASSERT_NE(nullptr, OCI_StatementBindStringArray(stmt, OCI_TEXT(":tab_names"), reinterpret_cast<OCI_Char*>(tab_names), StringSize, ArraySize));
        ASSERT_NE(nullptr, OCI_StatementBindStringArray(stmt, OCI_TEXT(":tab_values"), reinterpret_cast<OCI_Char*>(tab_values), StringSize, ArraySize));
        ASSERT_NE(nullptr, OCI_StatementBindStringArray(stmt, OCI_TEXT(":tab_results"), reinterpret_cast<OCI_Char*>(tab_results), StringSize, ArraySize));

        ASSERT_TRUE(OCI_BindSetDirection(OCI_StatementGetBind(stmt, 0), OCI_BDM_IN));
        ASSERT_TRUE(OCI_BindSetDirection(OCI_StatementGetBind(stmt, 1), OCI_BDM_IN));
        ASSERT_TRUE(OCI_BindSetDirection(OCI_StatementGetBind(stmt, 2), OCI_BDM_OUT));

        /* execute */

        ASSERT_TRUE(OCI_StatementExecutePrepared(stmt));

        OCI_Char buffer[512];

        for (OCI_UInt32 i = 0; i < ArraySize; i++)
        {
            osprintf(buffer, OCI_TEXT("name  %03d - value %03d"), i + 1, i + 1);
            ASSERT_EQ(String(buffer), tab_results[i]);
        }

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

        ExecDML(OCI_TEXT("drop package test_plsqltables"));
    }
}