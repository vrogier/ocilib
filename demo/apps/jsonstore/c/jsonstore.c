/*
 * jsonstore - document-store CLI over Oracle SODA (OCILIB C API)
 *
 * Usage:
 *   jsonstore user[/pwd]@db create      <collection> [--meta json]
 *   jsonstore user[/pwd]@db drop        <collection>
 *   jsonstore user[/pwd]@db list
 *   jsonstore user[/pwd]@db insert      <collection> <json|@file>...
 *   jsonstore user[/pwd]@db find        <collection> [--filter qbe] [--key k] [--limit n] [--skip n] [--keys-only]
 *   jsonstore user[/pwd]@db get         <collection> <key>
 *   jsonstore user[/pwd]@db replace     <collection> <key> <json|@file>
 *   jsonstore user[/pwd]@db remove      <collection> [--filter qbe] [--key k]
 *   jsonstore user[/pwd]@db count       <collection> [--filter qbe]
 *
 * QBE filters use Oracle's SODA query-by-example syntax, e.g. '{"age":{"$gt":30}}'
 */

#include "ocilib.h"

#ifdef _MSC_VER
  #if defined(OCI_CHARSET_WIDE)
      #pragma comment(lib, "ocilibw.lib")
  #else
      #pragma comment(lib, "ocilib.lib")
  #endif
#endif


#ifdef _WIN32
  #include <conio.h>
#else
  #include <unistd.h>
  #include <termios.h>
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

/* -------------------------------------------------------------------------- */
/* helpers                                                                     */
/* -------------------------------------------------------------------------- */

static int equals_ci(const char* a, const char* b)
{
    while (*a && *b)
    {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b))
        {
            return 0;
        }
        a++; b++;
    }
    return *a == *b;
}

/* document/collection metadata is NULL when absent (e.g. untracked version or
   timestamps) or when its read failed — never pass it unchecked to printf %s */

static const char* str_safe(const char* s)
{
    return s ? s : "(n/a)";
}

static void read_password(const char* prompt, char* buf, size_t size)
{
    size_t len = 0;

    fputs(prompt, stdout);
    fflush(stdout);

#ifdef _WIN32
    int c;

    while ((c = _getch()) != '\r' && c != EOF)
    {
        if ((c == '\b' || c == 127))
        {
            if (len) len--;
        }
        else if (c >= 32 && len + 1 < size)
        {
            buf[len++] = (char)c;
        }
    }
#else
    struct termios oldt, newt;
    tcgetattr(STDIN_FILENO, &oldt);
    newt = oldt;
    newt.c_lflag &= ~(ECHO | ICANON);
    tcsetattr(STDIN_FILENO, TCSANOW, &newt);

    if (fgets(buf, (int)size, stdin))
    {
        len = strlen(buf);
        while (len && (buf[len - 1] == '\n' || buf[len - 1] == '\r')) buf[--len] = 0;
    }

    tcsetattr(STDIN_FILENO, TCSANOW, &oldt);
    len = strlen(buf);
#endif

    buf[len] = 0;
    putchar('\n');
}

/* read json text: literal argument or @file */
static char* read_json_arg(const char* arg)
{
    if (arg[0] != '@')
    {
        return strdup(arg);
    }

    FILE* f = fopen(arg + 1, "rb");
    if (!f)
    {
        fprintf(stderr, "Cannot open file: %s\n", arg + 1);
        return NULL;
    }

    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);

    char* buf = (char*)malloc((size_t)size + 1);
    if (!buf || fread(buf, 1, (size_t)size, f) != (size_t)size)
    {
        fclose(f);
        free(buf);
        fprintf(stderr, "Cannot read file: %s\n", arg + 1);
        return NULL;
    }

    buf[size] = 0;
    fclose(f);
    return buf;
}

/* -------------------------------------------------------------------------- */
/* error handler: report and continue                                          */
/* -------------------------------------------------------------------------- */

static void err_handler(void* ctx, OCI_Error* err)
{
    (void)ctx;
    fprintf(stderr, "%s\n", OCI_ErrorGetString(err));
}

/* -------------------------------------------------------------------------- */
/* main                                                                        */
/* -------------------------------------------------------------------------- */

