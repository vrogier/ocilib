/*
 * sqlshell - minimal SQL*Plus-like interactive SQL console (OCILIB C API)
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

#include "ocilib.h"

#ifdef _MSC_VER
  #if defined(OCI_CHARSET_WIDE)
      #pragma comment(lib, "ocilibw.lib")
  #else
      #pragma comment(lib, "ocilib.lib")
  #endif
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#ifdef _WIN32
  #include <conio.h>
  #include <io.h>
  #define os_isatty(f)  _isatty(_fileno(f))
#else
  #include <unistd.h>
  #include <termios.h>
  #define os_isatty(f)  isatty(fileno(f))
#endif

#define SIZE_DB     512
#define SIZE_USR    128
#define SIZE_PWD    128
#define SIZE_LINE   4096
#define SIZE_SQL    65536
#define MAX_COLS    256
#define MAX_COLW    256

/* -------------------------------------------------------------------------- */
/* shell state                                                                 */
/* -------------------------------------------------------------------------- */

static OCI_Environment *env  = NULL;
static OCI_Connection  *con  = NULL;
static OCI_Statement   *stmt = NULL;

static int opt_linesize     = 120;
static int opt_pagesize     = 24;
static int opt_feedback     = 1;
static int opt_serveroutput = 1;
static int opt_interactive  = 0;
static int suppress_errors  = 0;

/* -------------------------------------------------------------------------- */
/* error handler                                                               */
/* -------------------------------------------------------------------------- */

static void err_handler(void *ctx, OCI_Error *err)
{
    (void)ctx;

    if (!suppress_errors)
    {
        fprintf(stderr, "%s\n", OCI_ErrorGetMessage(err));
    }
}

/* -------------------------------------------------------------------------- */
/* small helpers                                                               */
/* -------------------------------------------------------------------------- */

static char *trim(char *s)
{
    char *end;

    while (isspace((unsigned char)*s)) s++;
    end = s + strlen(s);
    while (end > s && isspace((unsigned char)end[-1])) *--end = 0;

    return s;
}

static int starts_with_ci(const char *s, const char *prefix)
{
    while (*prefix)
    {
        if (tolower((unsigned char)*s++) != tolower((unsigned char)*prefix++))
        {
            return 0;
        }
    }
    return 1;
}

/* first alphanumeric keyword of the input, lowercased into out (max len-1 chars) */
static void first_keyword(const char *sql, char *out, size_t len)
{
    size_t i = 0;

    while (isspace((unsigned char)*sql)) sql++;
    while (isalpha((unsigned char)*sql) && i + 1 < len)
    {
        out[i++] = (char)tolower((unsigned char)*sql++);
    }
    out[i] = 0;
}

/* is the accumulated input a PL/SQL-ish block, terminated by '/' ? */
static int is_plsql_unit(const char *sql)
{
    char kw[32];

    first_keyword(sql, kw, sizeof(kw));

    if (!strcmp(kw, "begin") || !strcmp(kw, "declare") || !strcmp(kw, "call"))
    {
        return 1;
    }

    if (!strcmp(kw, "create"))
    {
        /* scan the first few keywords for a plsql object type */
        const char *p = sql;
        int i;

        for (i = 0; i < 6 && *p; i++)
        {
            char w[32];
            size_t n = 0;

            while (isspace((unsigned char)*p)) p++;
            while (isalpha((unsigned char)*p) && n + 1 < sizeof(w))
            {
                w[n++] = (char)tolower((unsigned char)*p++);
            }
            w[n] = 0;

            if (!strcmp(w, "procedure") || !strcmp(w, "function") ||
                !strcmp(w, "package")   || !strcmp(w, "trigger")  ||
                !strcmp(w, "type"))
            {
                return 1;
            }
        }
    }

    return 0;
}

/* -------------------------------------------------------------------------- */
/* password prompt (no echo)                                                   */
/* -------------------------------------------------------------------------- */

