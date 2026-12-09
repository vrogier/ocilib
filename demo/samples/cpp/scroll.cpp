#include <iostream>

#include "ocilib.hpp"

using namespace ocilib;

void print_row(const Row &row)
{
    std::cout << row.Get<OCI_Int32>(0) << " - " << row.Get<String>(1) << std::endl;
}

int main()
{
    try
    {
        Environment env;

        const char *db = getenv("OCILIB_DEMO_DB");
        const char *usr = getenv("OCILIB_DEMO_USR");
        const char *pwd = getenv("OCILIB_DEMO_PWD");

        Connection con(AuthInfo(env, usr, pwd), db);

        Statement st(con);

        st.SetFetchMode(Statement::FetchScrollable);
        st.Execute("select rownum, 'Row ' || rownum from (select 1 from dual connect by level <= 65)");

        Resultset rs = st.GetResultset();

        rs.Last();
        std::cout << "Total rows : " << rs.GetRowCount() << std::endl;

        rs.First();
        print_row(rs.Rows()[rs.GetCurrentRow()]);

        for (auto&& row : rs.Rows())
        {
            print_row(row);
        }

        while (rs.Prev())
        {
            print_row(rs.Rows()[rs.GetCurrentRow()]);
        }

        rs.Seek(Resultset::SeekAbsolute, 30);
        print_row(rs.Rows()[rs.GetCurrentRow()]);

        for (auto&& row : rs.Rows())
        {
            print_row(row);
            if (rs.GetCurrentRow() >= 60)
            {
                break;
            }
        }

        rs.Seek(Resultset::SeekRelative, -15);
        print_row(rs.Rows()[rs.GetCurrentRow()]);

    }
    catch (const std::exception &ex)
    {
        std::cout << ex.what() << std::endl;
    }
    return EXIT_SUCCESS;
}
