#include "ocilib_tests.h"
#include "ocilib.hpp"

using namespace ocilib;

namespace TestCApi
{
    enum DirectPathErrorTestMode
    {
        Default = 0,
        InsufficientBufferError = 1,
        ConversionError = 2,
        LoadError = 4,
        ForceLoad = 8
    };

    class TestDirectPathErrorModes : public ::testing::TestWithParam<OCI_Int32> {};

    static std::vector<OCI_Int32> DirectPathErrorTestModes
    {
        DirectPathErrorTestMode::Default,
      //  DirectPathErrorTestMode::InsufficientBufferError,
      //  DirectPathErrorTestMode::InsufficientBufferError | DirectPathErrorTestMode::ForceLoad,
        DirectPathErrorTestMode::ConversionError,
        DirectPathErrorTestMode::ConversionError | DirectPathErrorTestMode::ForceLoad,
        DirectPathErrorTestMode::LoadError,
        DirectPathErrorTestMode::LoadError | DirectPathErrorTestMode::ForceLoad
    };

    TEST(TestDirectPath, CreateThenConvertThenLoad_InsertsRows)
    {
        auto constexpr ArraySize = 10u;
        auto constexpr LoadSize = 10u;
        auto constexpr ColCount = 3u;
        auto constexpr ColSize1 = 20u;
        auto constexpr ColSize2 = 30u;
        auto constexpr ColSize3 = 8u;

        ExecDML(OCI_TEXT("create table TestDirectPathTable1 (val_int int, val_str varchar2(50), val_date date)"));
        ExecDML(OCI_TEXT("truncate table TestDirectPathTable1"));

        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, conn);

        OCI_Char val1[ColSize1 + 1];
        OCI_Char val2[ColSize2 + 1];
        OCI_Char val3[ColSize3 + 1];

        OCI_UInt32 i = 0, j = 0, nb_rows = ArraySize;
        OCI_Boolean res = TRUE;

        const auto table = OCI_TypeInfoGet(conn, OCI_TEXT("TestDirectPathTable1"), OCI_TIF_TABLE);
        ASSERT_NE(nullptr, table);

        const auto dp = OCI_DirectPathCreate(table, NULL, ColCount, nb_rows);
        ASSERT_NE(nullptr, dp);

        /* optional attributes to set */

        ASSERT_TRUE(OCI_DirectPathSetBufferSize(dp, 64000));
        ASSERT_TRUE(OCI_DirectPathSetNoLog(dp, TRUE));
        ASSERT_TRUE(OCI_DirectPathSetParallel(dp, TRUE));

        /* describe the target table */

        ASSERT_TRUE(OCI_DirectPathSetColumn(dp, 0, OCI_TEXT("val_int"), ColSize1, nullptr));
        ASSERT_TRUE(OCI_DirectPathSetColumn(dp, 1, OCI_TEXT("val_str"), ColSize2, nullptr));
        ASSERT_TRUE(OCI_DirectPathSetColumn(dp, 2, OCI_TEXT("val_date"), ColSize3, OCI_TEXT("YYYYMMDD")));

        /* prepare the load */

        ASSERT_TRUE(OCI_DirectPathPrepare(dp));

        nb_rows = OCI_DirectPathGetMaxRows(dp);
        ASSERT_NE(0, nb_rows);

        for (i = 0; i < LoadSize; i++)
        {
            ASSERT_TRUE(OCI_DirectPathReset(dp));

            for (j = 0; j < nb_rows; j++)
            {
                /* fill test values */

                osprintf(val1, OCI_TEXT("%04d"), i + (i * 100));
                osprintf(val2, OCI_TEXT("value %05d"), j + (i * 100));
                osprintf(val3, OCI_TEXT("%04d%02d%02d"), (j % 23) + 1 + 2000, (j % 11) + 1, (j % 23) + 1);

                ASSERT_TRUE(OCI_DirectPathSetEntry(dp, j, 0, val1, (OCI_UInt32)ostrlen(val1), TRUE));
                ASSERT_TRUE(OCI_DirectPathSetEntry(dp, j, 1, val2, (OCI_UInt32)ostrlen(val2), TRUE));
                ASSERT_TRUE(OCI_DirectPathSetEntry(dp, j, 2, val3, (OCI_UInt32)ostrlen(val3), TRUE));
            }

            /* load data to the server */

            while (res)
            {
                OCI_Int32 state = OCI_DirectPathConvert(dp);

                if ((state == OCI_DPR_FULL) || (state == OCI_DPR_COMPLETE))
                    res = OCI_DirectPathLoad(dp);

                if (state == OCI_DPR_COMPLETE)
                    break;

                if (state == OCI_DPR_ERROR)
                    break;
            }
        }

