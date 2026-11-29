#include <iostream>
#include <iomanip>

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
        TypeInfo   table(con, "all_users", TypeInfo::View);

        std::cout << "Column Name         Type      Length  Prec.   Scale   Null ?" << std::endl;
        std::cout << "----------------------------  ------------------------------" << std::endl;

        std::cout << std::setiosflags(std::ios::left);

        for (OCI_Int32 i = 0, n = table.GetColumnCount(); i < n; ++i)
        {
            Column col = table.GetColumn(i);

            std::cout << std::setw(20) << col.GetName()
                      << std::setw(10) << col.GetSQLType()
                      << std::setw(8) << col.GetSize()
                      << std::setw(8) << col.GetPrecision()
                      << std::setw(8) << col.GetScale()
                      << std::setw(2) << col.IsNullable()
                      << std::endl;
        }

    }
    catch (const std::exception &ex)
    {
        std::cout << ex.what() << std::endl;
    }
    return EXIT_SUCCESS;
}
