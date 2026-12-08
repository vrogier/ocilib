/*
 * schemadiff - schema compare tool (OCILIB C++ API)
 *
 * Usage:
 *   schemadiff user1[/pwd1]@db1 user2[/pwd2]@db2 [--report out.txt]
 *
 * Compares two schemas (or two databases):
 *   - tables present on one side only
 *   - column-level differences for common tables
 *     (name, type, size, precision, scale, nullability)
 *   - presence-only diff for views, indexes, sequences, procedures,
 *     functions, packages and triggers
 *
 * Exit code: 0 = schemas identical, 1 = differences found, 2 = error.
 */

#ifdef _WIN32
  #define NOMINMAX
#endif

#include "ocilib.hpp"

#ifdef _MSC_VER
  #if defined(OCI_CHARSET_WIDE)
      #pragma comment(lib, "ocilibw.lib")
  #else
      #pragma comment(lib, "ocilib.lib")
  #endif
#endif

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <optional>
#include <set>
#include <string>
#include <vector>

#ifdef _WIN32
  #include <conio.h>
#else
  #include <unistd.h>
  #include <termios.h>
#endif

using namespace ocilib;

namespace
{

/* -------------------------------------------------------------------------- */
/* helpers                                                                     */
/* -------------------------------------------------------------------------- */

std::string read_password(const std::string& prompt)
{
    std::string pwd;

    std::cout << prompt << std::flush;

#ifdef _WIN32
    int c;

    while ((c = _getch()) != '\r' && c != EOF)
    {
        if (c == '\b' || c == 127)
        {
            if (!pwd.empty()) pwd.pop_back();
        }
        else if (c >= 32)
        {
            pwd += static_cast<char>(c);
        }
    }
#else
    termios oldt{};
    tcgetattr(STDIN_FILENO, &oldt);
    termios newt = oldt;
    newt.c_lflag &= static_cast<tcflag_t>(~(ECHO | ICANON));
    tcsetattr(STDIN_FILENO, TCSANOW, &newt);

    std::getline(std::cin, pwd);

    tcsetattr(STDIN_FILENO, TCSANOW, &oldt);
#endif

    std::cout << '\n';
    return pwd;
}

struct ConnectString
{
    std::string user;
    std::string password;
    std::string db;
};

bool parse_connect_string(const std::string& input, ConnectString& out)
{
    const auto at = input.find('@');
    if (at == std::string::npos || at == 0)
    {
        return false;
    }

    const auto slash = input.find('/');
    if (slash != std::string::npos && slash < at)
    {
        out.user     = input.substr(0, slash);
        out.password = input.substr(slash + 1, at - slash - 1);
    }
    else
    {
        out.user = input.substr(0, at);
        out.password.clear();
    }
    out.db = input.substr(at + 1);

    return !out.user.empty() && !out.db.empty();
}

std::string upper(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return s;
}

/* -------------------------------------------------------------------------- */
/* schema extraction                                                           */
/* -------------------------------------------------------------------------- */

/* sorted set of object names of the given types */
std::set<std::string> fetch_objects(const Connection& con, const std::string& types_csv)
{
    std::set<std::string> names;

    Statement st(con);
    st.Execute("select object_name from user_objects where object_type in (" + types_csv + ") order by object_name");

    Resultset rs = st.GetResultset();
    for (const Row& row : rs.Rows())
    {
        names.insert(upper(row.Get<String>(0)));
    }

    return names;
}

/* column comparison of one common table; returns number of differences */
template<class Out>
int compare_table(const Connection& con1, const Connection& con2, const std::string& table, Out& out)
{
    int diffs = 0;

    /* probing with exceptions is naturally silent - nothing printed on failure */
    TypeInfo t1, t2;

    try { t1 = TypeInfo(con1, table, TypeInfo::Table); } catch (const Exception&) {}
    try { t2 = TypeInfo(con2, table, TypeInfo::Table); } catch (const Exception&) {}

    if (!t1 || !t2)
    {
        return 0;
    }

    /* index right-side columns by name */
    std::set<std::string> right_names;

    for (const Column& col : t2.Columns())
    {
        right_names.insert(upper(col.GetName()));
    }

    for (const Column& c1 : t1.Columns())
    {
        const std::string name = upper(c1.GetName());

        if (!right_names.count(name))
        {
            out << "  table " << table << ": column " << name << " only in LEFT\n";
            diffs++;
            continue;
        }

        Column c2 = t2.GetColumn(c1.GetName());

        if (c1.GetSQLType() != c2.GetSQLType())
        {
            out << "  table " << table << ": column " << name
                << " type " << c1.GetSQLType() << " <> " << c2.GetSQLType() << "\n";
            diffs++;
        }
        else
        {
            if (c1.GetSize() != c2.GetSize())
            {
                out << "  table " << table << ": column " << name
                    << " size " << c1.GetSize() << " <> " << c2.GetSize() << "\n";
                diffs++;
            }
            if (c1.GetPrecision() != c2.GetPrecision())
            {
                out << "  table " << table << ": column " << name
                    << " precision " << c1.GetPrecision() << " <> " << c2.GetPrecision() << "\n";
                diffs++;
            }
            if (c1.GetScale() != c2.GetScale())
            {
                out << "  table " << table << ": column " << name
                    << " scale " << c1.GetScale() << " <> " << c2.GetScale() << "\n";
                diffs++;
            }
            if (c1.IsNullable() != c2.IsNullable())
            {
                out << "  table " << table << ": column " << name
                    << " nullable " << (c1.IsNullable() ? "Y" : "N")
                    << " <> " << (c2.IsNullable() ? "Y" : "N") << "\n";
                diffs++;
            }
        }
    }

    /* columns only in right */
    std::set<std::string> left_names;

    for (const Column& col : t1.Columns())
    {
        left_names.insert(upper(col.GetName()));
    }

    for (const auto& name : right_names)
    {
        if (!left_names.count(name))
        {
            out << "  table " << table << ": column " << name << " only in RIGHT\n";
            diffs++;
        }
    }

    return diffs;
}

} // namespace

