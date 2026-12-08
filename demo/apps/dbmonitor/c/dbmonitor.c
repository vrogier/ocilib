/*
 * dbmonitor - live database monitoring console (OCILIB C API)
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
 * Notes:
 *   the environment is created in threaded + events mode: notification
 *   callbacks fire on Oracle client threads while the main thread refreshes
 *   the dashboard. Console output is serialized with a lock.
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
#include <time.h>

#ifdef _WIN32
  #include <conio.h>
  #include <windows.h>
  #define os_sleep_ms(ms) Sleep(ms)
  static CRITICAL_SECTION print_lock;
  #define lock_init()    InitializeCriticalSection(&print_lock)
  #define lock_acquire() EnterCriticalSection(&print_lock)
  #define lock_release() LeaveCriticalSection(&print_lock)
#else
  #include <unistd.h>
  #include <termios.h>
  #include <pthread.h>
  #define os_sleep_ms(ms) usleep((ms) * 1000)
  static pthread_mutex_t print_lock = PTHREAD_MUTEX_INITIALIZER;
  #define lock_init()    ((void)0)
  #define lock_acquire() pthread_mutex_lock(&print_lock)
  #define lock_release() pthread_mutex_unlock(&print_lock)
#endif

#define MAX_NOTIFY_TABLES 32

/* -------------------------------------------------------------------------- */
/* shared state                                                                */
/* -------------------------------------------------------------------------- */

static OCI_Environment *env = NULL;
static OCI_Pool *pool = NULL;

/* -------------------------------------------------------------------------- */
/* error handler - serialized console output                                   */
/* -------------------------------------------------------------------------- */

static void err_handler(void *ctx, OCI_Error *err)
{
    (void)ctx;

    lock_acquire();
    fprintf(stderr, "\n%s\n", OCI_ErrorGetString(err));
    lock_release();
}

/* -------------------------------------------------------------------------- */
/* notification handler - runs on Oracle client threads                        */
/* -------------------------------------------------------------------------- */

