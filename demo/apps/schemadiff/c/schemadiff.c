/*
 * schemadiff - schema compare tool (OCILIB C API)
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
 * Output: unified diff-style report on stdout or in --report file.
 * Exit code: 0 = schemas identical, 1 = differences found, 2 = error.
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
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#ifdef _WIN32
  #include <conio.h>
#else
  #include <unistd.h>
  #include <termios.h>
#endif

#define MAX_NAME   256
#define MAX_OBJECTS 8192

/* -------------------------------------------------------------------------- */
/* error handling                                                              */
/* -------------------------------------------------------------------------- */

static int suppress_errors = 0;

static void err_handler(void *ctx, OCI_Error *err)
{
    (void)ctx;

    if (!suppress_errors)
    {
        fprintf(stderr, "%s\n", OCI_ErrorGetString(err));
    }
}

/* -------------------------------------------------------------------------- */
/* report output                                                               */
/* -------------------------------------------------------------------------- */

static FILE *report_out = NULL;

static void report(const char *fmt, ...)
{
    va_list args;

    va_start(args, fmt);
    vfprintf(report_out ? report_out : stdout, fmt, args);
    va_end(args);
}

/* -------------------------------------------------------------------------- */
/* helpers                                                                     */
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

static int parse_connect_string(const char *input, char *usr, size_t usr_len,
                                char *pwd, size_t pwd_len, char *db, size_t db_len)
{
    const char *at    = strchr(input, '@');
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

static OCI_Connection *connect_db(OCI_Environment *env, const char *usr, const char *pwd, const char *db)
{
    OCI_AuthInfo *auth;
    OCI_Connection *con;
    char real_pwd[256];

    strncpy(real_pwd, pwd, sizeof(real_pwd) - 1);
    real_pwd[sizeof(real_pwd) - 1] = 0;

    if (!real_pwd[0])
    {
        char prompt[300];

        snprintf(prompt, sizeof(prompt), "Enter password for %s@%s: ", usr, db);
        read_password(prompt, real_pwd, sizeof(real_pwd));
    }

    auth = OCI_AuthInfoCreate(env);
    if (!auth)
    {
        return NULL;
    }

    OCI_AuthInfoSetCredentials(auth, usr, real_pwd);

    con = OCI_ConnectionCreate(auth, db);
    OCI_AuthInfoFree(auth);

    return con;
}

/* -------------------------------------------------------------------------- */
/* object enumeration                                                          */
/* -------------------------------------------------------------------------- */

typedef struct
{
    char name[MAX_NAME];
} object_name;

/* fetch object names of the given types, uppercased, sorted */
static int fetch_objects(OCI_Connection *con, const char *types_csv,
                         object_name *out, int max)
{
    char sql[2048];
    OCI_Statement *st;
    OCI_Resultset *rs;
    int n = 0;

    snprintf(sql, sizeof(sql),
             "select object_name from user_objects where object_type in (%s) order by object_name",
             types_csv);

    st = OCI_StatementCreate(con);
    if (!st)
    {
        return 0;
    }

    if (!OCI_StatementExecute(st, sql))
    {
        OCI_StatementFree(st);
        return 0;
    }

    rs = OCI_StatementGetResultset(st);

    while (n < max && OCI_ResultsetFetchNext(rs))
    {
        const char *s = OCI_ResultsetGetString(rs, 0);

        if (s)
        {
            strncpy(out[n].name, s, MAX_NAME - 1);
            out[n].name[MAX_NAME - 1] = 0;
            n++;
        }
    }

    OCI_StatementFree(st);

    return n;
}

/* case-insensitive name search in a sorted-agnostic list */
static int find_object(object_name *list, int count, const char *name)
{
    int i;

    for (i = 0; i < count; i++)
    {
        const char *a = list[i].name;
        const char *b = name;

        while (*a && *b && toupper((unsigned char)*a) == toupper((unsigned char)*b))
        {
            a++;
            b++;
        }

        if (!*a && !*b)
        {
            return 1;
        }
    }

    return 0;
}

/* -------------------------------------------------------------------------- */
/* table comparison                                                            */
/* -------------------------------------------------------------------------- */

static int compare_table(OCI_Connection *con1, OCI_Connection *con2, const char *table)
{
    OCI_TypeInfo *t1;
    OCI_TypeInfo *t2;
    int diffs = 0;
    OCI_UInt32 n1, n2, i;

    suppress_errors = 1;
    t1 = OCI_TypeInfoGet(con1, table, OCI_TIF_TABLE);
    t2 = OCI_TypeInfoGet(con2, table, OCI_TIF_TABLE);
    suppress_errors = 0;

    if (!t1 || !t2)
    {
        return 0;
    }

    n1 = OCI_TypeInfoGetColumnCount(t1);
    n2 = OCI_TypeInfoGetColumnCount(t2);

    /* columns present or different in t1 */
    for (i = 0; i < n1; i++)
    {
        OCI_Column *c1 = OCI_TypeInfoGetColumn(t1, i);
        const char *name = OCI_ColumnGetName(c1);
        OCI_Column *c2;

        /* probing for a column that may not exist fires the error handler
           (no silent probe API) - suppress it locally */
        suppress_errors = 1;
        c2 = OCI_TypeInfoGetColumnByName(t2, name);
        suppress_errors = 0;

        if (!c2)
        {
            report("  table %s: column %s only in LEFT\n", table, name);
            diffs++;
            continue;
        }

        {
            const char *ty1 = OCI_ColumnGetSqlType(c1);
            const char *ty2 = OCI_ColumnGetSqlType(c2);

            if (strcmp(ty1 ? ty1 : "", ty2 ? ty2 : ""))
            {
                report("  table %s: column %s type %s <> %s\n", table, name, ty1, ty2);
                diffs++;
            }
            else
            {
                if (OCI_ColumnGetSize(c1) != OCI_ColumnGetSize(c2))
                {
                    report("  table %s: column %s size %u <> %u\n",
                           table, name, OCI_ColumnGetSize(c1), OCI_ColumnGetSize(c2));
                    diffs++;
                }
                if (OCI_ColumnGetPrecision(c1) != OCI_ColumnGetPrecision(c2))
                {
                    report("  table %s: column %s precision %d <> %d\n",
                           table, name, OCI_ColumnGetPrecision(c1), OCI_ColumnGetPrecision(c2));
                    diffs++;
                }
                if (OCI_ColumnGetScale(c1) != OCI_ColumnGetScale(c2))
                {
                    report("  table %s: column %s scale %d <> %d\n",
                           table, name, OCI_ColumnGetScale(c1), OCI_ColumnGetScale(c2));
                    diffs++;
                }
                if (OCI_ColumnGetNullable(c1) != OCI_ColumnGetNullable(c2))
                {
                    report("  table %s: column %s nullable %s <> %s\n",
                           table, name,
                           OCI_ColumnGetNullable(c1) ? "Y" : "N",
                           OCI_ColumnGetNullable(c2) ? "Y" : "N");
                    diffs++;
                }
            }
        }
    }

    /* columns only in t2 */
    for (i = 0; i < n2; i++)
    {
        OCI_Column *c2 = OCI_TypeInfoGetColumn(t2, i);
        const char *name = OCI_ColumnGetName(c2);

        int present;

        suppress_errors = 1;
        present = OCI_TypeInfoGetColumnByName(t1, name) != NULL;
        suppress_errors = 0;

        if (!present)
        {
            report("  table %s: column %s only in RIGHT\n", table, name);
            diffs++;
        }
    }

    return diffs;
}

/* -------------------------------------------------------------------------- */
/* main                                                                        */
/* -------------------------------------------------------------------------- */

static void usage(const char *prog)
{
    printf(
        "schemadiff - schema compare tool (OCILIB)\n"
        "\n"
        "Usage: %s user1[/pwd1]@db1 user2[/pwd2]@db2 [--report out.txt]\n"
        "\n"
        "Example:\n"
        "  %s usr/pwd@//localhost:1522/freepdb1 usr/pwd@//localhost:1522/freepdb1\n"
        "\n"
        "Exit code: 0 = identical, 1 = differences, 2 = error\n",
        prog, prog);
}

int main(int argc, char *argv[])
{
    char usr1[128] = "", pwd1[128] = "", db1[512] = "";
    char usr2[128] = "", pwd2[128] = "", db2[512] = "";
    const char *report_file = NULL;
    int i;
    OCI_Environment *env;
    OCI_Connection *con1, *con2;
    int diffs = 0;
    int rc = 2;

    static object_name left_objects[MAX_OBJECTS];
    static object_name right_objects[MAX_OBJECTS];

    if (argc < 3)
    {
        usage(argv[0]);
        return 2;
    }

    if (!parse_connect_string(argv[1], usr1, sizeof(usr1), pwd1, sizeof(pwd1), db1, sizeof(db1)) ||
        !parse_connect_string(argv[2], usr2, sizeof(usr2), pwd2, sizeof(pwd2), db2, sizeof(db2)))
    {
        fprintf(stderr, "Invalid connect string(s). Expected user[/password]@connect_string\n");
        usage(argv[0]);
        return 2;
    }

    for (i = 3; i < argc; i++)
    {
        if (!strcmp(argv[i], "--report") && i + 1 < argc)
        {
            report_file = argv[++i];
        }
        else
        {
            fprintf(stderr, "Unknown option: %s\n", argv[i]);
            return 2;
        }
    }

    if (report_file)
    {
        report_out = fopen(report_file, "w");
        if (!report_out)
        {
            fprintf(stderr, "Cannot open report file: %s\n", report_file);
            return 2;
        }
    }

    env = OCI_EnvironmentCreate(err_handler, NULL, NULL, OCI_ENV_DEFAULT);
    if (!env)
    {
        fprintf(stderr, "Cannot initialize OCILIB environment.\n");
        return 2;
    }

    con1 = connect_db(env, usr1, pwd1, db1);
    con2 = connect_db(env, usr2, pwd2, db2);

    if (!con1 || !con2)
    {
        fprintf(stderr, "Connection failed.\n");
        goto cleanup;
    }

    report("schemadiff report\n");
    report("  left : %s@%s\n", usr1, db1);
    report("  right: %s@%s\n\n", usr2, db2);

    /* ---- tables: presence + column detail ---- */
    {
        int nl = fetch_objects(con1, "'TABLE'", left_objects, MAX_OBJECTS);
        int nr = fetch_objects(con2, "'TABLE'", right_objects, MAX_OBJECTS);

        report("== tables ==\n");

        for (i = 0; i < nl; i++)
        {
            if (!find_object(right_objects, nr, left_objects[i].name))
            {
                report("  table %s only in LEFT\n", left_objects[i].name);
                diffs++;
            }
        }

        for (i = 0; i < nr; i++)
        {
            if (!find_object(left_objects, nl, right_objects[i].name))
            {
                report("  table %s only in RIGHT\n", right_objects[i].name);
                diffs++;
            }
        }

        for (i = 0; i < nl; i++)
        {
            if (find_object(right_objects, nr, left_objects[i].name))
            {
                diffs += compare_table(con1, con2, left_objects[i].name);
            }
        }

        if (!diffs)
        {
            report("  (identical)\n");
        }
    }

    /* ---- other objects: presence only ---- */
    {
        static const struct
        {
            const char *label;
            const char *types;
        } kinds[] =
        {
            { "views",      "'VIEW'"           },
            { "indexes",    "'INDEX'"          },
            { "sequences",  "'SEQUENCE'"       },
            { "procedures", "'PROCEDURE'"      },
            { "functions",  "'FUNCTION'"       },
            { "packages",   "'PACKAGE'"        },
            { "triggers",   "'TRIGGER'"        }
        };

        size_t k;

        for (k = 0; k < sizeof(kinds) / sizeof(kinds[0]); k++)
        {
            int nl = fetch_objects(con1, kinds[k].types, left_objects, MAX_OBJECTS);
            int nr = fetch_objects(con2, kinds[k].types, right_objects, MAX_OBJECTS);
            int kind_diffs = 0;

            report("\n== %s ==\n", kinds[k].label);

            for (i = 0; i < nl; i++)
            {
                if (!find_object(right_objects, nr, left_objects[i].name))
                {
                    report("  %s only in LEFT\n", left_objects[i].name);
                    kind_diffs++;
                }
            }

            for (i = 0; i < nr; i++)
            {
                if (!find_object(left_objects, nl, right_objects[i].name))
                {
                    report("  %s only in RIGHT\n", right_objects[i].name);
                    kind_diffs++;
                }
            }

            if (!kind_diffs)
            {
                report("  (identical)\n");
            }

            diffs += kind_diffs;
        }
    }

    report("\n%d difference(s) found.\n", diffs);

    rc = diffs ? 1 : 0;

cleanup:

    if (con1) OCI_ConnectionFree(con1);
    if (con2) OCI_ConnectionFree(con2);
    OCI_EnvironmentFree(env);

    if (report_out)
    {
        fclose(report_out);
        printf("Report written to %s\n", report_file);
    }

    return rc;
}
