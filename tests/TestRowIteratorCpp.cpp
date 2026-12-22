#include "ocilib_tests.h"

using namespace ocilib;

namespace TestCppApi
{

    static Resultset GetRowsResultset(Statement& st, UInt32 count)
    {
        return st.ExecuteAndGetResultset(OCI_TEXT("select rownum, 'Row ' || rownum from (select 1 from dual connect by level <= ") +
                                         TO_STRING(count) + OCI_TEXT(")"));
    }

    TEST(TestRowIterator, IterateAllRowsByIndex_VisitsEveryRow)
    {
        auto& env = GetEnvironmentCpp();

        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto st = Statement(con);
        auto rs = GetRowsResultset(st, 5);

        UInt32 count = 0;
        for (auto&& row : rs.Rows())
        {
            ++count;
            ASSERT_EQ(static_cast<int>(count), row.Get<int>(0));
        }

        ASSERT_EQ(5u, count);
    }

    TEST(TestRowIterator, IterateAllRowsByColumnName_VisitsEveryRow)
    {
        auto& env = GetEnvironmentCpp();

        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto st = Statement(con);
        st.Execute(OCI_TEXT("select rownum as num, 'Row ' || rownum as name from (select 1 from dual connect by level <= 3)"));
        auto rs = st.GetResultset();

        UInt32 count = 0;
        for (auto&& row : rs.Rows())
        {
            ++count;
            ASSERT_EQ(String(OCI_TEXT("Row ")) + TO_STRING(count), row.Get<String>(OCI_TEXT("name")));
            ASSERT_EQ(static_cast<int>(count), row.Get<int>(OCI_TEXT("num")));
        }

        ASSERT_EQ(3u, count);
    }

    TEST(TestRowIterator, IteratorOnEmptyResultset_YieldsNoRows)
    {
        auto& env = GetEnvironmentCpp();

        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto st = Statement(con);
        st.Execute(OCI_TEXT("select rownum from dual where 1 = 0"));
        auto rs = st.GetResultset();

        UInt32 count = 0;
        for ([[maybe_unused]] auto&& row : rs.Rows())
        {
            ++count;
        }

        ASSERT_EQ(0u, count);
        ASSERT_TRUE(rs.Rows().begin() == rs.Rows().end());
    }

    TEST(TestRowIterator, IteratorOnSingleRowResultset_YieldsOneRow)
    {
        auto& env = GetEnvironmentCpp();

        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto st = Statement(con);
        auto rs = GetRowsResultset(st, 1);

        auto it = rs.Rows().begin();
        ASSERT_TRUE(it != rs.Rows().end());
        ASSERT_EQ(1, (*it).Get<int>(0));
        ++it;
        ASSERT_TRUE(it == rs.Rows().end());
    }

    TEST(TestRowIterator, PrevOnScrollableIterator_MovesBackward)
    {
        auto& env = GetEnvironmentCpp();

        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto st = Statement(con);
        st.SetFetchMode(Statement::FetchScrollable);
        auto rs = GetRowsResultset(st, 5);

        auto it = rs.Rows().begin();
        ++it;
        ++it;
        ASSERT_EQ(3, (*it).Get<int>(0));
        --it;
        ASSERT_EQ(2, (*it).Get<int>(0));
    }

    TEST(TestRowIterator, RelativeSeekOnScrollableIterator_MovesByOffset)
    {
        auto& env = GetEnvironmentCpp();

        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto st = Statement(con);
        st.SetFetchMode(Statement::FetchScrollable);
        auto rs = GetRowsResultset(st, 20);

        auto it = rs.Rows().begin();
        it += 10;
        ASSERT_EQ(11, (*it).Get<int>(0));
        it -= 5;
        ASSERT_EQ(6, (*it).Get<int>(0));
    }

    TEST(TestRowIterator, SubscriptOnScrollableResultset_ReturnsRowAtOffset)
    {
        auto& env = GetEnvironmentCpp();

        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto st = Statement(con);
        st.SetFetchMode(Statement::FetchScrollable);
        auto rs = GetRowsResultset(st, 10);

        auto it = rs.Rows().begin();
        ASSERT_EQ(4, it[3].Get<int>(0));
    }

    TEST(TestRowIterator, RangeForOnScrollableResultset_VisitsEveryRow)
    {
        auto& env = GetEnvironmentCpp();

        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto st = Statement(con);
        st.SetFetchMode(Statement::FetchScrollable);
        auto rs = GetRowsResultset(st, 4);

        UInt32 count = 0;
        for (auto&& row : rs.Rows())
        {
            ++count;
            ASSERT_EQ(static_cast<int>(count), row.Get<int>(0));
        }

        ASSERT_EQ(4u, count);
    }

    TEST(TestRowIterator, PrevOnNonScrollableIterator_Throws)
    {
        auto& env = GetEnvironmentCpp();

        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto st = Statement(con);
        auto rs = GetRowsResultset(st, 5);

        auto it = rs.Rows().begin();
        ++it;
        ASSERT_THROW((void)(--it), Exception);
    }

