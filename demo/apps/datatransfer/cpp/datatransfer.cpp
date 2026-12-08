/*
 * datatransfer - JSON export/import utility for Oracle tables (OCILIB C++ API)
 *
 * Usage:
 *   datatransfer export user[/pwd]@db <table> <out.json> [--arraysize N] [--lines] [--query "sql"]
 *   datatransfer import user[/pwd]@db <table> <in.json>  [--arraysize N] [--lines] [--commit-every N]
 *
 * Export format:
 *   default   - a JSON array of row objects, keyed by column name
 *   --lines   - JSON Lines (NDJSON): one row object per line, streaming friendly
 *
 * Import accepts both shapes (--lines must be passed for JSON Lines input).
 * Bind types are inferred from the TARGET TABLE column metadata, not from JSON values.
 *
 * Bind types are inferred from the target table column metadata and use typed
 * vector arrays: Number/Date/Timestamp/bool/string binds - exact and NLS-independent.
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
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <memory>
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

constexpr size_t MAX_STRING_SIZE = 4000;
const char* ISO_DATE_FMT = "YYYY-MM-DD\"T\"HH24:MI:SS";
const char* ISO_TMSP_FMT = "YYYY-MM-DD\"T\"HH24:MI:SS.FF6";

/* -------------------------------------------------------------------------- */
/* helpers                                                                     */
/* -------------------------------------------------------------------------- */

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
/* export                                                                      */
/* -------------------------------------------------------------------------- */

/* fill a json object node with the current resultset row, typed per column */
void row_to_json(Json& json, JsonNode obj, Resultset& rs)
{
    for (const Column& col : rs.Columns())
    {
        const UInt32 index = rs.GetColumnIndex(col.GetName());
        const String name  = col.GetName();

        if (rs.IsColumnNull(index))
        {
            obj.SetField(name, json.CreateNull());
            continue;
        }

        switch (static_cast<int>(col.GetType()))
        {
            case TypeNumeric:
                obj.SetField(name, json.CreateNumber(rs.Get<Number>(index)));
                break;
            case TypeDate:
                obj.SetField(name, json.CreateDate(rs.Get<Date>(index)));
                break;
            case TypeTimestamp:
                obj.SetField(name, json.CreateTimestamp(rs.Get<Timestamp>(index)));
                break;
            case TypeBoolean:
                obj.SetField(name, json.CreateBoolean(rs.Get<bool>(index)));
                break;
            default:
                obj.SetField(name, json.CreateString(rs.Get<String>(index)));
                break;
        }
    }
}

int do_export(const Connection& con, const std::string& sql, const std::string& file, int arraysize, bool lines)
{
    const auto start = std::chrono::steady_clock::now();

    Statement st(const_cast<Connection&>(con));
    st.SetFetchSize(static_cast<UInt32>(arraysize));

    Resultset rs = st.ExecuteAndGetResultset(sql);
    if (!rs)
    {
        std::cerr << "Statement did not produce a result set.\n";
        return 1;
    }

    std::ofstream out(file);
    if (!out)
    {
        std::cerr << "Cannot open output file: " << file << '\n';
        return 1;
    }

    uint64_t rows = 0;

    if (lines)
    {
        /* JSON Lines: one document per row, streamed */
        for (const Row& row : rs.Rows())
        {
            (void)row;

            Json json(const_cast<Connection&>(con));
            json.FromString("{}");
            json.SetMutable(true);

            row_to_json(json, json.GetRoot(), rs);

            out << json.ToString(Json::JsonPrint()) << '\n';
            ++rows;
        }
    }
    else
    {
        /* single JSON array document */
        Json json(const_cast<Connection&>(con));
        json.FromString("[]");
        json.SetMutable(true);
        JsonNode arr = json.GetRoot();

        for (const Row& row : rs.Rows())
        {
            (void)row;

            JsonNode obj = json.CreateObject();
            row_to_json(json, obj, rs);
            arr.AppendItem(obj);
            ++rows;
        }

        out << json.ToString(Json::Pretty) << '\n';
    }

    const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();

    std::cout << rows << " row(s) exported to " << file << " in " << secs << "s";
    if (secs > 0.001)
    {
        std::cout << " (" << static_cast<uint64_t>(rows / secs) << " rows/s)";
    }
    std::cout << '\n';

    return 0;
}

/* -------------------------------------------------------------------------- */
/* import                                                                      */
/* -------------------------------------------------------------------------- */

enum class BindKind
{
    text,
    number,
    date,
    timestamp,
    boolean
};

