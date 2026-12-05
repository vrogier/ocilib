#include "ocilib_tests.h"

using namespace ocilib;

namespace TestCppApi
{
    TEST(TestXmlTypeCpp, TypeInfoOnXmlType_ReturnsXmlTypeInfo)
    {
        Environment& env = GetEnvironmentCpp();

        auto conn = Connection(AuthInfo(env, USR, PWD), DBS);
        auto typinf = TypeInfo(conn, OCI_TEXT("SYS.XMLTYPE"), TypeInfo::Type);

        ASSERT_EQ(String(OCI_TEXT("XMLTYPE")), typinf.GetName());
        ASSERT_EQ(0, typinf.GetColumnCount());

        
    }

    TEST(TestXmlTypeCpp, DescribeXmlElementQuery_ReturnsXmlTypeColumn)
    {
        Environment& env = GetEnvironmentCpp();

        auto conn = Connection(AuthInfo(env, USR, PWD), DBS);
        auto stmt = Statement(conn);

        stmt.Describe(OCI_TEXT("SELECT XMLELEMENT(\"person\",xmlattributes(('john') as \"firstname\", ('doe') as \"lastname\")) as xml from dual"));

        auto rst = stmt.GetResultset();
        auto col = rst.GetColumn(0);

        ASSERT_EQ(String(OCI_TEXT("XML")), col.GetName());
        ASSERT_EQ(String(OCI_TEXT("XMLTYPE")), col.GetSQLType());
        ASSERT_EQ(DataTypeValues::TypeXmlType, col.GetType());
        ASSERT_EQ(0, col.GetSubType());
        ASSERT_EQ(sizeof(OCI_XmlType*), col.GetSize());

        auto typinf = col.GetTypeInfo();
        ASSERT_EQ(String(OCI_TEXT("XMLTYPE")), typinf.GetName());
        ASSERT_EQ(0, typinf.GetColumnCount());

        
    }


    TEST(TestXmlTypeCpp, FetchXmlColumn_ReturnsXmlType)
    {
        Environment& env = GetEnvironmentCpp();

        auto conn = Connection(AuthInfo(env, USR, PWD), DBS);
        auto stmt = Statement(conn);

        stmt.Execute(OCI_TEXT("SELECT XMLELEMENT(\"person\",xmlattributes(('john') as \"firstname\", ('doe') as \"lastname\")) as xml1, XMLELEMENT(\"person\",xmlattributes(('vince') as \"firstname\", ('rogier') as \"lastname\")) as xml2 from dual"));

        auto rst = stmt.GetResultset();

        ASSERT_TRUE(rst.Next());

        auto expected1 = String(OCI_TEXT("<person firstname=\"john\" lastname=\"doe\"></person>"));
        auto expected2 = String(OCI_TEXT("<person firstname=\"vince\" lastname=\"rogier\"></person>"));

        auto xmlType1 = rst.Get<XmlType>(0);
        ASSERT_EQ(expected1, xmlType1.ToString());
        ASSERT_EQ(expected1, rst.Get<String>(0));

        auto xmlType2 = rst.Get<XmlType>(1);
        ASSERT_EQ(expected2, xmlType2.ToString());
        ASSERT_EQ(expected2, rst.Get<String>(1));

        
    }

    struct XmlRow
    {
        OCI_Int32 Level;
        String Xml;
    };

    void TestXmlTypeFetchCustom
    (
        OCI_UInt32 fetchSize,
        OCI_UInt32 pieceSize,
        Statement::FetchModeValues mode
    )
    {
        Environment& env = GetEnvironmentCpp();
        env.EnableWarnings(true);

        std::vector<XmlRow> xmlRowValues;

        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto st = Statement(con);

        st.SetFetchSize(fetchSize);
        st.SetPieceSize(pieceSize);
        st.SetFetchMode(mode);

        st.Prepare(OCI_TEXT("SELECT level lvl, XMLELEMENT(\"element\",xmlattributes((to_char(level)) as name)) as xml from dual connect by level<=100"));
        st.ExecutePrepared();

        auto rs = st.GetResultset();
        while (rs.Next())
        {
            xmlRowValues.push_back({ rs.Get<OCI_Int32>(0), ToUpper(rs.Get<String>(1)) });
        }

        const auto expectedRows = 100u;
        const auto rows = rs.GetRowCount();
        const auto xmlrows = static_cast<decltype(expectedRows)>(xmlRowValues.size());
        ASSERT_EQ(expectedRows, rows);
        ASSERT_EQ(expectedRows, xmlrows);

        OCI_Int32 i = 1;
        for (auto& row : xmlRowValues)
        {
            ASSERT_EQ(i, row.Level);
            auto expectedString = ToUpper(String(OCI_TEXT("<element name=\"")) + TO_STRING(i) + String(OCI_TEXT("\"></element>")));
            ASSERT_EQ(expectedString, row.Xml);
            i++;
        }

        
    }


