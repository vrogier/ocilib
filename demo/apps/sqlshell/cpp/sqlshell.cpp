/*
 * sqlshell - minimal SQL*Plus-like interactive SQL console (OCILIB C++ API)
 *
 * Usage:
 *   sqlshell [user[/password]@connect_string]
 *
 * Examples:
 *   sqlshell scott/tiger@//localhost:1522/freepdb1
 *   sqlshell scott@//localhost:1522/freepdb1      (prompts for password)
 *   sqlshell                                      (prompts for everything)
 *
 * Meta-commands:
 *   help                          show help
 *   exit | quit                   leave the shell
 *   connect user[/pwd]@db         reconnect
 *   desc[ribe] <object>           describe table/view/type
 *   set linesize <n>              max width of a printed line (default 120)
 *   set pagesize <n>              rows between headers, 0 = no repeat (default 24)
 *   set feedback on|off           row count feedback (default on)
 *   set serveroutput on|off       dbms_output capture (default on)
 *   @<file> | start <file>        execute a script file
 *
 * Input rules:
 *   - SQL statements end with ';'
 *   - PL/SQL blocks (begin/declare/call, create procedure|function|package|
 *     trigger|type) end with '/' on a line of its own
 *   - no bind variables: statements containing ':vars' fail server-side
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
#include <sstream>
#include <string>
#include <vector>

#ifdef _WIN32
  #include <conio.h>
  #include <io.h>
  #define os_isatty(f)  _isatty(_fileno(f))
#else
  #include <unistd.h>
  #include <termios.h>
  #define os_isatty(f)  isatty(fileno(f))
#endif

using namespace ocilib;

namespace
{

/* -------------------------------------------------------------------------- */
/* shell state                                                                 */
/* -------------------------------------------------------------------------- */

struct ShellOptions
{
    int  linesize     = 120;
    int  pagesize     = 24;
    bool feedback     = true;
    bool serveroutput = true;
};

/* -------------------------------------------------------------------------- */
/* small helpers                                                               */
/* -------------------------------------------------------------------------- */

std::string trim(const std::string& s)
{
    const auto first = s.find_first_not_of(" \t\r\n");
    if (first == std::string::npos)
    {
        return {};
    }
    const auto last = s.find_last_not_of(" \t\r\n");
    return s.substr(first, last - first + 1);
}

