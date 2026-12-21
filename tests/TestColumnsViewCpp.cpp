#include "ocilib_tests.h"
#include "TestFeatures.h"

using namespace ocilib;

namespace TestCppApi
{
    /* input-iterator contract regression guards: a single-pass input iterator must be
       default-constructible (the end-sentinel idiom) - without it the iterator is not
       semiregular and the row views do not satisfy the C++20 input_range concept.
       These checks are C++17-compatible and active in every build. */

    static_assert(std::is_default_constructible<RowIterator>::value,
                  "RowIterator must be default-constructible (end-of-range sentinel)");
    static_assert(std::is_copy_constructible<RowIterator>::value,
                  "RowIterator must be copyable");
    static_assert(std::is_same<std::iterator_traits<RowIterator>::iterator_category, std::input_iterator_tag>::value,
                  "RowIterator must be an input iterator");
    static_assert(std::is_same<std::iterator_traits<RowIterator>::value_type, Row>::value,
                  "RowIterator value_type must be Row");
    static_assert(std::is_default_constructible<ResultsetTypedRows<int>::Iterator>::value,
                  "typed rows Iterator must be default-constructible (end-of-range sentinel)");

    static Resultset GetColsResultset(Statement& st)
    {
        return st.ExecuteAndGetResultset(
            OCI_TEXT("select 1 as id, 'name' as ename, 1000 as sal, sysdate as hired from dual"));
    }

    /* ---------------------------------------------------- */
    /* ResultsetColumns — ColumnView<Resultset>              */
    /* ---------------------------------------------------- */

    TEST(TestColumnsView, SizeOnColumnsView_ReturnsColumnCount)
    {
        auto& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto st = Statement(con);
        auto rs = GetColsResultset(st);

        ASSERT_EQ(4u, rs.Columns().Size());
    }

    TEST(TestColumnsView, SubscriptByIndex_IsZeroBased)
    {
        auto& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto st = Statement(con);
        auto rs = GetColsResultset(st);
        auto cols = rs.Columns();

        ASSERT_EQ(String(OCI_TEXT("ID")),    cols[0].GetName());
        ASSERT_EQ(String(OCI_TEXT("ENAME")), cols[1].GetName());
        ASSERT_EQ(String(OCI_TEXT("HIRED")), cols[3].GetName());

        /* [0] maps to the 1-based GetColumn(0) */
        ASSERT_EQ(cols[0].GetName(), rs.GetColumn(0).GetName());
    }

    TEST(TestColumnsView, SubscriptByName_ReturnsColumn)
    {
        auto& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto st = Statement(con);
        auto rs = GetColsResultset(st);
        auto cols = rs.Columns();

        ASSERT_EQ(String(OCI_TEXT("ENAME")), cols[OCI_TEXT("ENAME")].GetName());
        ASSERT_EQ(String(OCI_TEXT("SAL")),   cols[OCI_TEXT("SAL")].GetName());
    }

    TEST(TestColumnsView, SubscriptWithMissingName_Throws)
    {
        auto& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto st = Statement(con);
        auto rs = GetColsResultset(st);
        auto cols = rs.Columns();

        ASSERT_THROW((void)cols[OCI_TEXT("NOSUCHCOL")], Exception);
    }

    TEST(TestColumnsView, AtWithOutOfBoundsIndex_Throws)
    {
        auto& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto st = Statement(con);
        auto rs = GetColsResultset(st);
        auto cols = rs.Columns();

        ASSERT_EQ(String(OCI_TEXT("ID")), cols.At(0).GetName());
        ASSERT_THROW((void)cols.At(cols.Size()), Exception);
    }

    TEST(TestColumnsView, ContainsWithExistingAndMissingNames_ReturnsExpected)
    {
        auto& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto st = Statement(con);
        auto rs = GetColsResultset(st);
        auto cols = rs.Columns();

        ASSERT_TRUE(cols.Contains(OCI_TEXT("ENAME")));
        ASSERT_TRUE(cols.Contains(OCI_TEXT("ID")));
        ASSERT_TRUE(cols.Contains(OCI_TEXT("ename")));
        ASSERT_FALSE(cols.Contains(OCI_TEXT("NOSUCHCOL")));
        ASSERT_EQ(-1, rs.GetColumnIndex(OCI_TEXT("NOSUCHCOL")));
    }