    TEST(TestRowIterator, SeekOnNonScrollableIterator_Throws)
    {
        auto& env = GetEnvironmentCpp();

        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto st = Statement(con);
        auto rs = GetRowsResultset(st, 5);

        auto it = rs.Rows().begin();
        ASSERT_THROW((void)(it += 2), Exception);
    }

    TEST(TestRowIterator, SubscriptOnNonScrollableResultset_Throws)
    {
        auto& env = GetEnvironmentCpp();

        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto st = Statement(con);
        auto rs = GetRowsResultset(st, 5);

        auto it = rs.Rows().begin();
        ASSERT_THROW((void)(it[2]), Exception);
    }

    TEST(TestRowIterator, GetStringViewByIndex_ReturnsColumnText)
    {
        auto& env = GetEnvironmentCpp();

        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto st = Statement(con);
        auto rs = GetRowsResultset(st, 3);

        UInt32 count = 0;
        for (auto&& row : rs.Rows())
        {
            ++count;
            auto sv = row.Get<StringView>(1);
            ASSERT_EQ(ostring(OCI_TEXT("Row ")) + TO_STRING(count), ostring(sv));
        }
    }

    TEST(TestRowIterator, GetStringViewByName_ReturnsColumnText)
    {
        auto& env = GetEnvironmentCpp();

        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto st = Statement(con);
        st.Execute(OCI_TEXT("select 'abc' as name from dual"));
        auto rs = st.GetResultset();

        auto it = rs.Rows().begin();
        ASSERT_TRUE(it != rs.Rows().end());
        ASSERT_EQ(OCI_TEXT("abc"), (*it).Get<StringView>(OCI_TEXT("name")));
    }

    TEST(TestRowIterator, GetStringViewOnNullColumn_ReturnsEmpty)
    {
        auto& env = GetEnvironmentCpp();

        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto st = Statement(con);
        st.Execute(OCI_TEXT("select null as name from dual"));
        auto rs = st.GetResultset();

        auto it = rs.Rows().begin();
        ASSERT_TRUE(it != rs.Rows().end());
        ASSERT_TRUE((*it).Get<StringView>(OCI_TEXT("name")).empty());
    }


    TEST(TestRowIterator, RowAs_ReturnsTupleOfColumns)
    {
        auto& env = GetEnvironmentCpp();

        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto st = Statement(con);
        auto rs = GetRowsResultset(st, 3);

        UInt32 count = 0;
        for (auto&& row : rs.Rows())
        {
            ++count;
            auto [num, name] = row.As<int, String>();
            ASSERT_EQ(static_cast<int>(count), num);
            ASSERT_EQ(String(OCI_TEXT("Row ")) + TO_STRING(count), name);
        }

        ASSERT_EQ(3u, count);
    }

    TEST(TestRowIterator, RowsAs_IteratesTuplesWithStructuredBindings)
    {
        auto& env = GetEnvironmentCpp();

        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto st = Statement(con);
        auto rs = GetRowsResultset(st, 4);

        UInt32 count = 0;
        for (auto [num, name] : rs.Rows().As<int, String>())
        {
            ++count;
            ASSERT_EQ(static_cast<int>(count), num);
            ASSERT_EQ(String(OCI_TEXT("Row ")) + TO_STRING(count), name);
        }

        ASSERT_EQ(4u, count);
    }

    TEST(TestRowIterator, PostfixDereferenceOnTypedRows_ReturnsCurrentTuple)
    {
        auto& env = GetEnvironmentCpp();

        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto st = Statement(con);
        auto rs = GetRowsResultset(st, 3);

        auto rows = rs.Rows().As<int, String>();
        auto it = rows.begin();
        const auto tuple = *it++;

        EXPECT_EQ(1, std::get<0>(tuple));
        EXPECT_EQ(String(OCI_TEXT("Row 1")), std::get<1>(tuple));
        EXPECT_EQ(2, std::get<0>(*it));
    }

    TEST(TestRowIterator, RowAs_OptionalMapsNull)
    {
        auto& env = GetEnvironmentCpp();

        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto st = Statement(con);
        auto rs = st.ExecuteAndGetResultset(OCI_TEXT("select 1, cast(null as varchar2(10)) from dual"));

        auto it = rs.Rows().begin();
        ASSERT_TRUE(it != rs.Rows().end());

        auto [num, text] = (*it).As<int, std::optional<String>>();
        ASSERT_EQ(1, num);
        ASSERT_FALSE(text.has_value());
    }

    TEST(TestRowIterator, RowsAs_EmptyResultset_NoIteration)
    {
        auto& env = GetEnvironmentCpp();

        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto st = Statement(con);
        auto rs = st.ExecuteAndGetResultset(OCI_TEXT("select 1, 'x' from dual where 1 = 0"));

        UInt32 count = 0;
        for (auto&& tuple : rs.Rows().As<int, String>())
        {
            (void) tuple;
            ++count;
        }

        ASSERT_EQ(0u, count);
    }
}
