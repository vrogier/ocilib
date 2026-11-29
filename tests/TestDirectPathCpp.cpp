#include "ocilib_tests.h"
#include "ocilib.hpp"

using namespace ocilib;

namespace TestCppApi
{
    using namespace ocilib;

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


    TEST(TestDirectPathCpp, CreateThenConvertThenLoad_InsertsRows)
    {
        ExecDML(OCI_TEXT("create table TestDirectPathTableCpp (val_int int, val_str varchar2(50), val_date date)"));
        ExecDML(OCI_TEXT("truncate table TestDirectPathTableCpp"));

        Environment& env = GetEnvironmentCpp();
        auto conn = Connection(AuthInfo(env, USR, PWD), DBS);

        auto typeInfo = TypeInfo(conn, OCI_TEXT("TestDirectPathTableCpp"), TypeInfo::Table);

        constexpr auto ArraySize = 10u;
        constexpr auto ColCount = 3u;
        constexpr auto ColSize1 = 20u;
        constexpr auto ColSize2 = 30u;
        constexpr auto ColSize3 = 8u;

        auto dp = DirectPath(typeInfo, ColCount, ArraySize);

        dp.SetBufferSize(64000);
        dp.SetNoLog(true);
        dp.SetParallel(true);

        dp.SetColumn(0, OCI_TEXT("val_int"), ColSize1);
        dp.SetColumn(1, OCI_TEXT("val_str"), ColSize2);
        dp.SetColumn(2, OCI_TEXT("val_date"), ColSize3, OCI_TEXT("YYYYMMDD"));

        dp.Prepare();

        ASSERT_NE(0u, dp.GetMaxRows());

        OCI_Char val1[ColSize1 + 1];
        OCI_Char val2[ColSize2 + 1];
        OCI_Char val3[ColSize3 + 1];

        for (OCI_UInt32 i = 0; i < ArraySize; i++)
        {
            dp.Reset();

            for (OCI_UInt32 j = 0; j < dp.GetMaxRows(); j++)
            {
                osprintf(val1, OCI_TEXT("%04d"), i + (i * 100));
                osprintf(val2, OCI_TEXT("value %05d"), j + (i * 100));
                osprintf(val3, OCI_TEXT("%04d%02d%02d"), (j % 23) + 1 + 2000, (j % 11) + 1, (j % 23) + 1);

                dp.SetEntry(j, 0, String(val1));
                dp.SetEntry(j, 1, String(val2));
                dp.SetEntry(j, 2, String(val3));
            }

            DirectPath::Result res = dp.Convert();
            while (res == DirectPath::ResultFull)
            {
                dp.Load();
                res = dp.Convert();
            }
            ASSERT_EQ(DirectPath::ResultComplete, res);
            dp.Load();
        }

        dp.Finish();

        ASSERT_EQ(ArraySize * ArraySize, dp.GetRowCount());

        ExecDML(OCI_TEXT("drop table TestDirectPathTableCpp"));
    }
}