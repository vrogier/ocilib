/*
 * dbmonitor - live database monitoring console (OCILIB C++ API)
 *
 * Usage:
 *   dbmonitor user[/pwd]@db [--interval seconds] [--notify table ...]
 *
 * Features:
 *   - refreshing console dashboard: instance/session info, session counts
 *     by status (requires SELECT on v$session - degrades gracefully),
 *     pool statistics
 *   - optional continuous query notification: `--notify emp dept` prints
 *     change events (object, operation, rowid) as they happen
 *   - connections are served from an OCILIB connection pool
 *   - runs until Ctrl-C
 *
 * The environment is created in events mode: notification callbacks fire on
 * Oracle client threads while the main thread refreshes the dashboard.
 * Console output is serialized with a mutex.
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

#include <chrono>
#include <cstdlib>
#include <ctime>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>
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

std::mutex print_mutex;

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

void clear_screen()
{
#ifdef _WIN32
    std::system("cls");
#else
    std::cout << "\033[2J\033[H";
#endif
}

/* -------------------------------------------------------------------------- */
/* dashboard                                                                   */
/* -------------------------------------------------------------------------- */

/* run a query and print it as pipe-separated rows; degrades gracefully */
void print_query(const Connection& con, const std::string& sql, const std::string& title)
{
    std::cout << "-- " << title << '\n';

    try
    {
        Statement st(con);
        Resultset rs = st.ExecuteAndGetResultset(sql);

        size_t rows = 0;

        for (const Row& row : rs.Rows())
        {
            const auto count = rs.GetColumnCount();

            std::cout << "   ";
            for (UInt32 i = 0; i < count; ++i)
            {
                std::string value = row.Get<String>(i);

                std::cout << (i ? " | " : "") << value;
                if (value.size() < 16)
                {
                    std::cout << std::string(16 - value.size(), ' ');
                }
            }
            std::cout << '\n';
            ++rows;
        }

        if (!rows)
        {
            std::cout << "   (no rows)\n";
        }
    }
    catch (const Exception&)
    {
        std::cout << "   (unavailable - insufficient privileges?)\n";
    }
}

void refresh_dashboard(const Pool& pool, const std::string& usr, const std::string& db, int notify_count)
{
    /* pooled connection, checked out per refresh cycle - RAII release */
    Connection con = const_cast<Pool&>(pool).GetConnection();

    char timebuf[32];
    const std::time_t now = std::time(nullptr);
    std::strftime(timebuf, sizeof(timebuf), "%Y-%m-%d %H:%M:%S", std::localtime(&now));

    std::lock_guard<std::mutex> lock(print_mutex);

    clear_screen();

    std::cout << "dbmonitor - " << usr << "@" << db << " - " << timebuf << '\n';
    std::cout << "==============================================================\n";

    print_query(con,
                "select sys_context('USERENV','INSTANCE_NAME') as instance, "
                "sys_context('USERENV','SERVER_HOST') as host, "
                "sys_context('USERENV','SESSION_USER') as session_user from dual",
                "instance");

    print_query(con,
                "select status, count(*) as sessions from v$session group by status order by 2 desc",
                "sessions by status (v$session)");

    print_query(con,
                "select object_type, count(*) as count from user_objects group by object_type order by 2 desc",
                "my objects");

    std::cout << "-- connection pool\n";
    std::cout << "   opened: " << const_cast<Pool&>(pool).GetOpenedConnectionsCount()
              << "  busy: " << const_cast<Pool&>(pool).GetBusyConnectionsCount()
              << "  (min " << const_cast<Pool&>(pool).GetMinSize()
              << ", max " << const_cast<Pool&>(pool).GetMaxSize() << ")\n";

    if (notify_count > 0)
    {
        std::cout << "-- change notification\n";
        std::cout << "   watching " << notify_count << " table(s) - events print below as they arrive\n";
    }

    std::cout << "\n(Ctrl-C to quit)\n" << std::flush;
}

} // namespace

/* -------------------------------------------------------------------------- */
/* main                                                                        */
/* -------------------------------------------------------------------------- */