static void read_password(const char *prompt, char *out, size_t len)
{
    size_t n = 0;

    fputs(prompt, stdout);
    fflush(stdout);

#ifdef _WIN32
    {
        int c;

        while ((c = _getch()) != '\r' && c != EOF && n + 1 < len)
        {
            if (c == '\b' || c == 127)
            {
                if (n > 0) n--;
            }
            else if (c >= 32)
            {
                out[n++] = (char)c;
            }
        }
    }
#else
    {
        struct termios oldt, newt;

        tcgetattr(STDIN_FILENO, &oldt);
        newt = oldt;
        newt.c_lflag &= (tcflag_t)~(ECHO | ICANON);
        tcsetattr(STDIN_FILENO, TCSANOW, &newt);

        {
            int c;

            while ((c = getchar()) != '\n' && c != EOF && n + 1 < len)
            {
                out[n++] = (char)c;
            }
        }

        tcsetattr(STDIN_FILENO, TCSANOW, &oldt);
    }
#endif

    out[n] = 0;
    fputc('\n', stdout);
}

/* -------------------------------------------------------------------------- */
/* connection management                                                       */
/* -------------------------------------------------------------------------- */

/* parse user[/password]@connect_string */
static int parse_connect_string(const char *input, char *usr, size_t usr_len,
                                char *pwd, size_t pwd_len, char *db, size_t db_len)
{
    const char *at   = strchr(input, '@');
    const char *slash;

    if (!at || at == input)
    {
        return 0;
    }

    slash = strchr(input, '/');

    if (slash && slash < at)
    {
        size_t n = (size_t)(slash - input);

        if (n >= usr_len) n = usr_len - 1;
        memcpy(usr, input, n);
        usr[n] = 0;

        n = (size_t)(at - slash - 1);
        if (n >= pwd_len) n = pwd_len - 1;
        memcpy(pwd, slash + 1, n);
        pwd[n] = 0;
    }
    else
    {
        size_t n = (size_t)(at - input);

        if (n >= usr_len) n = usr_len - 1;
        memcpy(usr, input, n);
        usr[n] = 0;
        pwd[0] = 0;
    }

    strncpy(db, at + 1, db_len - 1);
    db[db_len - 1] = 0;

    return usr[0] != 0 && db[0] != 0;
}

static void close_connection(void)
{
    if (stmt)
    {
        OCI_StatementFree(stmt);
        stmt = NULL;
    }
    if (con)
    {
        OCI_ConnectionFree(con);
        con = NULL;
    }
}

static int open_connection(const char *usr, const char *pwd, const char *db)
{
    OCI_AuthInfo *auth;
    char real_pwd[SIZE_PWD];

    strncpy(real_pwd, pwd, sizeof(real_pwd) - 1);
    real_pwd[sizeof(real_pwd) - 1] = 0;

    if (!real_pwd[0])
    {
        char prompt[SIZE_USR + 32];

        snprintf(prompt, sizeof(prompt), "Enter password for %s: ", usr);
        read_password(prompt, real_pwd, sizeof(real_pwd));
    }

    close_connection();

    auth = OCI_AuthInfoCreate(env);
    if (!auth)
    {
        return 0;
    }

    OCI_AuthInfoSetCredentials(auth, usr, real_pwd);

    con = OCI_ConnectionCreate(auth, db);
    OCI_AuthInfoFree(auth);

    if (!con)
    {
        return 0;
    }

    stmt = OCI_StatementCreate(con);

    if (opt_serveroutput)
    {
        OCI_ConnectionEnableServerOutput(con, 1000000, 100, 32767);
    }

    printf("Connected to %s as %s\n", db, usr);

    return 1;
}

/* -------------------------------------------------------------------------- */
/* server output                                                               */
/* -------------------------------------------------------------------------- */

static void drain_server_output(void)
{
    const char *p;

    if (!con || !opt_serveroutput)
    {
        return;
    }

    while ((p = OCI_ConnectionGetServerOutput(con)) != NULL)
    {
        printf("%s\n", p);
    }
}

/* -------------------------------------------------------------------------- */
/* result printing                                                             */
/* -------------------------------------------------------------------------- */