        /* commits changes */

        ASSERT_TRUE(OCI_DirectPathFinish(dp));

        ASSERT_EQ(ArraySize * LoadSize, OCI_DirectPathGetRowCount(dp));

        /* cleanup */

        ASSERT_TRUE(OCI_DirectPathFree(dp));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

        ExecDML(OCI_TEXT("drop table TestDirectPathTable1"));
    }

    void CheckAllErrorWorkflows(OCI_Connection* con, OCI_DirectPath* dp, OCI_Int32 expected, OCI_Int32 result, const char* str)
    {
        ASSERT_EQ(expected, result) << str;
    }

    void CheckAllErrorWorkflowsData(OCI_Connection* con, OCI_DirectPath* dp, OCI_Boolean gen_conv_error, OCI_Boolean gen_load_error, OCI_Boolean force)
    {
        auto constexpr ArraySize = 10u;
        auto constexpr LoadSize = 10u;
        auto constexpr TotalCount = ArraySize * LoadSize;
        auto constexpr ErrCount = 2u;

        OCI_Int32 nb_rows = 0;

        OCI_ConnectionImmediate(con, OCI_TEXT("select count(*) from TestDirectPathTable2"), OCI_ARG_INT32, &nb_rows);
        CheckAllErrorWorkflows(con, dp, ((gen_conv_error && force) || gen_load_error) ? (TotalCount - ErrCount) : TotalCount, nb_rows, "total rows in database");

        OCI_ConnectionImmediateFormat(con, OCI_TEXT("select count(distinct val_int) from TestDirectPathTable2"), OCI_ARG_INT32, &nb_rows);
        CheckAllErrorWorkflows(con, dp, ((gen_conv_error && force) || gen_load_error) ? (TotalCount - ErrCount) : TotalCount, nb_rows, "distinct rows in database");
    }

    TEST_P(TestDirectPathErrorModes, LoadWithErrorMode_ReportsErrorRows)
    {
        auto constexpr ArraySize = 10u;
        auto constexpr LoadSize = 10u;
        auto constexpr ColCount = 3u;
        auto constexpr ColSize1 = 20u;
        auto constexpr ColSize2 = 30u;
        auto constexpr ColSize3 = 8u;
        auto constexpr ErrCount = 2u;
        auto constexpr TotalCount = ArraySize * LoadSize;

        auto mode = GetParam();

        ExecDML(OCI_TEXT("create table TestDirectPathTable2(val_int int not null, val_str varchar2(30), val_date date) partition by range(val_int) ( partition test_dp_1 values less than (501),  partition test_dp_2 values less than (1001))"));
        ExecDML(OCI_TEXT("truncate table TestDirectPathTable2"));

        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, conn);

        OCI_Char val1[ColSize1 + 1];
        OCI_Char val2[ColSize2 + 1];
        OCI_Char val3[ColSize3 + 1];

        OCI_UInt32 i = 0, j = 0, nb_rows = ArraySize;

        const auto table = OCI_TypeInfoGet(conn, OCI_TEXT("TestDirectPathTable2"), OCI_TIF_TABLE);
        ASSERT_NE(nullptr, table);

        const auto dp = OCI_DirectPathCreate(table, NULL, ColCount, nb_rows);
        ASSERT_NE(nullptr, dp);

        bool force = mode & DirectPathErrorTestMode::ForceLoad;
        bool gen_buffer_error = mode & DirectPathErrorTestMode::InsufficientBufferError;
        bool gen_conv_error = mode & DirectPathErrorTestMode::ConversionError;
        bool gen_load_error = mode & DirectPathErrorTestMode::LoadError;

        /* optional attributes to set */

        ASSERT_TRUE(OCI_DirectPathSetBufferSize(dp, gen_buffer_error ? 100 : 64000));
        ASSERT_TRUE(OCI_DirectPathSetConvertMode(dp, force ? OCI_DCM_FORCE : OCI_DCM_DEFAULT));

        /* describe the target table */

        ASSERT_TRUE(OCI_DirectPathSetColumn(dp, 0, OCI_TEXT("val_int"), ColSize1, nullptr));
        ASSERT_TRUE(OCI_DirectPathSetColumn(dp, 1, OCI_TEXT("val_str"), ColSize2, nullptr));
        ASSERT_TRUE(OCI_DirectPathSetColumn(dp, 2, OCI_TEXT("val_date"), ColSize3, OCI_TEXT("YYYYMMDD")));

        /* prepare the load */

        ASSERT_TRUE(OCI_DirectPathPrepare(dp));

        nb_rows = OCI_DirectPathGetMaxRows(dp);
        ASSERT_NE(0, nb_rows);

        for (i = 0; i < LoadSize; i++)
        {
            ASSERT_TRUE(OCI_DirectPathReset(dp));

            /* set the values for the current load iteration */
            for (j = 0; j < nb_rows; j++)
            {
                /* conversion and loading errors are performed on the first load for rows 5 and 8 */
                if (i == 0 && (j == 5 || j == 8) && gen_conv_error)
                {
                    /* generate a conversion error - not null clause violation on column val_int  */
                    ASSERT_TRUE(OCI_DirectPathSetEntry(dp, j, 2, NULL, 0, TRUE));
                    ASSERT_TRUE(OCI_DirectPathSetEntry(dp, j, 0, NULL, 0, TRUE));
                    ASSERT_TRUE(OCI_DirectPathSetEntry(dp, j, 1, NULL, 0, TRUE));
                }
                else if (i == 0 && (j == 5 || j == 8) && gen_load_error)
                {
                    /* generate a load error - if partitioning available, insert value out of declared partitions ranges */
                    osprintf(val1, OCI_TEXT("%04d"), 2500);
                    osprintf(val2, OCI_TEXT("value %05d"), j + (i * ArraySize));
                    osprintf(val3, OCI_TEXT("%04d%02d%02d"), (j % 23) + 1 + 2000, (j % 11) + 1, (j % 23) + 1);

                    ASSERT_TRUE(OCI_DirectPathSetEntry(dp, j, 0, val1, (OCI_UInt32)ostrlen(val1), TRUE));
                    ASSERT_TRUE(OCI_DirectPathSetEntry(dp, j, 1, val2, (OCI_UInt32)ostrlen(val2), TRUE));
                    ASSERT_TRUE(OCI_DirectPathSetEntry(dp, j, 2, val3, (OCI_UInt32)ostrlen(val3), TRUE));
                }
                else
                {
                    /* default loading */
                    osprintf(val1, OCI_TEXT("%04d"), j + (i * ArraySize));
                    osprintf(val2, OCI_TEXT("value %05d"), j + (i * ArraySize));
                    osprintf(val3, OCI_TEXT("%04d%02d%02d"), (j % 23) + 1 + 2000, (j % 11) + 1, (j % 23) + 1);

                    ASSERT_TRUE(OCI_DirectPathSetEntry(dp, j, 0, val1, (OCI_UInt32)ostrlen(val1), TRUE));
                    ASSERT_TRUE(OCI_DirectPathSetEntry(dp, j, 1, val2, (OCI_UInt32)ostrlen(val2), TRUE));
                    ASSERT_TRUE(OCI_DirectPathSetEntry(dp, j, 2, val3, (OCI_UInt32)ostrlen(val3), TRUE));
                }
            }

            /* load data to the server */
            while (TRUE)
            {
                OCI_UInt32 nb_conv = 0;
                OCI_Int32 nb_error = 0;

                /* convert data*/
                OCI_Int32 state = OCI_DirectPathConvert(dp);

                /* retrieve the number of converted rows */
                nb_conv += OCI_DirectPathGetAffectedRows(dp);

                /* conversion or loading errors are performed on the first load */
                if (i == 0)
                {
                    if (gen_conv_error && !force && state == OCI_DPR_ERROR)
                    {
                        /* on conversion error in default mode, correct values for next conversion */
                        OCI_Int32 row = OCI_DirectPathGetErrorRow(dp);

                        osprintf(val1, OCI_TEXT("%04d"), row);
                        osprintf(val2, OCI_TEXT("value %05d"), row);
                        osprintf(val3, OCI_TEXT("%04d%02d%02d"), (row % 23) + 1 + 2000, (row % 11) + 1, (row % 23) + 1);

                        ASSERT_TRUE(OCI_DirectPathSetEntry(dp, row, 0, val1, (OCI_UInt32)ostrlen(val1), TRUE));
                        ASSERT_TRUE(OCI_DirectPathSetEntry(dp, row, 1, val2, (OCI_UInt32)ostrlen(val2), TRUE));
                        ASSERT_TRUE(OCI_DirectPathSetEntry(dp, row, 2, val3, (OCI_UInt32)ostrlen(val3), TRUE));

                        nb_conv = 0;
                    }

                    if (gen_conv_error && force && state == OCI_DPR_COMPLETE)
                    {
                        /* on conversion error in force mode, check we got the expected errors*/
                        OCI_Int32 err_row = OCI_DirectPathGetErrorRow(dp);
                        OCI_Int32 err_col = OCI_DirectPathGetErrorColumn(dp);

                        while (err_row != -1)
                        {
                            CheckAllErrorWorkflows(conn, dp, nb_error == 0 ? 5 : 8, err_row, "erred converted row index (force mode)");
                            CheckAllErrorWorkflows(conn, dp, err_col, 0, "erred column index in force mode");

                            err_row = OCI_DirectPathGetErrorRow(dp);
                            err_col = OCI_DirectPathGetErrorColumn(dp);

                            nb_error++;
                        }

                        CheckAllErrorWorkflows(conn, dp, ErrCount, nb_error, "conversion errors in force mode");
                    }
                }

                if (state == OCI_DPR_FULL)
                {
                    /* buffer is too small - load the stream */

                    state = OCI_DirectPathLoad(dp);

                    /* as the stream cannot accept all rows in one go,
                    we need to do conversion+load until all rows are processed */

                    while (nb_conv < ArraySize)
                    {
                        for (j = 0; j < nb_rows - nb_conv; j++)
                        {
                            osprintf(val1, OCI_TEXT("%04d"), (j + nb_conv) + (i * ArraySize));
                            osprintf(val2, OCI_TEXT("value %05d"), (j + nb_conv) + (i * ArraySize));
                            osprintf(val3, OCI_TEXT("%04d%02d%02d"), ((j + nb_conv) % 23) + 1 + 2000, ((j + nb_conv) % 11) + 1, ((j + nb_conv) % 23) + 1);

                            ASSERT_TRUE(OCI_DirectPathSetEntry(dp, j, 0, val1, (OCI_UInt32)ostrlen(val1), TRUE));
                            ASSERT_TRUE(OCI_DirectPathSetEntry(dp, j, 1, val2, (OCI_UInt32)ostrlen(val2), TRUE));
                            ASSERT_TRUE(OCI_DirectPathSetEntry(dp, j, 2, val3, (OCI_UInt32)ostrlen(val3), TRUE));
                        }

                        /* convert again */

                        state = OCI_DirectPathConvert(dp);

                        nb_conv = OCI_DirectPathGetAffectedRows(dp);

                        /* load again */

                        state = OCI_DirectPathLoad(dp);
                    }

                    break;
                }
                else if (state == OCI_DPR_COMPLETE)
                {
                    /* conversion is complete */

                    CheckAllErrorWorkflows(conn, dp, (gen_conv_error && i == 0 && force) ? (ArraySize - ErrCount) : ArraySize, nb_conv, "converted rows");

                    state = OCI_DirectPathLoad(dp);

                    if (gen_load_error && i == 0)
                    {
                        /* on loading error in force mode, check we got the expected errors*/
                        OCI_Int32 err_row = OCI_DirectPathGetErrorRow(dp);

                        while (err_row != -1)
                        {
                            CheckAllErrorWorkflows(conn, dp, nb_error == 0 ? 5 : 8, err_row, "erred loaded row index");

                            err_row = OCI_DirectPathGetErrorRow(dp);

                            nb_error++;
                        }

                        CheckAllErrorWorkflows(conn, dp, ErrCount, nb_error, "loading errors in force mode");
                    }

                    CheckAllErrorWorkflows(conn, dp, (gen_load_error && i == 0) ? nb_conv - ErrCount : nb_conv, OCI_DirectPathGetAffectedRows(dp), "loaded rows");

                    break;
                }
            }
        }

        /* commits changes */

        ASSERT_TRUE(OCI_DirectPathFinish(dp));

        /* verify loading results */
        CheckAllErrorWorkflows(conn, dp, ((gen_conv_error && force) || gen_load_error) ? (TotalCount - ErrCount) : TotalCount, OCI_DirectPathGetRowCount(dp), "total loaded rows");

        /* check data integrity in database */
        CheckAllErrorWorkflowsData(conn, dp, gen_conv_error, gen_load_error, force);

        /* cleanup */

        ASSERT_TRUE(OCI_DirectPathFree(dp));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

        ExecDML(OCI_TEXT("drop table TestDirectPathTable2"));
    }

    INSTANTIATE_TEST_CASE_P(TestDirectPathErrorModes, TestDirectPathErrorModes, ::testing::ValuesIn(DirectPathErrorTestModes));

}