std::string lower(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

bool starts_with_ci(const std::string& s, const std::string& prefix)
{
    return lower(s).compare(0, prefix.size(), prefix) == 0;
}

/* first keyword of the input, lowercased */
std::string first_keyword(const std::string& sql)
{
    std::string kw;
    size_t i = sql.find_first_not_of(" \t\r\n");

    while (i != std::string::npos && i < sql.size() && std::isalpha(static_cast<unsigned char>(sql[i])))
    {
        kw += static_cast<char>(std::tolower(static_cast<unsigned char>(sql[i++])));
    }
    return kw;
}

/* is the accumulated input a PL/SQL-ish block, terminated by '/' ? */
bool is_plsql_unit(const std::string& sql)
{
    const std::string kw = first_keyword(sql);

    if (kw == "begin" || kw == "declare" || kw == "call")
    {
        return true;
    }

    if (kw == "create")
    {
        /* scan the first few keywords for a plsql object type */
        std::istringstream words(sql);
        std::string word;

        for (int i = 0; i < 6 && (words >> word); ++i)
        {
            word = lower(word);
            if (word == "procedure" || word == "function" || word == "package" ||
                word == "trigger"   || word == "type")
            {
                return true;
            }
        }
    }

    return false;
}

/* -------------------------------------------------------------------------- */
/* password prompt (no echo)                                                   */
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

/* -------------------------------------------------------------------------- */
/* connection string parsing: user[/password]@connect_string                   */
/* -------------------------------------------------------------------------- */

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

/* -------------------------------------------------------------------------- */
/* the shell                                                                   */
/* -------------------------------------------------------------------------- */

class SqlShell
{
public:

    SqlShell(Environment& env, const ShellOptions& options)
        : _env(env), _options(options)
    {
    }

    void connect(const ConnectString& cs)
    {
        ConnectString full = cs;

        if (full.password.empty())
        {
            full.password = read_password("Enter password for " + full.user + ": ");
        }

        disconnect();

        _auth.emplace(_env, full.user, full.password);
        _con  = Connection(*_auth, full.db);
        _stmt = Statement(_con);

        if (_options.serveroutput)
        {
            _con.EnableServerOutput(1000000, 100, 32767);
        }

        std::cout << "Connected to " << full.db << " as " << full.user << '\n';
    }

    void disconnect()
    {
        _stmt = Statement();
        _con  = Connection();
        _auth.reset();
    }

    bool connected() const
    {
        return static_cast<bool>(_con);
    }

    void execute(const std::string& sql)
    {
        if (!connected())
        {
            std::cout << "Not connected.\n";
            return;
        }

        try
        {
            _stmt.Execute(sql);

            const auto type = _stmt.GetStatementType();
            Resultset rs    = _stmt.GetResultset();

            if (rs && type == Statement::TypeSelect)
            {
                const auto rows = print_resultset(rs);

                if (_options.feedback)
                {
                    std::cout << "\n" << rows << " row(s) selected.\n";
                }
            }
            else if (_options.feedback)
            {
                switch (static_cast<int>(type))
                {
                    case Statement::TypeInsert:
                    case Statement::TypeUpdate:
                    case Statement::TypeDelete:
                        std::cout << _stmt.GetAffectedRows() << " row(s) affected.\n";
                        break;
                    case Statement::TypeBegin:
                    case Statement::TypeDeclare:
                    case Statement::TypeCall:
                        std::cout << "PL/SQL procedure successfully completed.\n";
                        break;
                    default:
                        std::cout << "Done.\n";
                        break;
                }
            }

            drain_server_output();
        }
        catch (const Exception& ex)
        {
            std::cerr << ex.GetMessage() << '\n';
        }
    }

    void describe(const std::string& name) const
    {
        if (!connected())
        {
            std::cout << "Not connected.\n";
            return;
        }

        /* probing with exceptions is naturally silent: nothing is printed unless we print it */
        TypeInfo obj;

        for (const auto kind : { TypeInfo::Table, TypeInfo::View, TypeInfo::Type })
        {
            try
            {
                obj = TypeInfo(_con, name, kind);
                break;
            }
            catch (const Exception&)
            {
                /* try the next object kind */
            }
        }

        if (!obj)
        {
            std::cout << "Object " << name << " not found.\n";
            return;
        }

        std::cout << "Name                           Type                 Size  Prec.  Scale  Null?\n"
                  << "------------------------------------------------------------------------------\n";

        for (const Column& col : obj.Columns())
        {
            std::cout.width(30); std::cout << std::left  << col.GetName();
            std::cout.width(20); std::cout << std::left  << col.GetSQLType();
            std::cout.width(6);  std::cout << std::right << col.GetSize();
            std::cout.width(7);  std::cout << std::right << col.GetPrecision();
            std::cout.width(7);  std::cout << std::right << col.GetScale();
            std::cout << ' ' << (col.IsNullable() ? "Y" : "N") << '\n';
        }
    }

    ShellOptions& options() { return _options; }

    void apply_serveroutput()
    {
        if (!connected())
        {
            return;
        }

        if (_options.serveroutput)
        {
            _con.EnableServerOutput(1000000, 100, 32767);
        }
        else
        {
            _con.DisableServerOutput();
        }
    }

private:

    void drain_server_output() const
    {
        if (!_options.serveroutput)
        {
            return;
        }

        std::vector<String> lines;
        _con.GetServerOutput(lines);

        for (const auto& line : lines)
        {
            std::cout << line << '\n';
        }
    }

    static size_t column_width(const Column& col)
    {
        constexpr size_t max_width = 256;
        size_t width = 24;
        size_t namelen = col.GetName().size();

        switch (static_cast<int>(col.GetType()))
        {
            case TypeString:
                width = col.GetSize() > 0 ? col.GetSize() : 32;
                break;
            case TypeNumeric:
            {
                const int prec  = col.GetPrecision();
                const int scale = col.GetScale();

                width = static_cast<size_t>(prec > 0 ? prec + (scale > 0 ? scale + 1 : 0) + 2 : 12);
                width = std::min(width, static_cast<size_t>(40));
                break;
            }
            case TypeDate:
                width = 20;
                break;
            case TypeTimestamp:
                width = 30;
                break;
            case TypeBoolean:
                width = 5;
                break;
            case TypeRaw:
                width = col.GetSize() > 0 ? col.GetSize() * 2 : 24;
                break;
            case TypeLob:
            case TypeLong:
                width = 64;
                break;
            default:
                break;
        }

        width = std::min(width, max_width);

        return std::max(width, namelen);
    }

    uint64_t print_resultset(Resultset& rs) const
    {
        std::vector<Column> columns;
        std::vector<size_t> widths;
        std::vector<bool>   numeric;

        for (const Column& col : rs.Columns())
        {
            widths.push_back(column_width(col));
            numeric.push_back(static_cast<int>(col.GetType()) == TypeNumeric);
            columns.push_back(col);
        }

        const auto print_header = [&]()
        {
            for (size_t i = 0; i < columns.size(); ++i)
            {
                if (i) std::cout << ' ';
                std::cout.width(static_cast<std::streamsize>(widths[i]));
                std::cout << std::left << columns[i].GetName();
            }
            std::cout << '\n';

            for (size_t i = 0; i < columns.size(); ++i)
            {
                if (i) std::cout << ' ';
                std::cout << std::string(widths[i], '-');
            }
            std::cout << '\n';
        };

        uint64_t rows = 0;

        print_header();

        for (const Row& row : rs.Rows())
        {
            if (_options.pagesize > 0 && rows > 0 && rows % static_cast<uint64_t>(_options.pagesize) == 0)
            {
                std::cout << '\n';
                print_header();
            }

            for (size_t i = 0; i < columns.size(); ++i)
            {
                std::string value = row.Get<String>(static_cast<UInt32>(i));

                if (value.size() > widths[i])
                {
                    value.resize(widths[i]);
                }

                if (i) std::cout << ' ';
                std::cout.width(static_cast<std::streamsize>(widths[i]));
                std::cout << (numeric[i] ? std::right : std::left) << value;
            }
            std::cout << '\n';
            ++rows;
        }

        return rows;
    }

    Environment& _env;
    ShellOptions _options;
    std::optional<AuthInfo> _auth;
    Connection   _con;
    Statement    _stmt;
};

/* -------------------------------------------------------------------------- */
/* meta commands                                                               */
/* -------------------------------------------------------------------------- */

void print_help(const ShellOptions& options)
{
    std::cout <<
        "sqlshell - minimal SQL*Plus-like console\n"
        "\n"
        "  help                          this help\n"
        "  exit | quit                   leave the shell\n"
        "  connect user[/pwd]@db         connect\n"
        "  desc[ribe] <object>           describe a table, view or type\n"
        "  set linesize <n>              output line width (currently " << options.linesize << ")\n"
        "  set pagesize <n>              rows per page, 0 = no paging (currently " << options.pagesize << ")\n"
        "  set feedback on|off           row feedback (currently " << (options.feedback ? "on" : "off") << ")\n"
        "  set serveroutput on|off       dbms_output capture (currently " << (options.serveroutput ? "on" : "off") << ")\n"
        "  @<file> | start <file>        execute a script file\n"
        "\n"
        "  SQL statements end with ';'. PL/SQL blocks end with '/' alone on a line.\n";
}

void cmd_set(SqlShell& shell, const std::string& args)
{
    std::istringstream iss(args);
    std::string what, value;

    iss >> what >> value;
    what  = lower(what);
    value = lower(value);

    if (what == "linesize" && std::atoi(value.c_str()) >= 40)
    {
        shell.options().linesize = std::atoi(value.c_str());
    }
    else if (what == "pagesize" && !value.empty() && std::atoi(value.c_str()) >= 0)
    {
        shell.options().pagesize = std::atoi(value.c_str());
    }
    else if (what == "feedback" && (value == "on" || value == "off"))
    {
        shell.options().feedback = (value == "on");
    }
    else if (what == "serveroutput" && (value == "on" || value == "off"))
    {
        shell.options().serveroutput = (value == "on");

        try
        {
            shell.apply_serveroutput();
        }
        catch (const Exception& ex)
        {
            std::cerr << ex.GetMessage() << '\n';
        }
    }
    else
    {
        std::cout << "Unknown or invalid SET command. Try: linesize, pagesize, feedback, serveroutput.\n";
        return;
    }

    std::cout << what << " set to " << value << ".\n";
}

/* -------------------------------------------------------------------------- */
/* input loop                                                                  */
/* -------------------------------------------------------------------------- */

enum class MetaResult
{
    not_meta,
    handled,
    exit_shell
};

MetaResult handle_meta_command(SqlShell& shell, const std::string& raw_line, const std::string& pending_sql);

int process_stream(SqlShell& shell, std::istream& in, bool echo_prompt)
{
    std::string sql;
    std::string line;

    for (;;)
    {
        if (echo_prompt)
        {
            std::cout << (sql.empty() ? "SQL> " : "   > ") << std::flush;
        }

        if (!std::getline(in, line))
        {
            /* EOF: run pending input if any, then stop */
            sql = trim(sql);
            if (!sql.empty())
            {
                shell.execute(sql);
            }
            return 1;
        }

        const std::string t = trim(line);

        /* '/' alone on a line terminates and executes the buffer */
        if (t == "/")
        {
            sql = trim(sql);
            if (!sql.empty())
            {
                shell.execute(sql);
            }
            sql.clear();
            continue;
        }

        if (sql.empty())
        {
            const MetaResult meta = handle_meta_command(shell, line, sql);

            if (meta == MetaResult::exit_shell)
            {
                return 0;
            }
            if (meta == MetaResult::handled)
            {
                continue;
            }
        }

        /* accumulate */
        sql += line;
        sql += '\n';

        /* sql terminator: ';' at the end of the line */
        std::string stripped = trim(sql);

        if (!stripped.empty() && stripped.back() == ';')
        {
            const bool plsql = is_plsql_unit(stripped);

            /* plsql blocks typed on a single line can end with ';' too */
            const bool single_line = stripped.find('\n') == std::string::npos;

            if (!plsql)
            {
                stripped.pop_back();
                shell.execute(trim(stripped));
                sql.clear();
            }
            else if (single_line)
            {
                shell.execute(stripped);
                sql.clear();
            }
        }
    }
}

MetaResult handle_meta_command(SqlShell& shell, const std::string& raw_line, const std::string& pending_sql)
{
    (void)pending_sql;

    const std::string cmd   = trim(raw_line);
    const std::string lower_cmd = lower(cmd);

    if (cmd.empty())
    {
        return MetaResult::handled;
    }

    if (lower_cmd == "exit" || lower_cmd == "quit")
    {
        return MetaResult::exit_shell;
    }
    if (lower_cmd == "help" || lower_cmd == "?")
    {
        print_help(shell.options());
        return MetaResult::handled;
    }
    if (starts_with_ci(lower_cmd, "connect ") || starts_with_ci(lower_cmd, "conn "))
    {
        const size_t skip = starts_with_ci(lower_cmd, "connect ") ? 8 : 5;
        ConnectString cs;

        if (parse_connect_string(trim(cmd.substr(skip)), cs))
        {
            try
            {
                shell.connect(cs);
            }
            catch (const Exception& ex)
            {
                std::cerr << ex.GetMessage() << '\n';
            }
        }
        else
        {
            std::cout << "Usage: connect user[/password]@connect_string\n";
        }
        return MetaResult::handled;
    }
    if (starts_with_ci(lower_cmd, "desc ") || starts_with_ci(lower_cmd, "describe "))
    {
        const size_t skip = starts_with_ci(lower_cmd, "describe ") ? 9 : 5;
        const std::string obj = trim(cmd.substr(skip));

        if (!obj.empty())
        {
            shell.describe(obj);
        }
        else
        {
            std::cout << "Usage: describe <object>\n";
        }
        return MetaResult::handled;
    }
    if (starts_with_ci(lower_cmd, "set "))
    {
        cmd_set(shell, trim(cmd.substr(4)));
        return MetaResult::handled;
    }
    if (lower_cmd[0] == '@' || starts_with_ci(lower_cmd, "start "))
    {
        const size_t skip = lower_cmd[0] == '@' ? 1 : 6;
        const std::string file = trim(cmd.substr(skip));
        std::ifstream script(file);

        if (!script)
        {
            std::cout << "Cannot open script file: " << file << '\n';
        }
        else
        {
            if (!process_stream(shell, script, false))
            {
                return MetaResult::exit_shell;
            }
        }
        return MetaResult::handled;
    }

    return MetaResult::not_meta;
}

} // namespace