/* -------------------------------------------------------------------------- */
/* main                                                                        */
/* -------------------------------------------------------------------------- */

static void usage(const char* prog)
{
    std::cout <<
        "schemadiff - schema compare tool (OCILIB C++ API)\n"
        "\n"
        "Usage: " << prog << " user1[/pwd1]@db1 user2[/pwd2]@db2 [--report out.txt]\n"
        "\n"
        "Example:\n"
        "  " << prog << " usr/pwd@//localhost:1522/freepdb1 usr/pwd@//localhost:1522/freepdb1\n"
        "\n"
        "Exit code: 0 = identical, 1 = differences, 2 = error\n";
}

int main(int argc, char* argv[])
{
    if (argc < 3)
    {
        usage(argv[0]);
        return 2;
    }

    ConnectString cs1, cs2;

    if (!parse_connect_string(argv[1], cs1) || !parse_connect_string(argv[2], cs2))
    {
        std::cerr << "Invalid connect string(s). Expected user[/password]@connect_string\n";
        usage(argv[0]);
        return 2;
    }

    std::string report_file;

    for (int i = 3; i < argc; ++i)
    {
        if (std::string(argv[i]) == "--report" && i + 1 < argc)
        {
            report_file = argv[++i];
        }
        else
        {
            std::cerr << "Unknown option: " << argv[i] << '\n';
            return 2;
        }
    }

    std::ofstream file_out;
    std::ostream* out = &std::cout;

    if (!report_file.empty())
    {
        file_out.open(report_file);
        if (!file_out)
        {
            std::cerr << "Cannot open report file: " << report_file << '\n';
            return 2;
        }
        out = &file_out;
    }

    try
    {
        Environment env;

        if (cs1.password.empty())
        {
            cs1.password = read_password("Enter password for " + cs1.user + "@" + cs1.db + ": ");
        }
        if (cs2.password.empty())
        {
            cs2.password = read_password("Enter password for " + cs2.user + "@" + cs2.db + ": ");
        }

        Connection con1(AuthInfo(env, cs1.user, cs1.password), cs1.db);
        Connection con2(AuthInfo(env, cs2.user, cs2.password), cs2.db);

        int diffs = 0;

        *out << "schemadiff report\n"
             << "  left : " << cs1.user << "@" << cs1.db << '\n'
             << "  right: " << cs2.user << "@" << cs2.db << "\n\n";

        /* ---- tables: presence + column detail ---- */
        {
            const auto left  = fetch_objects(con1, "'TABLE'");
            const auto right = fetch_objects(con2, "'TABLE'");

            *out << "== tables ==\n";

            int table_diffs = 0;

            for (const auto& name : left)
            {
                if (!right.count(name))
                {
                    *out << "  table " << name << " only in LEFT\n";
                    table_diffs++;
                }
            }

            for (const auto& name : right)
            {
                if (!left.count(name))
                {
                    *out << "  table " << name << " only in RIGHT\n";
                    table_diffs++;
                }
            }

            for (const auto& name : left)
            {
                if (right.count(name))
                {
                    table_diffs += compare_table(con1, con2, name, *out);
                }
            }

            if (!table_diffs)
            {
                *out << "  (identical)\n";
            }

            diffs += table_diffs;
        }

        /* ---- other objects: presence only ---- */
        {
            const std::vector<std::pair<std::string, std::string>> kinds =
            {
                { "views",      "'VIEW'"      },
                { "indexes",    "'INDEX'"     },
                { "sequences",  "'SEQUENCE'"  },
                { "procedures", "'PROCEDURE'" },
                { "functions",  "'FUNCTION'"  },
                { "packages",   "'PACKAGE'"   },
                { "triggers",   "'TRIGGER'"   }
            };

            for (const auto& [label, types] : kinds)
            {
                const auto left  = fetch_objects(con1, types);
                const auto right = fetch_objects(con2, types);
                int kind_diffs = 0;

                *out << "\n== " << label << " ==\n";

                for (const auto& name : left)
                {
                    if (!right.count(name))
                    {
                        *out << "  " << name << " only in LEFT\n";
                        kind_diffs++;
                    }
                }

                for (const auto& name : right)
                {
                    if (!left.count(name))
                    {
                        *out << "  " << name << " only in RIGHT\n";
                        kind_diffs++;
                    }
                }

                if (!kind_diffs)
                {
                    *out << "  (identical)\n";
                }

                diffs += kind_diffs;
            }
        }

        *out << "\n" << diffs << " difference(s) found.\n";

        if (!report_file.empty())
        {
            std::cout << "Report written to " << report_file << '\n';
        }

        return diffs ? 1 : 0;
    }
    catch (const Exception& ex)
    {
        std::cerr << ex.what() << '\n';
        return 2;
    }
}