static int column_width(OCI_Column *col, int namelen)
{
    OCI_SqlType type = OCI_ColumnGetType(col);
    int size = (int)OCI_ColumnGetSize(col);
    int w;

    switch (type)
    {
        case OCI_CDT_TEXT:
            w = size > 0 ? size : 32;
            if (w > MAX_COLW) w = MAX_COLW;
            break;
        case OCI_CDT_NUMERIC:
        {
            int prec = OCI_ColumnGetPrecision(col);
            int scale = OCI_ColumnGetScale(col);

            w = prec > 0 ? prec + (scale > 0 ? scale + 1 : 0) + 2 : 12;
            if (w > 40) w = 40;
            break;
        }
        case OCI_CDT_DATETIME:
            w = 20;
            break;
        case OCI_CDT_TIMESTAMP:
            w = 30;
            break;
        case OCI_CDT_BOOLEAN:
            w = 5;
            break;
        case OCI_CDT_RAW:
            w = size > 0 ? size * 2 : 24;
            if (w > MAX_COLW) w = MAX_COLW;
            break;
        case OCI_CDT_LOB:
        case OCI_CDT_LONG:
            w = 64;
            break;
        default:
            w = 24;
            break;
    }

    if (w < namelen) w = namelen;

    return w;
}

static void print_separator(const int *widths, int ncols)
{
    int i, j;

    for (i = 0; i < ncols; i++)
    {
        if (i > 0) putchar(' ');
        for (j = 0; j < widths[i]; j++) putchar('-');
    }
    putchar('\n');
}

static void print_header(OCI_Resultset *rs, const int *widths, int ncols)
{
    int i;

    for (i = 0; i < ncols; i++)
    {
        const char *name = OCI_ColumnGetName(OCI_ResultsetGetColumn(rs, (OCI_UInt32)i));

        if (i > 0) putchar(' ');
        printf("%-*s", widths[i], name ? name : "");
    }
    putchar('\n');
    print_separator(widths, ncols);
}

static OCI_UInt64 print_resultset(OCI_Resultset *rs)
{
    int widths[MAX_COLS];
    int ncols = (int)OCI_ResultsetGetColumnCount(rs);
    OCI_UInt64 rows = 0;
    int i;

    if (ncols <= 0)
    {
        return 0;
    }
    if (ncols > MAX_COLS)
    {
        ncols = MAX_COLS;
    }

    for (i = 0; i < ncols; i++)
    {
        OCI_Column *col = OCI_ResultsetGetColumn(rs, (OCI_UInt32)i);
        const char *name = OCI_ColumnGetName(col);

        widths[i] = column_width(col, name ? (int)strlen(name) : 0);
    }

    print_header(rs, widths, ncols);

    while (OCI_ResultsetFetchNext(rs))
    {
        if (opt_pagesize > 0 && rows > 0 && (rows % (OCI_UInt64)opt_pagesize) == 0)
        {
            putchar('\n');
            print_header(rs, widths, ncols);
        }

        for (i = 0; i < ncols; i++)
        {
            OCI_Column *col = OCI_ResultsetGetColumn(rs, (OCI_UInt32)i);
            const char *val = OCI_ResultsetGetString(rs, (OCI_UInt32)i);
            char buf[MAX_COLW + 1];
            int numeric = OCI_ColumnGetType(col) == OCI_CDT_NUMERIC;

            if (!val) val = "";

            strncpy(buf, val, (size_t)widths[i]);
            buf[widths[i]] = 0;

            if (i > 0) putchar(' ');
            if (numeric)
            {
                printf("%*s", widths[i], buf);
            }
            else
            {
                printf("%-*s", widths[i], buf);
            }
        }
        putchar('\n');
        rows++;
    }

    return rows;
}

/* -------------------------------------------------------------------------- */
/* describe                                                                    */
/* -------------------------------------------------------------------------- */

static void describe_object(const char *name)
{
    OCI_TypeInfo *obj = NULL;
    int kinds[] = { OCI_TIF_TABLE, OCI_TIF_VIEW, OCI_TIF_TYPE };
    size_t k;
    OCI_UInt32 i, n;

    if (!con)
    {
        printf("Not connected.\n");
        return;
    }

    /* probing fires errors server-side; keep them silent until we know all kinds failed */
    suppress_errors = 1;
    for (k = 0; k < sizeof(kinds) / sizeof(kinds[0]) && !obj; k++)
    {
        obj = OCI_TypeInfoGet(con, name, (OCI_TypeInfoType)kinds[k]);
    }
    suppress_errors = 0;

    if (!obj)
    {
        printf("Object %s not found.\n", name);
        return;
    }

    printf("Name                           Type                 Size  Prec.  Scale  Null?\n");
    printf("------------------------------------------------------------------------------\n");

    n = OCI_TypeInfoGetColumnCount(obj);

    for (i = 0; i < n; i++)
    {
        OCI_Column *col = OCI_TypeInfoGetColumn(obj, i);

        printf("%-30s %-20s %-5u %-6d %-6d %s\n",
               OCI_ColumnGetName(col),
               OCI_ColumnGetSqlType(col),
               OCI_ColumnGetSize(col),
               OCI_ColumnGetPrecision(col),
               OCI_ColumnGetScale(col),
               OCI_ColumnGetNullable(col) ? "Y" : "N");
    }
}

