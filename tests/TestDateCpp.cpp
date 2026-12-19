#include "ocilib_tests.h"

namespace TestCppApi
{
    using namespace ocilib;

    TEST(TestDateCpp, ToStringOnNullDate_ReturnsEmptyString)
    {
        Date d;
        ASSERT_EQ(String(OCI_TEXT("NULL")), d.ToString());
    }

    TEST(TestDateCpp, CloneOnPopulatedDate_CopiesValue)
    {
        Environment& env = GetEnvironmentCpp();

        auto date = Date::SysDate(env);

        const auto clone = date.Clone();
        ASSERT_FALSE(clone.IsNull());
        EXPECT_TRUE(date == clone);
    }

    TEST(TestDateCpp, CloneThenModifyOriginal_CloneKeepsValue)
    {
        Environment& env = GetEnvironmentCpp();

        auto date = Date::SysDate(env);

        const auto clone = date.Clone();
        ASSERT_FALSE(clone.IsNull());

        date.AddDays(10);
        EXPECT_TRUE(date != clone);
    }

    TEST(TestDateCpp, CopyAndCloneOfFetchedDate_SurviveConnection)
    {
        Environment& env = GetEnvironmentCpp();

        Date clone;
        Date copy;

        {
            auto conn = Connection(AuthInfo(env, USR, PWD), DBS);

            {
                Statement st(conn);
                st.Execute(OCI_TEXT("select sysdate from dual"));

                auto rs = st.GetResultset();
                ASSERT_TRUE(rs.Next());

                auto fetched = rs.Get<Date>(0);
                ASSERT_FALSE(fetched.IsNull());

                clone = fetched.Clone();
                copy  = fetched;
            }
        }

        ASSERT_FALSE(clone.IsNull());
        ASSERT_FALSE(copy.IsNull());
        EXPECT_TRUE(clone.IsValid());
        EXPECT_TRUE(copy.IsValid());
    }

}