/*
 * jsonstore - document-store CLI over Oracle SODA (OCILIB C++ API)
 *
 * Usage:
 *   jsonstore user[/pwd]@db create      <collection> [--meta json|@file]
 *   jsonstore user[/pwd]@db drop        <collection>
 *   jsonstore user[/pwd]@db list
 *   jsonstore user[/pwd]@db insert      <collection> <json|@file>...
 *   jsonstore user[/pwd]@db find        <collection> [--filter qbe|@file] [--key k] [--limit n] [--skip n] [--keys-only]
 *   jsonstore user[/pwd]@db get         <collection> <key>
 *   jsonstore user[/pwd]@db replace     <collection> <key> <json|@file>
 *   jsonstore user[/pwd]@db remove      <collection> [--filter qbe|@file] [--key k]
 *   jsonstore user[/pwd]@db count       <collection> [--filter qbe|@file]
 *
 * QBE filters use Oracle's SODA query-by-example syntax, e.g. '{"age":{"$gt":30}}'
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

#include <cctype>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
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

bool equals_ci(const std::string& a, const std::string& b)
{
    if (a.size() != b.size())
    {
        return false;
    }

    for (size_t i = 0; i < a.size(); ++i)
    {
        if (std::tolower(static_cast<unsigned char>(a[i])) != std::tolower(static_cast<unsigned char>(b[i])))
        {
            return false;
        }
    }

    return true;
}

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

/* literal json or @file contents */
std::string read_json_arg(const std::string& arg)
{
    if (arg.empty() || arg[0] != '@')
    {
        return arg;
    }

    std::ifstream in(arg.substr(1), std::ios::binary);
    if (!in)
    {
        throw std::runtime_error("Cannot open file: " + arg.substr(1));
    }

    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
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
    }
    out.db = input.substr(at + 1);

    return !out.user.empty() && !out.db.empty();
}

/* RAII open-or-fail helper: opening a missing collection does not throw in the
   C++ API (it returns an empty handle), so centralize the check */
SodaCollection open_collection(SodaDatabase& sdb, const std::string& name)
{
    SodaCollection coll = sdb.OpenCollection(name);

    if (!coll)
    {
        throw std::runtime_error("Collection '" + name + "' does not exist");
    }

    return coll;
}

} // namespace

static void usage(const char* prog)
{
    std::cout <<
        "jsonstore - document-store CLI over Oracle SODA (OCILIB C++ API)\n"
        "\n"
        "Usage:\n"
        "  " << prog << " user[/pwd]@db create  <collection> [--meta json|@file]\n"
        "  " << prog << " user[/pwd]@db drop    <collection>\n"
        "  " << prog << " user[/pwd]@db list\n"
        "  " << prog << " user[/pwd]@db insert  <collection> <json|@file>...\n"
        "  " << prog << " user[/pwd]@db find    <collection> [--filter qbe|@file] [--key k] [--limit n] [--skip n] [--keys-only]\n"
        "  " << prog << " user[/pwd]@db get     <collection> <key>\n"
        "  " << prog << " user[/pwd]@db replace <collection> <key> <json|@file>\n"
        "  " << prog << " user[/pwd]@db remove  <collection> [--filter qbe|@file] [--key k]\n"
        "  " << prog << " user[/pwd]@db count   <collection> [--filter qbe|@file]\n";
}