BindKind column_bind_kind(const Column& col)
{
    switch (static_cast<int>(col.GetType()))
    {
        case TypeNumeric:   return BindKind::number;
        case TypeDate:      return BindKind::date;
        case TypeTimestamp: return BindKind::timestamp;
        case TypeBoolean:   return BindKind::boolean;
        default:            return BindKind::text;
    }
}

/* per-column array storage - only the vector matching kind is used */
struct ImportColumn
{
    std::string name;
    BindKind    kind = BindKind::text;
    size_t      size = 0;
    UInt32      subtype = 0; /* timestamp column subtype (OCI_TIMESTAMP*) */

    std::vector<String>    texts;
    std::vector<Number>    numbers;
    std::vector<Date>      dates;
    std::vector<Timestamp> timestamps;
    std::vector<bool>      bools;
    std::unique_ptr<BindInfo> bind;
};

/* extract one json field value into the column storage at position pos */
void json_field_to_bind(JsonNode& row, ImportColumn& col, size_t pos, size_t rownum)
{
    const bool missing = !row.HasField(col.name);
    JsonNode field = missing ? JsonNode() : row.GetFieldByName(col.name);

    if (missing || !field || field.GetType() == Json::NodeNull || field.IsNullValue())
    {
        col.bind->SetDataNull(true, static_cast<UInt32>(pos));
        return;
    }

    const auto type = static_cast<int>(field.GetType());

    switch (col.kind)
    {
        case BindKind::text:
        {
            if (type == Json::NodeString)
            {
                col.texts[pos] = field.GetString();
            }
            else if (type == Json::NodeNumber)
            {
                col.texts[pos] = field.GetNumeric<Number>().ToString();
            }
            else
            {
                std::cerr << "Row " << rownum << ", column " << col.name
                          << ": unsupported JSON type for string column, inserted as NULL.\n";
                col.bind->SetDataNull(true, static_cast<UInt32>(pos));
            }
            return;
        }

        case BindKind::number:
        {
            if (type == Json::NodeNumber)
            {
                col.numbers[pos] = field.GetNumeric<Number>();
            }
            else if (type == Json::NodeString)
            {
                col.numbers[pos].FromString(field.GetString());
            }
            else
            {
                col.bind->SetDataNull(true, static_cast<UInt32>(pos));
            }
            return;
        }

        case BindKind::date:
        {
            if (type == Json::NodeDate)
            {
                col.dates[pos] = field.GetDate();
            }
            else if (type == Json::NodeString)
            {
                col.dates[pos].FromString(field.GetString(), ISO_DATE_FMT);
            }
            else
            {
                col.bind->SetDataNull(true, static_cast<UInt32>(pos));
            }
            return;
        }

        case BindKind::timestamp:
        {
            if (type == Json::NodeTimestamp)
            {
                col.timestamps[pos] = field.GetTimestamp();
            }
            else if (type == Json::NodeString)
            {
                col.timestamps[pos].FromString(field.GetString(), ISO_TMSP_FMT);
            }
            else
            {
                col.bind->SetDataNull(true, static_cast<UInt32>(pos));
            }
            return;
        }

        case BindKind::boolean:
        {
            if (type == Json::NodeBoolean)
            {
                col.bools[pos] = field.GetBoolean();
            }
            else
            {
                col.bind->SetDataNull(true, static_cast<UInt32>(pos));
            }
            return;
        }
    }
}

struct ImportStats
{
    uint64_t total    = 0;
    uint64_t inserted = 0;
    uint64_t failed   = 0;
};

void flush_batch(Statement& st, ImportStats& stats, uint64_t base_row)
{
    try
    {
        st.ExecutePrepared();
    }
    catch (const Exception& ex)
    {
        std::cerr << "batch error: " << ex.what() << '\n';
        for (const Exception& err : st.GetBatchErrors())
        {
            std::cerr << "Row " << (base_row + err.GetRow()) << ": " << err.what() << '\n';
            stats.failed++;
        }
    }

    stats.inserted += st.GetAffectedRows();
}