/* -------------------------------------------------------------------------- */
/* statement execution                                                         */
/* -------------------------------------------------------------------------- */

static void execute_sql(char *sql)
{
    OCI_StatementType type;
    OCI_Resultset *rs;

    if (!con)
    {
        printf("Not connected.\n");
        return;
    }

    if (!OCI_StatementExecute(stmt, sql))
    {
        /* error already reported by the error handler */
        return;
    }

    type = OCI_StatementGetType(stmt);
    rs   = OCI_StatementGetResultset(stmt);

    if (rs && type == OCI_CST_SELECT)
    {
        OCI_UInt64 rows = print_resultset(rs);

        if (opt_feedback)
        {
            printf("\n%llu row(s) selected.\n", (unsigned long long)rows);
        }
    }
    else if (opt_feedback)
    {
        OCI_UInt64 affected = OCI_StatementGetAffectedRows(stmt);

        switch (type)
        {
            case OCI_CST_INSERT:
            case OCI_CST_UPDATE:
            case OCI_CST_DELETE:
                printf("%llu row(s) affected.\n", (unsigned long long)affected);
                break;
            case OCI_CST_BEGIN:
            case OCI_CST_DECLARE:
            case OCI_CST_CALL:
                printf("PL/SQL procedure successfully completed.\n");
                break;
            default:
                printf("Done.\n");
                break;
        }
    }

    drain_server_output();
}

/* -------------------------------------------------------------------------- */
/* meta commands                                                               */
/* -------------------------------------------------------------------------- */

static void print_help(void)
{
    printf(
        "sqlshell - minimal SQL*Plus-like console\n"
        "\n"
        "  help                          this help\n"
        "  exit | quit                   leave the shell\n"
        "  connect user[/pwd]@db         connect\n"
        "  desc[ribe] <object>           describe a table, view or type\n"
        "  set linesize <n>              output line width (currently %d)\n"
        "  set pagesize <n>              rows per page, 0 = no paging (currently %d)\n"
        "  set feedback on|off           row feedback (currently %s)\n"
        "  set serveroutput on|off       dbms_output capture (currently %s)\n"
        "  @<file> | start <file>        execute a script file\n"
        "\n"
        "  SQL statements end with ';'. PL/SQL blocks end with '/' alone on a line.\n",
        opt_linesize, opt_pagesize,
        opt_feedback ? "on" : "off", opt_serveroutput ? "on" : "off");
}

static void cmd_set(char *args)
{
    char what[64] = "";
    char value[64] = "";

    sscanf(args, "%63s %63s", what, value);

    for (char *p = what; *p; p++)  *p = (char)tolower((unsigned char)*p);
    for (char *p = value; *p; p++) *p = (char)tolower((unsigned char)*p);

    if (!strcmp(what, "linesize") && atoi(value) >= 40)
    {
        opt_linesize = atoi(value);
    }
    else if (!strcmp(what, "pagesize") && atoi(value) >= 0)
    {
        opt_pagesize = atoi(value);
    }
    else if (!strcmp(what, "feedback"))
    {
        opt_feedback = !strcmp(value, "on");
    }
    else if (!strcmp(what, "serveroutput"))
    {
        opt_serveroutput = !strcmp(value, "on");

        if (con)
        {
            if (opt_serveroutput)
            {
                OCI_ConnectionEnableServerOutput(con, 1000000, 100, 32767);
            }
            else
            {
                OCI_ConnectionDisableServerOutput(con);
            }
        }
    }
    else
    {
        printf("Unknown or invalid SET command. Try: linesize, pagesize, feedback, serveroutput.\n");
        return;
    }

    printf("%s set to %s.\n", what, value);
}