    TEST(TestColumnsView, IndexOfWithKnownAndUnknownNames_ReturnsExpectedIndexes)
    {
        auto& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto st = Statement(con);
        auto rs = GetColsResultset(st);
        auto cols = rs.Columns();

        ASSERT_EQ(0, cols.IndexOf(OCI_TEXT("ID")));
        ASSERT_EQ(1, cols.IndexOf(OCI_TEXT("ENAME")));
        ASSERT_EQ(1, cols.IndexOf(OCI_TEXT("ename")));
        ASSERT_EQ(3, cols.IndexOf(OCI_TEXT("HIRED")));
        ASSERT_EQ(-1, cols.IndexOf(OCI_TEXT("NOSUCHCOL")));
    }

    TEST(TestColumnsView, IterateAllColumns_VisitsEveryColumn)
    {
        auto& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto st = Statement(con);
        auto rs = GetColsResultset(st);
        auto cols = rs.Columns();

        static const OCI_Char* names[] = { OCI_TEXT("ID"), OCI_TEXT("ENAME"), OCI_TEXT("SAL"), OCI_TEXT("HIRED") };

        UInt32 i = 0;
        for (auto&& col : cols)
        {
            ASSERT_LT(i, cols.Size());
            ASSERT_EQ(String(names[i]), col.GetName());
            ++i;
        }
        ASSERT_EQ(cols.Size(), i);
    }

    TEST(TestColumnsView, IteratorArithmetic_BehavesAsRandomAccess)
    {
        auto& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto st = Statement(con);
        auto rs = GetColsResultset(st);
        auto cols = rs.Columns();

        auto it = cols.begin();
        ASSERT_EQ(String(OCI_TEXT("ID")), (*it).GetName());

        /* operator+ / operator- between iterators */
        auto it2 = it + 2;
        ASSERT_EQ(String(OCI_TEXT("SAL")), (*it2).GetName());
        ASSERT_EQ(2, static_cast<int>(it2 - it));

        /* compound assignment and -- */
        it2 -= 1;
        ASSERT_TRUE(it2 == it + 1);
        ASSERT_TRUE(it2 > it);
        ASSERT_TRUE(it < it2);
        ASSERT_TRUE(it2 != it);

        --it2;
        ASSERT_TRUE(it2 == it);

        /* operator[] offset (0-based) */
        ASSERT_EQ(String(OCI_TEXT("HIRED")), it[3].GetName());

        /* end() sentinel */
        auto end = cols.end();
        ASSERT_TRUE(end != it);
        ASSERT_EQ(static_cast<int>(cols.Size()), static_cast<int>(end - it));
    }

    /* ---------------------------------------------------- */
    /* ResultsetRows                                         */
    /* ---------------------------------------------------- */

    TEST(TestResultsetRows, IterateAllRows_VisitsEveryRow)
    {
        auto& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto st = Statement(con);
        auto rs = st.ExecuteAndGetResultset(
            OCI_TEXT("select rownum from (select 1 from dual connect by level <= 5)"));

        UInt32 count = 0;
        for (auto&& row : rs.Rows())
        {
            ++count;
            ASSERT_EQ(static_cast<int>(count), row.Get<int>(0));
        }
        ASSERT_EQ(5u, count);
    }

    TEST(TestResultsetRows, FetchedCountAfterFetching_TracksFetchedRows)
    {
        auto& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto st = Statement(con);
        auto rs = st.ExecuteAndGetResultset(
            OCI_TEXT("select rownum from (select 1 from dual connect by level <= 3)"));
        auto rows = rs.Rows();

        ASSERT_EQ(0u, rows.FetchedCount());
        auto it = rows.begin();
        ASSERT_EQ(1u, rows.FetchedCount());
        ++it;
        ASSERT_EQ(2u, rows.FetchedCount());
    }