static void event_handler(void *ctx, OCI_Event *event)
{
    const char *obj     = OCI_EventGetObject(event);
    const char *rowid   = OCI_EventGetRowid(event);
    const char *op      = "unknown";
    time_t now          = time(NULL);
    struct tm *tm_now   = localtime(&now);
    char timebuf[32];

    (void)ctx;

    switch (OCI_EventGetOperation(event))
    {
        case OCI_ONT_INSERT: op = "INSERT"; break;
        case OCI_ONT_UPDATE: op = "UPDATE"; break;
        case OCI_ONT_DELETE: op = "DELETE"; break;
        case OCI_ONT_ALTER:  op = "ALTER";  break;
        case OCI_ONT_DROP:   op = "DROP";   break;
        default: break;
    }

    strftime(timebuf, sizeof(timebuf), "%H:%M:%S", tm_now);

    lock_acquire();
    printf("[%s] event: %-6s %s %s\n", timebuf, op, obj ? obj : "?", rowid ? rowid : "");
    fflush(stdout);
    lock_release();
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

/* -------------------------------------------------------------------------- */
/* dashboard                                                                   */
/* -------------------------------------------------------------------------- */

/* run a query and print it as key/value rows; returns row count, -1 on error */
static int print_query(OCI_Connection *con, const char *sql, const char *title)
{
    OCI_Statement *st = OCI_StatementCreate(con);
    OCI_Resultset *rs;
    int rows = 0;

    if (!st)
    {
        return -1;
    }

    printf("-- %s\n", title);

    if (!OCI_StatementExecute(st, sql))
    {
        /* error already reported; degrade gracefully */
        printf("   (unavailable - insufficient privileges?)\n");
        OCI_StatementFree(st);
        return -1;
    }

    rs = OCI_StatementGetResultset(st);

    while (rs && OCI_ResultsetFetchNext(rs))
    {
        OCI_UInt32 i, n = OCI_ResultsetGetColumnCount(rs);

        printf("   ");
        for (i = 0; i < n; i++)
        {
            const char *v = OCI_ResultsetGetString(rs, i);

            printf("%s%-16s", i ? " | " : "", v ? v : "-");
        }
        printf("\n");
        rows++;
    }

    if (!rows)
    {
        printf("   (no rows)\n");
    }

    OCI_StatementFree(st);

    return rows;
}

static void clear_screen(void)
{
#ifdef _WIN32
    system("cls");
#else
    printf("\033[2J\033[H");
#endif
}

static void refresh_dashboard(const char *usr, const char *db, int notify_count)
{
    OCI_Connection *con = OCI_PoolGetConnection(pool, NULL, NULL);
    time_t now = time(NULL);
    struct tm *tm_now = localtime(&now);
    char timebuf[32];

    if (!con)
    {
        return;
    }

    strftime(timebuf, sizeof(timebuf), "%Y-%m-%d %H:%M:%S", tm_now);

    lock_acquire();

    clear_screen();

    printf("dbmonitor - %s@%s - %s\n", usr, db, timebuf);
    printf("==============================================================\n");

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

    printf("-- connection pool\n");
    printf("   opened: %u  busy: %u  (min %u, max %u)\n",
           OCI_PoolGetOpenedCount(pool),
           OCI_PoolGetBusyCount(pool),
           OCI_PoolGetMin(pool),
           OCI_PoolGetMax(pool));

    if (notify_count > 0)
    {
        printf("-- change notification\n");
        printf("   watching %d table(s) - events print below as they arrive\n", notify_count);
    }

    printf("\n(Ctrl-C to quit)\n");
    fflush(stdout);

    lock_release();

    OCI_ConnectionFree(con);
}

/* -------------------------------------------------------------------------- */
/* main                                                                        */
/* -------------------------------------------------------------------------- */

static void usage(const char *prog)
{
    printf(
        "dbmonitor - live database monitoring console (OCILIB)\n"
        "\n"
        "Usage: %s user[/pwd]@db [--interval seconds] [--notify table ...]\n"
        "\n"
        "Examples:\n"
        "  %s usr/pwd@//localhost:1522/freepdb1\n"
        "  %s usr/pwd@//localhost:1522/freepdb1 --interval 5 --notify xfer_test\n"
        "\n"
        "Runs until Ctrl-C. v$session panel requires SELECT privilege on v$session.\n",
        prog, prog, prog);
}

int main(int argc, char *argv[])
{
    char usr[128] = "", pwd[128] = "", db[512] = "";
    int interval = 5;
    const char *notify_tables[MAX_NOTIFY_TABLES];
    int notify_count = 0;
    int i;
    OCI_AuthInfo *auth;
    int rc = EXIT_FAILURE;

    if (argc < 2)
    {
        usage(argv[0]);
        return EXIT_FAILURE;
    }

    if (!parse_connect_string(argv[1], usr, sizeof(usr), pwd, sizeof(pwd), db, sizeof(db)))
    {
        fprintf(stderr, "Invalid connect string. Expected user[/password]@connect_string\n");
        usage(argv[0]);
        return EXIT_FAILURE;
    }

    for (i = 2; i < argc; i++)
    {
        if (!strcmp(argv[i], "--interval") && i + 1 < argc)
        {
            interval = atoi(argv[++i]);
            if (interval < 1) interval = 1;
        }
        else if (!strcmp(argv[i], "--notify"))
        {
            while (i + 1 < argc && argv[i + 1][0] != '-' && notify_count < MAX_NOTIFY_TABLES)
            {
                notify_tables[notify_count++] = argv[++i];
            }
        }
        else
        {
            fprintf(stderr, "Unknown option: %s\n", argv[i]);
            usage(argv[0]);
            return EXIT_FAILURE;
        }
    }

    lock_init();

    /* threaded + events mode: notification callbacks fire on client threads */
    env = OCI_EnvironmentCreate(err_handler, NULL, NULL, OCI_ENV_THREADED | OCI_ENV_EVENTS);
    if (!env)
    {
        fprintf(stderr, "Cannot initialize OCILIB environment.\n");
        return EXIT_FAILURE;
    }

    if (!pwd[0])
    {
        char prompt[300];

        snprintf(prompt, sizeof(prompt), "Enter password for %s: ", usr);
        read_password(prompt, pwd, sizeof(pwd));
    }

    auth = OCI_AuthInfoCreate(env);
    if (!auth)
    {
        goto cleanup;
    }

    OCI_AuthInfoSetCredentials(auth, usr, pwd);

    /* connection pool: dashboard connections and the notification
       registration connection are all served from the pool */
    pool = OCI_PoolCreate(auth, db, OCI_POOL_CONNECTION, 2, 8, 1);
    OCI_AuthInfoFree(auth);

    if (!pool)
    {
        fprintf(stderr, "Cannot create connection pool.\n");
        goto cleanup;
    }

    /* ---- optional change notification registration ---- */

    if (notify_count > 0)
    {
        OCI_Connection *con = OCI_PoolGetConnection(pool, NULL, NULL);
        OCI_Statement *st;
        OCI_Subscription *sub;
        static char subname[64];

        snprintf(subname, sizeof(subname), "dbmonitor-%u", (unsigned)time(NULL));

        OCI_EnvironmentSetSubscriptionPort(env, 0);

        sub = OCI_SubscriptionCreate(con, subname, OCI_CNT_ALL, event_handler, NULL, OCI_SRM_DEFAULT, 0);

        if (!sub)
        {
            fprintf(stderr, "Cannot register subscription (missing CHANGE NOTIFICATION privilege?).\n");
            OCI_ConnectionFree(con);
            goto cleanup;
        }

        st = OCI_StatementCreate(con);

        for (i = 0; i < notify_count; i++)
        {
            char sql[300];

            snprintf(sql, sizeof(sql), "select * from %s", notify_tables[i]);

            if (OCI_StatementPrepare(st, sql))
            {
                if (OCI_SubscriptionAddStatement(sub, st))
                {
                    printf("Watching table %s\n", notify_tables[i]);
                }
            }
            }

        /* keep the registration connection for the lifetime of the program:
           the subscription dies with its connection */
        (void)st;
        (void)con;
    }

    printf("Starting monitor - refresh every %ds\n", interval);
    os_sleep_ms(1000);

    for (;;)
    {
        refresh_dashboard(usr, db, notify_count);
        os_sleep_ms((unsigned)interval * 1000);
    }

cleanup:

    if (pool) OCI_PoolFree(pool);
    OCI_EnvironmentFree(env);

    return rc;
}