/* returns 1 if the line was a meta command and was handled */
static int handle_meta_command(char *line, const char *sql_buffer)
{
    char *cmd;
    char *args;
    char lower[SIZE_LINE];

    /* meta commands only start a fresh input */
    if (sql_buffer[0])
    {
        return 0;
    }

    cmd = trim(line);

    if (!cmd[0])
    {
        return 1; /* ignore empty lines between statements */
    }

    strncpy(lower, cmd, sizeof(lower) - 1);
    lower[sizeof(lower) - 1] = 0;
    for (char *p = lower; *p; p++) *p = (char)tolower((unsigned char)*p);

    args = lower;
    while (*args && !isspace((unsigned char)*args)) args++;
    while (isspace((unsigned char)*args)) args++;

    if (!strcmp(lower, "exit") || !strcmp(lower, "quit"))
    {
        return -1;
    }
    if (!strcmp(lower, "help") || !strcmp(lower, "?"))
    {
        print_help();
        return 1;
    }
    if (starts_with_ci(lower, "connect ") || starts_with_ci(lower, "conn "))
    {
        char usr[SIZE_USR] = "", pwd[SIZE_PWD] = "", db[SIZE_DB] = "";
        char *spec = trim(cmd + (starts_with_ci(lower, "connect ") ? 8 : 5));

        if (parse_connect_string(spec, usr, sizeof(usr), pwd, sizeof(pwd), db, sizeof(db)))
        {
            open_connection(usr, pwd, db);
        }
        else
        {
            printf("Usage: connect user[/password]@connect_string\n");
        }
        return 1;
    }
    if (starts_with_ci(lower, "desc ") || starts_with_ci(lower, "describe "))
    {
        char *obj = trim(cmd + (starts_with_ci(lower, "describe ") ? 9 : 5));

        if (obj[0])
        {
            describe_object(obj);
        }
        else
        {
            printf("Usage: describe <object>\n");
        }
        return 1;
    }
    if (starts_with_ci(lower, "set "))
    {
        cmd_set(trim(cmd + 4));
        return 1;
    }
    if (lower[0] == '@' || starts_with_ci(lower, "start "))
    {
        /* handled by the caller, which owns the input loop */
        return 0;
    }

    return 0;
}

/* -------------------------------------------------------------------------- */
/* input loop                                                                  */
/* -------------------------------------------------------------------------- */

/* process input lines from a stream; returns 0 to exit the shell */
static int process_stream(FILE *in, int echo_prompt)
{
    static char sql[SIZE_SQL];
    static char line[SIZE_LINE];
    int rc = 1;

    sql[0] = 0;

    for (;;)
    {
        if (echo_prompt)
        {
            fputs(sql[0] ? "   > " : "SQL> ", stdout);
            fflush(stdout);
        }

        if (!fgets(line, sizeof(line), in))
        {
            /* EOF: run pending input if any, then stop */
            if (sql[0])
            {
                char *s = trim(sql);
                if (*s) execute_sql(s);
                sql[0] = 0;
            }
            break;
        }

        {
            char *t = trim(line);

            /* '/' alone on a line terminates and executes a buffer */
            if (!strcmp(t, "/"))
            {
                char *s = trim(sql);
                if (*s)
                {
                    execute_sql(s);
                }
                sql[0] = 0;
                continue;
            }

            /* meta commands (only on fresh input) */
            {
                int meta = handle_meta_command(line, sql);

                if (meta == -1)
                {
                    rc = 0;
                    break;
                }
                if (meta == 1)
                {
                    continue;
                }
            }

            /* script execution command needs the raw line */
            {
                char lower[SIZE_LINE];
                char *m = trim(line);

                strncpy(lower, m, sizeof(lower) - 1);
                lower[sizeof(lower) - 1] = 0;
                for (char *p = lower; *p; p++) *p = (char)tolower((unsigned char)*p);

                if (!sql[0] && (lower[0] == '@' || starts_with_ci(lower, "start ")))
                {
                    const char *file = m + (lower[0] == '@' ? 1 : 6);
                    char fname[SIZE_DB];

                    strncpy(fname, file, sizeof(fname) - 1);
                    fname[sizeof(fname) - 1] = 0;
                    {
                        char *f = trim(fname);
                        FILE *script = fopen(f, "r");

                        if (!script)
                        {
                            printf("Cannot open script file: %s\n", f);
                        }
                        else
                        {
                            if (!process_stream(script, 0))
                            {
                                fclose(script);
                                rc = 0;
                                break;
                            }
                            fclose(script);
                        }
                    }
                    continue;
                }
            }

            /* accumulate */
            if (strlen(sql) + strlen(line) + 2 < sizeof(sql))
            {
                strcat(sql, line);
            }
            else
            {
                printf("Input too long, buffer cleared.\n");
                sql[0] = 0;
                continue;
            }

            /* sql terminator: ';' at the end of the line (non plsql input) */
            {
                size_t len = strlen(sql);

                while (len > 0 && (sql[len - 1] == '\n' || sql[len - 1] == '\r' || sql[len - 1] == ' ' || sql[len - 1] == '\t'))
                {
                    len--;
                }

                if (len > 0 && sql[len - 1] == ';' && !is_plsql_unit(sql))
                {
                    sql[len - 1] = 0;
                    {
                        char *s = trim(sql);
                        if (*s) execute_sql(s);
                    }
                    sql[0] = 0;
                }
                else if (len > 0 && sql[len - 1] == ';' && is_plsql_unit(sql))
                {
                    /* plsql blocks typed on one single line can end with ';' too */
                    int lines = 0;
                    const char *p;

                    for (p = sql; *p; p++)
                    {
                        if (*p == '\n') lines++;
                    }

                    if (lines <= 1)
                    {
                        sql[len] = 0;
                        {
                            char *s = trim(sql);
                            if (*s) execute_sql(s);
                        }
                        sql[0] = 0;
                    }
                }
            }
        }
    }

    return rc;
}