int main(int argc, char* argv[])
{
    if (argc < 3)
    {
        usage(argv[0]);
        return EXIT_FAILURE;
    }

    ConnectString cs;
    if (!parse_connect_string(argv[1], cs))
    {
        std::cerr << "Invalid connect string. Expected user[/password]@connect_string\n";
        return EXIT_FAILURE;
    }

    const std::string cmd = argv[2];

    /* ---- options + positional parsing ---- */

    std::string filter, key, meta;
    int limit = -1, skip = -1;
    bool keys_only = false;
    std::vector<std::string> pos;

    for (int i = 3; i < argc; ++i)
    {
        const std::string arg = argv[i];

        if (equals_ci(arg, "--filter") && i + 1 < argc)     { filter = argv[++i]; }
        else if (equals_ci(arg, "--key") && i + 1 < argc)   { key = argv[++i]; }
        else if (equals_ci(arg, "--meta") && i + 1 < argc)  { meta = argv[++i]; }
        else if (equals_ci(arg, "--limit") && i + 1 < argc) { limit = std::atoi(argv[++i]); }
        else if (equals_ci(arg, "--skip") && i + 1 < argc)  { skip = std::atoi(argv[++i]); }
        else if (equals_ci(arg, "--keys-only"))             { keys_only = true; }
        else if (!arg.empty() && arg[0] == '-')
        {
            std::cerr << "Unknown option: " << arg << '\n';
            return EXIT_FAILURE;
        }
        else
        {
            pos.push_back(arg);
        }
    }

    if (!filter.empty() && filter[0] == '@')
    {
        try
        {
            filter = read_json_arg(filter);
        }
        catch (const std::exception& ex)
        {
            std::cerr << ex.what() << '\n';
            return EXIT_FAILURE;
        }
    }

    if (cs.password.empty())
    {
        cs.password = read_password("Enter password for " + cs.user + ": ");
    }

    try
    {
        Environment env;
        Connection con(AuthInfo(env, cs.user, cs.password), cs.db);
        SodaDatabase sdb(con);

        int rc = EXIT_SUCCESS;
        bool need_commit = false;

        if (equals_ci(cmd, "create"))
        {
            if (pos.empty()) throw std::runtime_error("create: missing collection name");

            SodaCollection coll = meta.empty()
                ? sdb.CreateCollection(pos[0])
                : sdb.CreateCollection(pos[0], read_json_arg(meta));

            std::cout << "collection '" << coll.GetName() << "' created\n";
            need_commit = true;
        }
        else if (equals_ci(cmd, "drop"))
        {
            if (pos.empty()) throw std::runtime_error("drop: missing collection name");

            SodaCollection coll = open_collection(sdb, pos[0]);
            coll.Drop();

            std::cout << "collection '" << pos[0] << "' dropped\n";
            need_commit = true;
        }
        else if (equals_ci(cmd, "list"))
        {
            const auto names = sdb.GetCollectionNames();

            std::cout << names.size() << " collection(s):\n";
            for (const auto& name : names)
            {
                std::cout << "  " << name << '\n';
            }
        }
        else if (equals_ci(cmd, "insert"))
        {
            if (pos.size() < 2) throw std::runtime_error("insert: missing collection name or json documents");

            SodaCollection coll = open_collection(sdb, pos[0]);
            int inserted = 0;

            for (size_t i = 1; i < pos.size(); ++i)
            {
                try
                {
                    SodaDocument doc = sdb.CreateDocumentFromText(read_json_arg(pos[i]));
                    coll.Insert(doc);

                    std::cout << "inserted key='" << doc.GetKey() << "'\n";
                    ++inserted;
                }
                catch (const Exception& ex)
                {
                    std::cerr << "insert failed for document " << i << ": " << ex.what() << '\n';
                    rc = EXIT_FAILURE;
                }
            }

            std::cout << inserted << " document(s) inserted\n";
            need_commit = inserted > 0;
        }
        else if (equals_ci(cmd, "find"))
        {
            if (pos.empty()) throw std::runtime_error("find: missing collection name");

            SodaCollection coll = open_collection(sdb, pos[0]);

            SodaOptions opt(sdb);
            bool have_opt = false;

            if (!filter.empty()) { opt.SetFilter(filter);                        have_opt = true; }
            if (!key.empty())    { opt.SetKey(key);                              have_opt = true; }
            if (limit >= 0)      { opt.SetLimit(static_cast<UInt32>(limit));     have_opt = true; }
            if (skip >= 0)       { opt.SetSkip(static_cast<UInt32>(skip));       have_opt = true; }

            SodaDocumentCursor cur = have_opt ? coll.Find(opt) : coll.Find();
            uint64_t n = 0;
            SodaDocument doc;

            while ((doc = cur.GetNext()))
            {
                if (keys_only)
                {
                    std::cout << doc.GetKey() << '\n';
                }
                else
                {
                    std::cout << "key='" << doc.GetKey() << "' version='" << doc.GetVersion() << "'\n"
                              << "  " << doc.GetText() << '\n';
                }

                ++n;
            }

            (keys_only ? std::cerr : std::cout) << n << " document(s) found\n";
        }
        else if (equals_ci(cmd, "get"))
        {
            if (pos.size() < 2) throw std::runtime_error("get: missing collection name or key");

            SodaCollection coll = open_collection(sdb, pos[0]);
            SodaDocument doc = coll.FindOne(pos[1]);

            if (doc)
            {
                std::cout << "key='" << doc.GetKey() << "' version='" << doc.GetVersion()
                          << "' created='" << doc.GetCreatedOn() << "' modified='" << doc.GetLastModified() << "'\n"
                          << "  " << doc.GetText() << '\n';
            }
            else
            {
                std::cout << "no document with key '" << pos[1] << "'\n";
            }
        }
        else if (equals_ci(cmd, "replace"))
        {
            if (pos.size() < 3) throw std::runtime_error("replace: missing collection name, key or json");

            SodaCollection coll = open_collection(sdb, pos[0]);
            SodaDocument doc = sdb.CreateDocumentFromText(read_json_arg(pos[2]));

            coll.ReplaceOneByKey(pos[1], doc, true);

            std::cout << "document '" << pos[1] << "' replaced, new version='" << doc.GetVersion() << "'\n";
            need_commit = true;
        }
        else if (equals_ci(cmd, "remove"))
        {
            if (pos.empty()) throw std::runtime_error("remove: missing collection name");
            if (filter.empty() && key.empty())
            {
                throw std::runtime_error("remove: requires --filter or --key (refusing to empty the collection)");
            }

            SodaCollection coll = open_collection(sdb, pos[0]);
            uint64_t removed = 0;

            if (!key.empty())
            {
                removed = coll.RemoveOne(key) ? 1 : 0;
            }
            else
            {
                SodaOptions opt(sdb);
                opt.SetFilter(filter);

                coll.Remove(opt, &removed);
            }

            std::cout << removed << " document(s) removed\n";
            need_commit = removed > 0;
        }
        else if (equals_ci(cmd, "count"))
        {
            if (pos.empty()) throw std::runtime_error("count: missing collection name");

            SodaCollection coll = open_collection(sdb, pos[0]);

            /* the direct filter-string overload keeps this command trivial */
            const uint64_t n = coll.GetCount(filter);

            std::cout << n << " document(s)\n";
        }
        else
        {
            usage(argv[0]);
            return EXIT_FAILURE;
        }

        if (need_commit)
        {
            con.Commit();
        }

        return rc;
    }
    catch (const Exception& ex)
    {
        std::cerr << ex.what() << '\n';
        return EXIT_FAILURE;
    }
    catch (const std::exception& ex)
    {
        std::cerr << ex.what() << '\n';
        return EXIT_FAILURE;
    }
}