int do_import(Environment& env, const Connection& con, const std::string& table,
              const std::string& file, int arraysize, bool lines, int commit_every)
{
    (void)env;
    const auto start = std::chrono::steady_clock::now();

    /* ---- describe target table ---- */

    TypeInfo tbl;
    try
    {
        tbl = TypeInfo(const_cast<Connection&>(con), table, TypeInfo::Table);
    }
    catch (const Exception&)
    {
        std::cerr << "Cannot describe table " << table << '\n';
        return 1;
    }

    std::vector<ImportColumn> columns;
    std::ostringstream insert;

    insert << "insert into " << table << " (";

    bool first = true;
    for (const Column& col : tbl.Columns())
    {
        ImportColumn ic;
        ic.name = col.GetName();
        ic.kind = column_bind_kind(col);
        ic.size = std::min<size_t>(col.GetSize() > 0 ? col.GetSize() : MAX_STRING_SIZE, MAX_STRING_SIZE);

        /* timestamp array binds are typed per column subtype (plain/TZ/LTZ) */
        if (ic.kind == BindKind::timestamp)
        {
            ic.subtype = col.GetSubType();
        }

        if (!first) insert << ',';
        insert << '"' << ic.name << '"';
        first = false;

        columns.push_back(std::move(ic));
    }

    insert << ") values (";

    /* ---- values: plain placeholders, typed array binds do the conversion ---- */

    for (size_t i = 0; i < columns.size(); ++i)
    {
        if (i) insert << ',';
        insert << ':' << (i + 1);
    }

    insert << ')';

    /* ---- prepare and bind arrays ---- */

    Statement st(const_cast<Connection&>(con));
    st.Prepare(insert.str());
    st.SetBindArraySize(static_cast<UInt32>(arraysize));

    for (size_t i = 0; i < columns.size(); ++i)
    {
        ImportColumn& c = columns[i];
        const std::string bname = ":" + std::to_string(i + 1);

        switch (c.kind)
        {
            case BindKind::text:
                c.texts.resize(arraysize);
                c.bind.reset(new BindInfo(st.Bind(bname, c.texts, static_cast<UInt32>(c.size), BindInfo::In)));
                break;
            case BindKind::number:
                /* object array elements must be allocated handles: default-constructed
                   wrappers are empty, so fill the vector with per-slot instances */
                c.numbers.reserve(arraysize);
                for (int k = 0; k < arraysize; ++k) c.numbers.emplace_back(env, true);
                c.bind.reset(new BindInfo(st.Bind(bname, c.numbers, BindInfo::In)));
                break;
            case BindKind::date:
                c.dates.reserve(arraysize);
                for (int k = 0; k < arraysize; ++k) c.dates.emplace_back(env, true);
                c.bind.reset(new BindInfo(st.Bind(bname, c.dates, BindInfo::In)));
                break;
            case BindKind::timestamp:
                c.timestamps.reserve(arraysize);
                for (int k = 0; k < arraysize; ++k)
                    c.timestamps.emplace_back(env, static_cast<Timestamp::TimestampTypeValues>(c.subtype));
                c.bind.reset(new BindInfo(st.Bind(bname, c.timestamps,
                                                  static_cast<Timestamp::TimestampTypeValues>(c.subtype), BindInfo::In)));
                break;
            case BindKind::boolean:
                c.bools.resize(arraysize);
                c.bind.reset(new BindInfo(st.Bind(bname, c.bools, BindInfo::In)));
                break;
        }
    }

    /* ---- read input and fill batches ---- */

    ImportStats stats;
    size_t pos = 0;

    auto import_row = [&](JsonNode row)
    {
        if (static_cast<int>(row.GetType()) != Json::NodeObject)
        {
            std::cerr << "Row " << (stats.total + 1) << ": not a JSON object, skipped.\n";
            stats.failed++;
            return;
        }

        for (size_t i = 0; i < columns.size(); ++i)
        {
            try
            {
                json_field_to_bind(row, columns[i], pos, stats.total + 1);
            }
            catch (const Exception& ex)
            {
                std::cerr << "Row " << (stats.total + 1) << ", column " << columns[i].name
                          << ": " << ex.what() << " - inserted as NULL.\n";
                columns[i].bind->SetDataNull(true, static_cast<UInt32>(pos));
            }
        }

        ++pos;
        ++stats.total;

        if (pos >= static_cast<size_t>(arraysize))
        {
            st.SetBindArraySize(static_cast<UInt32>(pos));
            flush_batch(st, stats, stats.total - pos);
            pos = 0;
        }
    };

    if (lines)
    {
        std::ifstream in(file);
        if (!in)
        {
            std::cerr << "Cannot open input file: " << file << '\n';
            return 1;
        }

        std::string line;

        while (std::getline(in, line))
        {
            if (line.empty())
            {
                continue;
            }

            try
            {
                Json json(const_cast<Connection&>(con));
                json.FromString(line);
                import_row(json.GetRoot());
            }
            catch (const Exception& ex)
            {
                std::cerr << "Skipping invalid JSON line: " << ex.what() << '\n';
                stats.failed++;
            }
        }
    }
    else
    {
        std::ifstream in(file, std::ios::binary);
        if (!in)
        {
            std::cerr << "Cannot open input file: " << file << '\n';
            return 1;
        }

        std::ostringstream ss;
        ss << in.rdbuf();

        Json json(const_cast<Connection&>(con));
        json.FromString(ss.str());
        JsonNode root = json.GetRoot();

        if (static_cast<int>(root.GetType()) == Json::NodeArray)
        {
            for (JsonNode row : root)
            {
                import_row(row);

                if (commit_every > 0 && stats.total % static_cast<uint64_t>(commit_every) == 0)
                {
                    if (pos > 0)
                    {
                        st.SetBindArraySize(static_cast<UInt32>(pos));
                        flush_batch(st, stats, stats.total - pos);
                        pos = 0;
                    }
                    const_cast<Connection&>(con).Commit();
                }
            }
        }
        else if (static_cast<int>(root.GetType()) == Json::NodeObject)
        {
            import_row(root);
        }
        else
        {
            std::cerr << "JSON root must be an array of row objects or a single object.\n";
            return 1;
        }
    }

    /* ---- final partial batch ---- */

    if (pos > 0)
    {
        st.SetBindArraySize(static_cast<UInt32>(pos));
        flush_batch(st, stats, stats.total - pos);
    }

    if (stats.failed > 0)
    {
        const_cast<Connection&>(con).Rollback();
        std::cout << "Errors encountered, transaction rolled back.\n";
    }
    else
    {
        const_cast<Connection&>(con).Commit();
    }

    const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();

    std::cout << stats.total << " row(s) read, " << stats.inserted << " row(s) inserted into " << table << " in " << secs << "s";
    if (secs > 0.001)
    {
        std::cout << " (" << static_cast<uint64_t>(stats.inserted / secs) << " rows/s)";
    }
    std::cout << '\n';

    if (stats.failed)
    {
        std::cout << stats.failed << " row(s) failed.\n";
    }

    return 0;
}

} // namespace