/* -------------------------------------------------------------------------- */
/* main                                                                        */
/* -------------------------------------------------------------------------- */

static void usage(const char* prog)
{
    std::cout <<
        "sqlshell - minimal SQL*Plus-like console (OCILIB C++ API)\n"
        "\n"
        "Usage: " << prog << " [user[/password]@connect_string]\n"
        "\n"
        "Examples:\n"
        "  " << prog << " scott/tiger@//localhost:1522/freepdb1\n"
        "  " << prog << " scott@//localhost:1522/freepdb1   (prompts for password)\n"
        "\n"
        "Type 'help' once connected.\n";
}

int main(int argc, char* argv[])
{
    if (argc > 1 && (std::string(argv[1]) == "-h" || std::string(argv[1]) == "--help" || std::string(argv[1]) == "-?"))
    {
        usage(argv[0]);
        return EXIT_SUCCESS;
    }

    ConnectString cs;

    if (argc > 1)
    {
        if (!parse_connect_string(argv[1], cs))
        {
            std::cerr << "Invalid connect string. Expected user[/password]@connect_string\n";
            usage(argv[0]);
            return EXIT_FAILURE;
        }
    }
    else
    {
        std::cout << "Enter connect string (user[/password]@connect_string): " << std::flush;

        std::string input;
        if (!std::getline(std::cin, input) || !parse_connect_string(trim(input), cs))
        {
            std::cerr << "Invalid connect string.\n";
            return EXIT_FAILURE;
        }
    }

    try
    {
        Environment env;
        SqlShell shell(env, ShellOptions{});

        shell.connect(cs);

        const bool interactive = os_isatty(stdin) != 0;
        process_stream(shell, std::cin, interactive);
    }
    catch (const Exception& ex)
    {
        std::cerr << ex.GetMessage() << '\n';
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
