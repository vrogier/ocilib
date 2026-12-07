#include <iostream>

#include "ocilib.hpp"

using namespace ocilib;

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
        st.Execute("declare"
                   "  c1 sys_refcursor;"
                   "  c2 sys_refcursor;"
                   " begin"
                   "  open c1 for select username from all_users;"
                   "  dbms_sql.return_result (c1); "
                   "  open c2 for select table_name from all_tables;"
                   "  dbms_sql.return_result (c2); "
                   "end;");

        Resultset rs = st.GetResultset();

        while (rs)
        {
            for (auto&& row : rs.Rows())
            {
                std::cout << "Fetch column name:" << rs.Columns()[0].GetName() << ", Value:" << row.Get<String>(0) << std::endl;
            }

            std::cout << "=> Total fetched rows : " << rs.GetRowCount() << std::endl;

            rs = st.GetNextResultset();
        }
    }
    catch (const std::exception &ex)
    {
        std::cout << ex.what() << std::endl;
    }
    return EXIT_SUCCESS;
}