    TEST(TestXmlTypeCpp, FetchXmlWithSmallBufferAndFetchSizeOne_ReturnsAllRows)
    {
        TestXmlTypeFetchCustom(1, 20, Statement::FetchForward);
    }

    TEST(TestXmlTypeCpp, FetchXmlWithSmallBufferAndFetchSizeTwenty_ReturnsAllRows)
    {
        TestXmlTypeFetchCustom(20, 20, Statement::FetchForward);
    }

    TEST(TestXmlTypeCpp, FetchXmlWithDefaultBufferAndFetchSizeOne_ReturnsAllRows)
    {
        TestXmlTypeFetchCustom(1, OCI_SIZE_PIECE_DYNAMIC_FETCH, Statement::FetchForward);
    }

    TEST(TestXmlTypeCpp, FetchXmlWithDefaultBufferAndFetchSizeTwenty_ReturnsAllRows)
    {
        TestXmlTypeFetchCustom(20, OCI_SIZE_PIECE_DYNAMIC_FETCH, Statement::FetchForward);

    }

    TEST(TestXmlTypeCpp, FetchXmlScrollableWithSmallBufferAndFetchSizeOne_ReturnsAllRows)
    {
        TestXmlTypeFetchCustom(1, 20, Statement::FetchScrollable);
    }

    TEST(TestXmlTypeCpp, FetchXmlScrollableWithSmallBufferAndFetchSizeTwenty_ReturnsAllRows)
    {
        TestXmlTypeFetchCustom(20, 20, Statement::FetchScrollable);
    }

    TEST(TestXmlTypeCpp, FetchXmlScrollableWithDefaultBufferAndFetchSizeOne_ReturnsAllRows)
    {
        TestXmlTypeFetchCustom(1, OCI_SIZE_PIECE_DYNAMIC_FETCH, Statement::FetchScrollable);
    }

    TEST(TestXmlTypeCpp, FetchXmlScrollableWithDefaultBufferAndFetchSizeTwenty_ReturnsAllRows)
    {
        TestXmlTypeFetchCustom(20, OCI_SIZE_PIECE_DYNAMIC_FETCH, Statement::FetchScrollable);
    }

    TEST(TestXmlTypeCpp, FetchXmlScrollable_NavigatesFirstAndLast)
    {
        Environment& env = GetEnvironmentCpp();

        auto conn = Connection(AuthInfo(env, USR, PWD), DBS);
        auto stmt = Statement(conn);

        stmt.SetFetchMode(Statement::FetchScrollable);
        stmt.Execute(OCI_TEXT("SELECT XMLELEMENT(\"person\",xmlattributes(to_char(ROWNUM) as \"index\")) as xml from dual connect by level <= 2"));

        auto rst = stmt.GetResultset();

        auto expectedFirst = String(OCI_TEXT("<person index=\"1\"></person>"));
        auto expectedLast = String(OCI_TEXT("<person index=\"2\"></person>"));

        rst.Last();
        auto xmlType1 = rst.Get<XmlType>(0);
        ASSERT_EQ(expectedLast, xmlType1.ToString());
        ASSERT_EQ(expectedLast, rst.Get<String>(0));

        rst.First();
        auto xmlType2 = rst.Get<XmlType>(0);
        ASSERT_EQ(expectedFirst, xmlType2.ToString());
        ASSERT_EQ(expectedFirst, rst.Get<String>(0));


        
    }

    TEST(TestXmlTypeCpp, ToStringOnNullXmlType_ReturnsEmptyString)
    {
        ExecDML(OCI_TEXT("CREATE TABLE TestXmlTypeNull (x XMLTYPE)"));

        Environment& env = GetEnvironmentCpp();
        auto conn = Connection(AuthInfo(env, USR, PWD), DBS);
        auto stmt = Statement(conn);

        stmt.Execute(OCI_TEXT("INSERT INTO TestXmlTypeNull VALUES (NULL)"));
        stmt.Execute(OCI_TEXT("SELECT x FROM TestXmlTypeNull"));

        auto rst = stmt.GetResultset();
        ASSERT_TRUE(rst.Next());

        auto xml = rst.Get<XmlType>(0);
        ASSERT_EQ(String(), xml.ToString());

        ExecDML(OCI_TEXT("DROP TABLE TestXmlTypeNull"));
    }
}