static void usage(const char* prog)
{
    std::cout <<
        "dbmonitor - live database monitoring console (OCILIB C++ API)\n"
        "\n"
        "Usage: " << prog << " user[/pwd]@db [--interval seconds] [--notify table ...]\n"
        "\n"
        "Examples:\n"
        "  " << prog << " usr/pwd@//localhost:1522/freepdb1\n"
        "  " << prog << " usr/pwd@//localhost:1522/freepdb1 --interval 5 --notify xfer_test\n"
        "\n"
        "Runs until Ctrl-C. v$session panel requires SELECT privilege on v$session.\n";
}

int main(int argc, char* argv[])
{
    if (argc < 2)
    {
        usage(argv[0]);
        return EXIT_FAILURE;
    }

    ConnectString cs;
    int interval = 5;
    std::vector<std::string> notify_tables;

    if (!parse_connect_string(argv[1], cs))
    {
        std::cerr << "Invalid connect string. Expected user[/password]@connect_string\n";
        usage(argv[0]);
        return EXIT_FAILURE;
    }

    for (int i = 2; i < argc; ++i)
    {
        const std::string arg = argv[i];

        if (arg == "--interval" && i + 1 < argc)
        {
            interval = std::max(1, std::atoi(argv[++i]));
        }
        else if (arg == "--notify")
        {
            while (i + 1 < argc && argv[i + 1][0] != '-')
            {
                notify_tables.emplace_back(argv[++i]);
            }
        }
        else
        {
            std::cerr << "Unknown option: " << arg << '\n';
            usage(argv[0]);
            return EXIT_FAILURE;
        }
    }

    if (cs.password.empty())
    {
        cs.password = read_password("Enter password for " + cs.user + ": ");
    }

    try
    {
        Environment env(Environment::Events);

        AuthInfo auth(env, cs.user, cs.password);

        Pool pool(auth, cs.db, Pool::ConnectionPool, 2, 8, 1);

        /* ---- optional change notification ---- */

        Connection notify_con;
        Subscription sub;

        if (!notify_tables.empty())
        {
            notify_con = pool.GetConnection();

            const std::string subname = "dbmonitor-" + std::to_string(static_cast<unsigned>(std::time(nullptr)));

            /* the handler lambda captures nothing globally: output serialization
               goes through the shared print mutex */
            sub = Subscription(notify_con, subname, Subscription::AllChanges,
                         [](Event& evt)
                         {
                             std::string op;

                             switch (static_cast<int>(evt.GetObjectEvent()))
                             {
                                 case Event::ObjectInserted: op = "INSERT"; break;
                                 case Event::ObjectUpdated: op = "UPDATE"; break;
                                 case Event::ObjectDeleted: op = "DELETE"; break;
                                 case Event::ObjectAltered:  op = "ALTER";  break;
                                 case Event::ObjectDropped:   op = "DROP";   break;
                                 default:            op = "unknown"; break;
                             }

                             char timebuf[32];
                             const std::time_t now = std::time(nullptr);
                             std::strftime(timebuf, sizeof(timebuf), "%H:%M:%S", std::localtime(&now));

                             std::lock_guard<std::mutex> lock(print_mutex);
                             std::cout << "[" << timebuf << "] event: " << op << " "
                                       << evt.GetObjectName() << " " << evt.GetRowID() << '\n' << std::flush;
                         });

            for (const auto& table : notify_tables)
            {
                sub.Watch("select * from " + table);
                std::cout << "Watching table " << table << '\n';
            }

            /* keep notify_con and sub alive for the program lifetime:
               the subscription dies with its connection */
        }

        std::cout << "Starting monitor - refresh every " << interval << "s\n";
        std::this_thread::sleep_for(std::chrono::seconds(1));

        for (;;)
        {
            try
            {
                refresh_dashboard(pool, cs.user, cs.db, static_cast<int>(notify_tables.size()));
            }
            catch (const Exception& ex)
            {
                std::lock_guard<std::mutex> lock(print_mutex);
                std::cerr << ex.what() << '\n';
            }

            std::this_thread::sleep_for(std::chrono::seconds(interval));
        }
    }
    catch (const Exception& ex)
    {
        std::cerr << ex.what() << '\n';
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