    TEST(TestResultsetRows, SubscriptOnScrollableResultset_ReturnsRow)
    {
        auto& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto st = Statement(con);
        st.SetFetchMode(Statement::FetchScrollable);
        auto rs = st.ExecuteAndGetResultset(
            OCI_TEXT("select rownum from (select 1 from dual connect by level <= 5)"));
        auto rows = rs.Rows();

        /* 0-based: rows[2] is the 3rd row */
        ASSERT_EQ(3, rows[2].Get<int>(0));
        ASSERT_EQ(1, rows[0].Get<int>(0));
    }

    TEST(TestResultsetRows, SubscriptOnForwardOnlyResultset_Throws)
    {
        auto& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto st = Statement(con);
        auto rs = st.ExecuteAndGetResultset(
            OCI_TEXT("select rownum from (select 1 from dual connect by level <= 3)"));

        ASSERT_THROW((void)rs.Rows()[0], Exception);
    }

    TEST(TestResultsetRows, EndIterator_ActsAsSentinel)
    {
        auto& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto st = Statement(con);
        auto rs = st.ExecuteAndGetResultset(OCI_TEXT("select rownum from dual where 1 = 0"));

        ASSERT_TRUE(rs.Rows().begin() == rs.Rows().end());
    }

    /* ---------------------------------------------------- */
    /* TypeInfoColumns — ColumnView<TypeInfo>                */
    /* ---------------------------------------------------- */

    TEST(TestTypeInfoColumns, IterateTableColumns_VisitsEveryColumn)
    {
        auto& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto ti = TypeInfo(con, OCI_TEXT("DUAL"), TypeInfo::Table);
        auto cols = ti.Columns();

        ASSERT_EQ(1u, cols.Size());
        ASSERT_EQ(String(OCI_TEXT("DUMMY")), cols[0].GetName());
        ASSERT_TRUE(cols.Contains(OCI_TEXT("DUMMY")));
        ASSERT_EQ(0, cols.IndexOf(OCI_TEXT("DUMMY")));

        UInt32 count = 0;
        for (auto&& col : cols)
        {
            ++count;
            ASSERT_EQ(String(OCI_TEXT("DUMMY")), col.GetName());
        }
        ASSERT_EQ(1u, count);
    }

    TEST(TestTypeInfoColumns, IndexOfWithUnknownName_ReturnsMinusOne)
    {
        auto& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto ti = TypeInfo(con, OCI_TEXT("DUAL"), TypeInfo::Table);
        auto cols = ti.Columns();

        ASSERT_EQ(-1, cols.IndexOf(OCI_TEXT("NOSUCHCOL")));
        ASSERT_FALSE(cols.Contains(OCI_TEXT("NOSUCHCOL")));
    }

    /* ---------------------------------------------------- */
    /* Zero-based [] regression — JsonNode / Collection      */
    /* ---------------------------------------------------- */

    TEST(TestZeroBased, CollectionSubscriptAtZero_ReturnsFirstElement)
    {
        auto& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto st = Statement(con);
        auto rs = st.ExecuteAndGetResultset(
            OCI_TEXT("select sys.odcivarchar2list('a','b','c') from dual"));
        rs.Next();

        Collection<String> coll = rs.Get<Collection<String>>(0);
        ASSERT_EQ(3u, coll.GetSize());
        /* 0-based: coll[0] is the first element */
        ASSERT_EQ(String(OCI_TEXT("a")), static_cast<String>(coll[0u]));
        ASSERT_EQ(String(OCI_TEXT("c")), static_cast<String>(coll[2u]));
    }

    TEST(TestZeroBased, JsonNodeSubscriptAtZero_ReturnsFirstItem)
    {
        auto& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);

        SKIP_IF_FEATURE_UNAVAILABLE(env, &con, OCI_FEATURE_JSON);

        auto doc = Json(con);
        doc.FromString(OCI_TEXT("[10, 20, 30]"));
        auto root = doc.GetRoot();

        /* 0-based: node[0] is the first item */
        ASSERT_EQ(10, root[0].GetNumeric<int>());
        ASSERT_EQ(30, root[2].GetNumeric<int>());

        /* iterator positions are 0-based: first deref = first item */
        auto it = root.begin();
        ASSERT_EQ(10, (*it).GetNumeric<int>());
    }

}