static void usage(const char* prog)
{
    printf(
        "jsonstore - document-store CLI over Oracle SODA (OCILIB C API)\n"
        "\n"
        "Usage:\n"
        "  %s user[/pwd]@db create  <collection> [--meta json]\n"
        "  %s user[/pwd]@db drop    <collection>\n"
        "  %s user[/pwd]@db list\n"
        "  %s user[/pwd]@db insert  <collection> <json|@file>...\n"
        "  %s user[/pwd]@db find    <collection> [--filter qbe] [--key k] [--limit n] [--skip n] [--keys-only]\n"
        "  %s user[/pwd]@db get     <collection> <key>\n"
        "  %s user[/pwd]@db replace <collection> <key> <json|@file>\n"
        "  %s user[/pwd]@db remove  <collection> [--filter qbe] [--key k]\n"
        "  %s user[/pwd]@db count   <collection> [--filter qbe]\n",
        prog, prog, prog, prog, prog, prog, prog, prog, prog);
}

int main(int argc, char* argv[])
{
    if (argc < 3)
    {
        usage(argv[0]);
        return EXIT_FAILURE;
    }

    /* ---- connect string ---- */

    char user[128] = { 0 }, pwd[128] = { 0 }, db[256] = { 0 };
    const char* at = strchr(argv[1], '@');

    if (!at || at == argv[1])
    {
        fprintf(stderr, "Invalid connect string. Expected user[/password]@connect_string\n");
        return EXIT_FAILURE;
    }

    const char* slash = strchr(argv[1], '/');
    if (slash && slash < at)
    {
        snprintf(user, sizeof(user), "%.*s", (int)(slash - argv[1]), argv[1]);
        snprintf(pwd, sizeof(pwd), "%.*s", (int)(at - slash - 1), slash + 1);
    }
    else
    {
        snprintf(user, sizeof(user), "%.*s", (int)(at - argv[1]), argv[1]);
    }
    snprintf(db, sizeof(db), "%s", at + 1);

    if (!user[0] || !db[0])
    {
        fprintf(stderr, "Invalid connect string. Expected user[/password]@connect_string\n");
        return EXIT_FAILURE;
    }

    if (!pwd[0])
    {
        char prompt[256];
        snprintf(prompt, sizeof(prompt), "Enter password for %s: ", user);
        read_password(prompt, pwd, sizeof(pwd));
    }

    const char* cmd = argv[2];
    char* filter_buf = NULL;
    char* meta_buf = NULL;

    /* ---- options parsing ---- */

    const char* filter = NULL, * key = NULL, * meta = NULL;
    int limit = -1, skip = -1, keys_only = 0;

    const char* pos[64];
    int npos = 0;

    for (int i = 3; i < argc; ++i)
    {
        if (equals_ci(argv[i], "--filter") && i + 1 < argc)      { filter = argv[++i]; }
        else if (equals_ci(argv[i], "--key") && i + 1 < argc)    { key = argv[++i]; }
        else if (equals_ci(argv[i], "--meta") && i + 1 < argc)   { meta = argv[++i]; }
        else if (equals_ci(argv[i], "--limit") && i + 1 < argc)  { limit = atoi(argv[++i]); }
        else if (equals_ci(argv[i], "--skip") && i + 1 < argc)   { skip = atoi(argv[++i]); }
        else if (equals_ci(argv[i], "--keys-only"))              { keys_only = 1; }
        else if (argv[i][0] == '-' && argv[i][1])
        {
            fprintf(stderr, "Unknown option: %s\n", argv[i]);
            return EXIT_FAILURE;
        }
        else if (npos < 64)
        {
            pos[npos++] = argv[i];
        }
    }

    /* unreadable @file inputs must fail, not degrade to unfiltered queries or default metadata */

    if (filter && filter[0] == '@')
    {
        filter_buf = read_json_arg(filter);
        filter = filter_buf;

        if (!filter_buf)
        {
            return EXIT_FAILURE;
        }
    }

    if (meta && meta[0] == '@')
    {
        meta_buf = read_json_arg(meta);
        meta = meta_buf;

        if (!meta_buf)
        {
            free(filter_buf);
            return EXIT_FAILURE;
        }
    }

    /* ---- connect ---- */

    OCI_Environment* env = OCI_EnvironmentCreate(err_handler, NULL, NULL, OCI_ENV_DEFAULT);
    if (!env)
    {
        return EXIT_FAILURE;
    }

    OCI_AuthInfo* auth = OCI_AuthInfoCreate(env);
    OCI_AuthInfoSetCredentials(auth, user, pwd);
    OCI_Connection* cn = OCI_ConnectionCreate(auth, db);
    if (!cn)
    {
        return EXIT_FAILURE;
    }

    OCI_SodaDatabase* sdb = OCI_SodaDatabaseCreate(cn);
    int rc = EXIT_SUCCESS;
    int need_commit = 0;

    /* ---- commands ---- */

    if (equals_ci(cmd, "create"))
    {
        if (npos < 1)
        {
            fprintf(stderr, "create: missing collection name\n");
            rc = EXIT_FAILURE;
        }
        else
        {
            OCI_SodaCollection* coll = OCI_SodaDatabaseCreateCollection(sdb, pos[0], meta);

            if (coll)
            {
                printf("collection '%s' created\n", str_safe(OCI_SodaCollectionGetName(coll)));
                OCI_SodaCollectionFree(coll);
                need_commit = 1;
            }
            else
            {
                rc = EXIT_FAILURE;
            }
        }
    }
    else if (equals_ci(cmd, "drop"))
    {
        if (npos < 1)
        {
            fprintf(stderr, "drop: missing collection name\n");
            rc = EXIT_FAILURE;
        }
        else
        {
            OCI_SodaCollection* coll = OCI_SodaDatabaseOpenCollection(sdb, pos[0]);

            if (!coll)
            {
                fprintf(stderr, "Collection '%s' does not exist\n", pos[0]);
                rc = EXIT_FAILURE;
            }
            else
            {
                if (OCI_SodaCollectionDrop(coll))
                {
                    printf("collection '%s' dropped\n", pos[0]);
                    need_commit = 1;
                }
                else
                {
                    rc = EXIT_FAILURE;
                }

                OCI_SodaCollectionFree(coll);
            }
        }
    }
    else if (equals_ci(cmd, "list"))
    {
        OCI_StringList* names = OCI_SodaDatabaseGetCollectionNames(sdb);

        if (!names)
        {
            rc = EXIT_FAILURE;
        }
        else
        {
            const unsigned int count = OCI_StringListGetCount(names);

            printf("%u collection(s):\n", count);
            for (unsigned int i = 0; i < count; ++i)
            {
                printf("  %s\n", OCI_StringListGetItem(names, i));
            }

            OCI_StringListFree(names);
        }
    }
    else if (equals_ci(cmd, "insert"))
    {
        if (npos < 2)
        {
            fprintf(stderr, "insert: missing collection name or json documents\n");
            rc = EXIT_FAILURE;
        }
        else
        {
            OCI_SodaCollection* coll = OCI_SodaDatabaseOpenCollection(sdb, pos[0]);

            if (!coll)
            {
                fprintf(stderr, "Collection '%s' does not exist\n", pos[0]);
                rc = EXIT_FAILURE;
            }
            else
            {
                int inserted = 0;

                for (int i = 1; i < npos; ++i)
                {
                    char* json = read_json_arg(pos[i]);
                    if (!json)
                    {
                        rc = EXIT_FAILURE;
                        continue;
                    }

                    OCI_SodaDocument* doc = OCI_SodaDocumentCreateFromText(sdb, json, 0, NULL);

                    if (doc && OCI_SodaCollectionInsertDocument(coll, doc))
                    {
                        printf("inserted key='%s'\n", str_safe(OCI_SodaDocumentGetKey(doc)));
                        inserted++;
                    }
                    else
                    {
                        rc = EXIT_FAILURE;
                    }

                    if (doc) OCI_SodaDocumentFree(doc);
                    free(json);
                }

                printf("%d document(s) inserted\n", inserted);
                if (inserted) need_commit = 1;

                OCI_SodaCollectionFree(coll);
            }
        }
    }
    else if (equals_ci(cmd, "find"))
    {
        if (npos < 1)
        {
            fprintf(stderr, "find: missing collection name\n");
            rc = EXIT_FAILURE;
        }
        else
        {
            OCI_SodaCollection* coll = OCI_SodaDatabaseOpenCollection(sdb, pos[0]);

            if (!coll)
            {
                fprintf(stderr, "Collection '%s' does not exist\n", pos[0]);
                rc = EXIT_FAILURE;
            }
            else
            {
                OCI_SodaOptions* opt = OCI_SodaOptionsCreate(sdb);
                int have_opt = 0;
                int opt_failed = !opt;

                /* an explicitly requested option that fails to apply aborts the command:
                   running unfiltered or unpaginated would violate the user intent */

                if (opt)
                {
                    if (filter)    { if (OCI_SodaOptionsSetFilter(opt, filter))                    have_opt = 1; else opt_failed = 1; }
                    if (key)       { if (OCI_SodaOptionsSetKey(opt, key))                          have_opt = 1; else opt_failed = 1; }
                    if (limit >= 0) { if (OCI_SodaOptionsSetLimit(opt, (unsigned int)limit))       have_opt = 1; else opt_failed = 1; }
                    if (skip  >= 0) { if (OCI_SodaOptionsSetSkip(opt, (unsigned int)skip))         have_opt = 1; else opt_failed = 1; }
                }

                if (opt_failed) rc = EXIT_FAILURE;

                if (!opt_failed)
                {
                    OCI_SodaDocumentCursor* cur = OCI_SodaCollectionFind(coll, have_opt ? opt : NULL);
                    unsigned long long n = 0;

                    if (cur)
                    {
                        OCI_SodaDocument* doc;

                        while ((doc = OCI_SodaDocumentCursorGetNext(cur)) != NULL)
                        {
                            if (keys_only)
                            {
                                printf("%s\n", str_safe(OCI_SodaDocumentGetKey(doc)));
                            }
                            else
                            {
                                printf("key='%s' version='%s'\n  %s\n",
                                       str_safe(OCI_SodaDocumentGetKey(doc)),
                                       str_safe(OCI_SodaDocumentGetVersion(doc)),
                                       str_safe(OCI_SodaDocumentGetText(doc)));
                            }

                            n++;
                            OCI_SodaDocumentFree(doc);
                        }

                        OCI_SodaDocumentCursorFree(cur);

                        /* summary suppressed on stdout for keys-only */
                        if (keys_only)
                        {
                            fprintf(stderr, "%llu document(s) found\n", n);
                        }
                        else
                        {
                            printf("%llu document(s) found\n", n);
                        }
                    }
                    else
                    {
                        rc = EXIT_FAILURE;
                    }
                }

                if (opt) OCI_SodaOptionsFree(opt);
                OCI_SodaCollectionFree(coll);
            }
        }
    }
    else if (equals_ci(cmd, "get"))
    {
        if (npos < 2)
        {
            fprintf(stderr, "get: missing collection name or key\n");
            rc = EXIT_FAILURE;
        }
        else
        {
            OCI_SodaCollection* coll = OCI_SodaDatabaseOpenCollection(sdb, pos[0]);

            if (!coll)
            {
                fprintf(stderr, "Collection '%s' does not exist\n", pos[0]);
                rc = EXIT_FAILURE;
            }
            else
            {
                OCI_SodaDocument* doc = OCI_SodaCollectionFindOneByKey(coll, pos[1]);

                if (doc)
                {
                    printf("key='%s' version='%s' created='%s' modified='%s'\n  %s\n",
                           str_safe(OCI_SodaDocumentGetKey(doc)),
                           str_safe(OCI_SodaDocumentGetVersion(doc)),
                           str_safe(OCI_SodaDocumentGetCreatedOn(doc)),
                           str_safe(OCI_SodaDocumentGetLastModified(doc)),
                           str_safe(OCI_SodaDocumentGetText(doc)));
                    OCI_SodaDocumentFree(doc);
                }
                else
                {
                    printf("no document with key '%s'\n", pos[1]);
                }

                OCI_SodaCollectionFree(coll);
            }
        }
    }
    else if (equals_ci(cmd, "replace"))
    {
        if (npos < 3)
        {
            fprintf(stderr, "replace: missing collection name, key or json\n");
            rc = EXIT_FAILURE;
        }
        else
        {
            OCI_SodaCollection* coll = OCI_SodaDatabaseOpenCollection(sdb, pos[0]);

            if (!coll)
            {
                fprintf(stderr, "Collection '%s' does not exist\n", pos[0]);
                rc = EXIT_FAILURE;
            }
            else
            {
                char* json = read_json_arg(pos[2]);

                if (!json)
                {
                    rc = EXIT_FAILURE;
                }
                else
                {
                    OCI_SodaDocument* doc = OCI_SodaDocumentCreateFromText(sdb, json, 0, NULL);

                    if (doc && OCI_SodaCollectionReplaceOneByKey(coll, pos[1], doc, TRUE))
                    {
                        printf("document '%s' replaced, new version='%s'\n",
                               pos[1], str_safe(OCI_SodaDocumentGetVersion(doc)));
                        need_commit = 1;
                    }
                    else
                    {
                        rc = EXIT_FAILURE;
                    }

                    if (doc) OCI_SodaDocumentFree(doc);
                    free(json);
                }

                OCI_SodaCollectionFree(coll);
            }
        }
    }
    else if (equals_ci(cmd, "remove"))
    {
        if (npos < 1)
        {
            fprintf(stderr, "remove: missing collection name\n");
            rc = EXIT_FAILURE;
        }
        else if (!filter && !key)
        {
            fprintf(stderr, "remove: requires --filter or --key (refusing to empty the collection)\n");
            rc = EXIT_FAILURE;
        }
        else
        {
            OCI_SodaCollection* coll = OCI_SodaDatabaseOpenCollection(sdb, pos[0]);

            if (!coll)
            {
                fprintf(stderr, "Collection '%s' does not exist\n", pos[0]);
                rc = EXIT_FAILURE;
            }
            else
            {
                int removed = 0;

                if (key)
                {
                    removed = OCI_SodaCollectionRemoveOneByKey(coll, key) ? 1 : 0;
                }
                else
                {
                    /* NULL or filterless options mean remove-all: never degrade into them */

                    OCI_SodaOptions* opt = OCI_SodaOptionsCreate(sdb);

                    OCI_UInt64 n = 0;
                    if (opt && OCI_SodaOptionsSetFilter(opt, filter))
                    {
                        if (OCI_SodaCollectionRemove(coll, opt, &n)) removed = (int)n;
                    }
                    else
                    {
                        rc = EXIT_FAILURE;
                    }

                    if (opt) OCI_SodaOptionsFree(opt);
                }

                printf("%d document(s) removed\n", removed);
                if (removed) need_commit = 1;

                OCI_SodaCollectionFree(coll);
            }
        }
    }
    else if (equals_ci(cmd, "count"))
    {
        if (npos < 1)
        {
            fprintf(stderr, "count: missing collection name\n");
            rc = EXIT_FAILURE;
        }
        else
        {
            OCI_SodaCollection* coll = OCI_SodaDatabaseOpenCollection(sdb, pos[0]);

            if (!coll)
            {
                fprintf(stderr, "Collection '%s' does not exist\n", pos[0]);
                rc = EXIT_FAILURE;
            }
            else
            {
                unsigned long long n = 0;
                int counted = 0;

                if (filter)
                {
                    OCI_SodaOptions* opt = OCI_SodaOptionsCreate(sdb);

                    if (opt && OCI_SodaOptionsSetFilter(opt, filter))
                    {
                        n = OCI_SodaCollectionDocumentCount(coll, opt);
                        counted = 1;
                    }

                    if (opt) OCI_SodaOptionsFree(opt);
                }
                else
                {
                    n = OCI_SodaCollectionDocumentCount(coll, NULL);
                    counted = 1;
                }

                if (counted)
                {
                    printf("%llu document(s)\n", n);
                }
                else
                {
                    rc = EXIT_FAILURE;
                }

                OCI_SodaCollectionFree(coll);
            }
        }
    }
    else
    {
        usage(argv[0]);
        rc = EXIT_FAILURE;
    }

    if (need_commit)
    {
        OCI_ConnectionCommit(cn);
    }

    free(filter_buf);
    free(meta_buf);

    OCI_SodaDatabaseFree(sdb);
    OCI_ConnectionFree(cn);
    OCI_AuthInfoFree(auth);
    OCI_EnvironmentFree(env);

    return rc;
}