/* -------------------------------------------------------------------------- */
/* main                                                                        */
/* -------------------------------------------------------------------------- */

static void usage(const char* prog)
{
    std::cout <<
        "datatransfer - JSON export/import utility (OCILIB C++ API)\n"
        "\n"
        "Usage:\n"
        "  " << prog << " export user[/pwd]@db <table> <out.json> [--arraysize N] [--lines] [--query \"sql\"]\n"
        "  " << prog << " import user[/pwd]@db <table> <in.json>  [--arraysize N] [--lines] [--commit-every N]\n"
        "\n"
        "Examples:\n"
        "  " << prog << " export usr/pwd@//localhost:1522/freepdb1 employees emp.json\n"
        "  " << prog << " import usr/pwd@//localhost:1522/freepdb1 employees emp.json --commit-every 5000\n";
}

int main(int argc, char* argv[])
{
    if (argc < 5)
    {
        usage(argv[0]);
        return EXIT_FAILURE;
    }

    const bool is_export = equals_ci(argv[1], "export");
    if (!is_export && !equals_ci(argv[1], "import"))
    {
        usage(argv[0]);
        return EXIT_FAILURE;
    }

    ConnectString cs;
    if (!parse_connect_string(argv[2], cs))
    {
        std::cerr << "Invalid connect string. Expected user[/password]@connect_string\n";
        return EXIT_FAILURE;
    }

    const std::string table = argv[3];
    const std::string file  = argv[4];

    int arraysize = 1000;
    int commit_every = 0;
    bool lines = false;
    std::string query;

    for (int i = 5; i < argc; ++i)
    {
        const std::string arg = argv[i];

        if (equals_ci(arg, "--arraysize") && i + 1 < argc)
        {
            arraysize = std::max(1, std::atoi(argv[++i]));
        }
        else if (equals_ci(arg, "--commit-every") && i + 1 < argc)
        {
            commit_every = std::atoi(argv[++i]);
        }
        else if (equals_ci(arg, "--lines"))
        {
            lines = true;
        }
        else if (equals_ci(arg, "--query") && i + 1 < argc)
        {
            query = argv[++i];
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
        Environment env;
        Connection con(AuthInfo(env, cs.user, cs.password), cs.db);

        const int rc = is_export
            ? do_export(con, query.empty() ? "select * from " + table : query, file, arraysize, lines)
            : do_import(env, con, table, file, arraysize, lines, commit_every);

        return rc == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
    }
    catch (const Exception& ex)
    {
        std::cerr << ex.what() << '\n';
        return EXIT_FAILURE;
    }
}