/* -------------------------------------------------------------------------- */
/* main                                                                        */
/* -------------------------------------------------------------------------- */

static void usage(const char *prog)
{
    printf(
        "sqlshell - minimal SQL*Plus-like console (OCILIB)\n"
        "\n"
        "Usage: %s [user[/password]@connect_string]\n"
        "\n"
        "Examples:\n"
        "  %s scott/tiger@//localhost:1522/freepdb1\n"
        "  %s scott@//localhost:1522/freepdb1   (prompts for password)\n"
        "\n"
        "Type 'help' once connected.\n",
        prog, prog, prog);
}

int main(int argc, char *argv[])
{
    char usr[SIZE_USR] = "";
    char pwd[SIZE_PWD] = "";
    char db[SIZE_DB]   = "";

    if (argc > 1 && (!strcmp(argv[1], "-h") || !strcmp(argv[1], "--help") || !strcmp(argv[1], "-?")))
    {
        usage(argv[0]);
        return EXIT_SUCCESS;
    }

    env = OCI_EnvironmentCreate(err_handler, NULL, NULL, OCI_ENV_DEFAULT);
    if (!env)
    {
        fprintf(stderr, "Cannot initialize OCILIB environment.\n");
        return EXIT_FAILURE;
    }

    if (argc > 1)
    {
        if (!parse_connect_string(argv[1], usr, sizeof(usr), pwd, sizeof(pwd), db, sizeof(db)))
        {
            fprintf(stderr, "Invalid connect string. Expected user[/password]@connect_string\n");
            usage(argv[0]);
            OCI_EnvironmentFree(env);
            return EXIT_FAILURE;
        }
    }
    else
    {
        char input[SIZE_DB + SIZE_USR + SIZE_PWD];

        printf("Enter connect string (user[/password]@connect_string): ");
        fflush(stdout);

        if (!fgets(input, sizeof(input), stdin) ||
            !parse_connect_string(trim(input), usr, sizeof(usr), pwd, sizeof(pwd), db, sizeof(db)))
        {
            fprintf(stderr, "Invalid connect string.\n");
            OCI_EnvironmentFree(env);
            return EXIT_FAILURE;
        }
    }

    if (!open_connection(usr, pwd, db))
    {
        fprintf(stderr, "Connection failed.\n");
        OCI_EnvironmentFree(env);
        return EXIT_FAILURE;
    }

    opt_interactive = os_isatty(stdin);
    process_stream(stdin, opt_interactive);

    close_connection();
    OCI_EnvironmentFree(env);

    return EXIT_SUCCESS;
}
