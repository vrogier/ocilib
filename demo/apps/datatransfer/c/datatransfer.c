/*
 * datatransfer - JSON export/import utility for Oracle tables (OCILIB C API)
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
 * Bind types are inferred from the TARGET TABLE column metadata, not from JSON values:
 *   - NUMBER columns              -> OCI_Number array binds
 *   - DATE / TIMESTAMP columns    -> OCI_Date / OCI_Timestamp array binds
 *     (accepting native JSON dates/timestamps or ISO-8601 strings)
 *   - BOOLEAN columns             -> boolean array binds
 *   - everything else             -> string array binds
 *
 * Missing JSON fields and JSON nulls are inserted as SQL NULL.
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
#else
  #include <unistd.h>
  #include <termios.h>
#endif

#define DEFAULT_ARRAYSIZE  1000
#define MAX_COLS           512
#define MAX_STRING_SIZE    4000
#define ISO_DATE_FMT       "YYYY-MM-DD\"T\"HH24:MI:SS"
#define ISO_TMSP_FMT       "YYYY-MM-DD\"T\"HH24:MI:SS.FF6"

/* -------------------------------------------------------------------------- */
/* error handler                                                               */
/* -------------------------------------------------------------------------- */

static void err_handler(void *ctx, OCI_Error *err)
{
    (void)ctx;
    fprintf(stderr, "%s\n", OCI_ErrorGetString(err));
}

/* -------------------------------------------------------------------------- */
/* helpers                                                                     */
/* -------------------------------------------------------------------------- */

static int equals_ci(const char *a, const char *b)
{
    while (*a && *b)
    {
        if (tolower((unsigned char)*a++) != tolower((unsigned char)*b++))
        {
            return 0;
        }
    }
    return *a == *b;
}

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

        snprintf(prompt, sizeof(prompt), "Enter password for %s: ", usr);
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
/* export                                                                      */
/* -------------------------------------------------------------------------- */

/* append the current row of rs as a typed JSON object to the array node */
static int row_to_json(OCI_Json *json, OCI_JsonNode *obj, OCI_Resultset *rs, int ncols)
{
    int i;

    for (i = 0; i < ncols; i++)
    {
        OCI_Column *col  = OCI_ResultsetGetColumn(rs, (OCI_UInt32)i);
        const char *name = OCI_ColumnGetName(col);
        OCI_JsonNode *val;

        if (OCI_ResultsetIsColumnNull(rs, (OCI_UInt32)i))
        {
            val = OCI_JsonNodeCreateNull(json);
        }
        else
        {
            switch (OCI_ColumnGetType(col))
            {
                case OCI_CDT_NUMERIC:
                    val = OCI_JsonNodeCreateNumber(json, OCI_ResultsetGetNumber(rs, (OCI_UInt32)i));
                    break;
                case OCI_CDT_DATETIME:
                    val = OCI_JsonNodeCreateDate(json, OCI_ResultsetGetDate(rs, (OCI_UInt32)i));
                    break;
                case OCI_CDT_TIMESTAMP:
                    val = OCI_JsonNodeCreateTimestamp(json, OCI_ResultsetGetTimestamp(rs, (OCI_UInt32)i));
                    break;
                case OCI_CDT_BOOLEAN:
                    val = OCI_JsonNodeCreateBoolean(json, OCI_ResultsetGetBoolean(rs, (OCI_UInt32)i));
                    break;
                default:
                {
                    const char *s = OCI_ResultsetGetString(rs, (OCI_UInt32)i);

                    val = OCI_JsonNodeCreateString(json, s ? s : "", s ? (OCI_UInt32)strlen(s) : 0);
                    break;
                }
            }
        }

        if (!val || !OCI_JsonNodeSetField(obj, name, val))
        {
            return 0;
        }
    }

    return 1;
}

static char *json_serialize(OCI_Json *json, OCI_JsonPrint flags)
{
    OCI_Size len = 0;
    char *buf;

    /* length query, then exact allocation */
    OCI_JsonToText(json, flags, NULL, &len);

    buf = (char *)malloc(len + 1);
    if (!buf)
    {
        return NULL;
    }

    if (!OCI_JsonToText(json, flags, buf, &len))
    {
        free(buf);
        return NULL;
    }

    return buf;
}

static int do_export(OCI_Connection *con, const char *sql, const char *file, int arraysize, int lines)
{
    OCI_Statement *st = OCI_StatementCreate(con);
    OCI_Resultset *rs;
    FILE *out;
    OCI_UInt64 rows = 0;
    clock_t start = clock();
    int ok = 0;

    if (!st)
    {
        return 0;
    }

    OCI_StatementSetFetchSize(st, (OCI_UInt32)arraysize);

    if (!OCI_StatementExecute(st, sql))
    {
        OCI_StatementFree(st);
        return 0;
    }

    rs = OCI_StatementGetResultset(st);
    if (!rs)
    {
        fprintf(stderr, "Statement did not produce a result set.\n");
        OCI_StatementFree(st);
        return 0;
    }

    out = fopen(file, "w");
    if (!out)
    {
        fprintf(stderr, "Cannot open output file: %s\n", file);
        OCI_StatementFree(st);
        return 0;
    }

    {
        int ncols = (int)OCI_ResultsetGetColumnCount(rs);

        if (lines)
        {
            /* JSON Lines: one document per row, streamed */
            while (OCI_ResultsetFetchNext(rs))
            {
                OCI_Json *json = OCI_JsonCreate(con);
                OCI_JsonNode *obj = OCI_JsonNodeCreateObject(json);
                char *text;

                OCI_JsonSetRoot(json, obj);

                if (!row_to_json(json, obj, rs, ncols))
                {
                    OCI_JsonFree(json);
                    break;
                }

                text = json_serialize(json, 0);
                if (text)
                {
                    fputs(text, out);
                    fputc('\n', out);
                    free(text);
                    rows++;
                }

                OCI_JsonFree(json);
            }

            ok = 1;
        }
        else
        {
            /* single JSON array document */
            OCI_Json *json = OCI_JsonCreate(con);
            OCI_JsonNode *arr = OCI_JsonNodeCreateArray(json);

            OCI_JsonSetRoot(json, arr);

            ok = 1;

            while (ok && OCI_ResultsetFetchNext(rs))
            {
                OCI_JsonNode *obj = OCI_JsonNodeCreateObject(json);

                if (!obj || !row_to_json(json, obj, rs, ncols) || !OCI_JsonNodeAppendItem(arr, obj))
                {
                    ok = 0;
                    break;
                }
                rows++;
            }

            if (ok)
            {
                char *text = json_serialize(json, OCI_JTP_PRETTY);

                if (text)
                {
                    fputs(text, out);
                    fputc('\n', out);
                    free(text);
                }
                else
                {
                    ok = 0;
                }
            }

            OCI_JsonFree(json);
        }
    }

    fclose(out);
    OCI_StatementFree(st);

    if (ok)
    {
        double secs = (double)(clock() - start) / CLOCKS_PER_SEC;

        printf("%llu row(s) exported to %s in %.2fs", (unsigned long long)rows, file, secs);
        if (secs > 0.001)
        {
            printf(" (%.0f rows/s)", rows / secs);
        }
        printf("\n");
    }

    return ok;
}

/* -------------------------------------------------------------------------- */
/* import                                                                      */
/* -------------------------------------------------------------------------- */

typedef enum
{
    BIND_TEXT,
    BIND_NUMBER,
    BIND_DATE,
    BIND_TIMESTAMP,
    BIND_BOOLEAN
} bind_kind;

typedef struct
{
    char       name[129];
    bind_kind  kind;
    OCI_UInt32 size;
    OCI_Bind  *bind;

    /* storage - only one of these is used depending on kind */
    char           *text;     /* [arraysize][size+1] */
    OCI_Number    **numbers;  /* [arraysize] */
    OCI_Date      **dates;
    OCI_Timestamp **timestamps;
    OCI_Boolean    *bools;
} import_column;

static bind_kind column_bind_kind(OCI_Column *col)
{
    switch (OCI_ColumnGetType(col))
    {
        case OCI_CDT_NUMERIC:   return BIND_NUMBER;
        case OCI_CDT_DATETIME:  return BIND_DATE;
        case OCI_CDT_TIMESTAMP: return BIND_TIMESTAMP;
        case OCI_CDT_BOOLEAN:   return BIND_BOOLEAN;
        default:                return BIND_TEXT;
    }
}

/* extract one value from a json object into the column storage at position pos */
static int json_field_to_bind(OCI_Environment *env, OCI_JsonNode *row, import_column *col, OCI_UInt32 pos)
{
    OCI_JsonNode *field = OCI_JsonNodeGetFieldByName(row, col->name);

    /* missing key or explicit json null -> SQL NULL */
    if (!field || OCI_JsonNodeGetType(field) == OCI_JNT_NULL || OCI_JsonNodeIsNull(field))
    {
        return (int)OCI_BindSetNullAtPos(col->bind, pos);
    }

    switch (col->kind)
    {
        case BIND_TEXT:
        {
            const char *s = NULL;
            OCI_UInt32 slen = 0;

            if (OCI_JsonNodeGetType(field) == OCI_JNT_STRING)
            {
                s = OCI_JsonNodeGetString(field, &slen);
            }
            else if (OCI_JsonNodeGetType(field) == OCI_JNT_NUMBER)
            {
                /* numbers in string columns: convert through OCI_Number text */
                OCI_Number *num = OCI_JsonNodeGetNumber(field);
                static char numbuf[128];
                OCI_Size nlen = sizeof(numbuf) - 1;

                if (num && OCI_NumberToText(num, NULL, numbuf, &nlen))
                {
                    /* fixed-size bind storage: copy now */
                    char *dest = col->text + (size_t)pos * (col->size + 1);

                    memset(dest, 0, col->size + 1);
                    memcpy(dest, numbuf, nlen < col->size ? nlen : col->size);
                    return 1;
                }
            }

            if (!s)
            {
                return (int)OCI_BindSetNullAtPos(col->bind, pos);
            }

            {
                char *dest = col->text + (size_t)pos * (col->size + 1);

                memset(dest, 0, col->size + 1);
                memcpy(dest, s, slen < col->size ? slen : col->size);
            }
            return 1;
        }

        case BIND_NUMBER:
        {
            OCI_Number *src = NULL;

            if (OCI_JsonNodeGetType(field) == OCI_JNT_NUMBER)
            {
                src = OCI_JsonNodeGetNumber(field);
                return src && OCI_NumberCopy(col->numbers[pos], src);
            }

            if (OCI_JsonNodeGetType(field) == OCI_JNT_STRING)
            {
                const char *s = OCI_JsonNodeGetString(field, NULL);

                return s && OCI_NumberFromText(col->numbers[pos], s, NULL);
            }

            return 0;
        }

        case BIND_DATE:
        {
            if (OCI_JsonNodeGetType(field) == OCI_JNT_DATE)
            {
                OCI_Date *src = OCI_JsonNodeGetDate(field);

                return src && OCI_DateCopy(col->dates[pos], src);
            }

            if (OCI_JsonNodeGetType(field) == OCI_JNT_STRING)
            {
                const char *s = OCI_JsonNodeGetString(field, NULL);

                return s && OCI_DateFromText(col->dates[pos], s, ISO_DATE_FMT);
            }

            return 0;
        }

        case BIND_TIMESTAMP:
        {
            if (OCI_JsonNodeGetType(field) == OCI_JNT_TIMESTAMP)
            {
                OCI_Timestamp *src = OCI_JsonNodeGetTimestamp(field);

                return src && OCI_TimestampCopy(col->timestamps[pos], src);
            }

            if (OCI_JsonNodeGetType(field) == OCI_JNT_STRING)
            {
                const char *s = OCI_JsonNodeGetString(field, NULL);

                return s && OCI_TimestampFromText(col->timestamps[pos], s, ISO_TMSP_FMT);
            }

            /* accept plain dates too */
            if (OCI_JsonNodeGetType(field) == OCI_JNT_DATE)
            {
                OCI_Date *src = OCI_JsonNodeGetDate(field);
                int y = 0, mo = 0, d = 0, h = 0, mi = 0, se = 0;

                if (src && OCI_DateGetDateTime(src, &y, &mo, &d, &h, &mi, &se))
                {
                    return (int)OCI_TimestampConstruct(col->timestamps[pos], y, mo, d, h, mi, se, 0, NULL);
                }
            }

            return 0;
        }

        case BIND_BOOLEAN:
        {
            if (OCI_JsonNodeGetType(field) == OCI_JNT_BOOLEAN)
            {
                col->bools[pos] = OCI_JsonNodeGetBoolean(field);
                return 1;
            }

            return 0;
        }
    }

    (void)env;
    return 0;
}

static int report_batch_errors(OCI_Statement *st, OCI_UInt64 base_row)
{
    OCI_Error *err;
    int n = 0;

    err = OCI_StatementGetBatchError(st);
    while (err)
    {
        fprintf(stderr, "Row %llu: %s\n",
                (unsigned long long)(base_row + OCI_ErrorGetRow(err)),
                OCI_ErrorGetString(err));
        n++;
        err = OCI_StatementGetBatchError(st);
    }

    return n;
}

static int flush_batch(OCI_Connection *con, OCI_Statement *st, OCI_UInt32 count,
                       OCI_UInt64 *inserted, OCI_UInt64 *failed, OCI_UInt64 base_row)
{
    (void)con;

    OCI_StatementBindArraySetSize(st, count);

    if (!OCI_StatementExecutePrepared(st))
    {
        *failed += report_batch_errors(st, base_row);
    }

    *inserted += OCI_StatementGetAffectedRows(st);

    /* restore full array size for next batch */
    return 1;
}

/* process one parsed json row object; returns 1 to continue, 0 on fatal error */
typedef struct
{
    OCI_Environment *env;
    OCI_Connection  *con;
    OCI_Statement   *st;
    import_column   *cols;
    int              ncols;
    OCI_UInt32       arraysize;
    OCI_UInt32       pos;        /* current position in batch arrays */
    OCI_UInt64       total;      /* rows seen */
    OCI_UInt64       inserted;
    OCI_UInt64       failed;
} import_ctx;

static int import_row(import_ctx *ctx, OCI_JsonNode *row)
{
    int i;

    if (OCI_JsonNodeGetType(row) != OCI_JNT_OBJECT)
    {
        fprintf(stderr, "Row %llu: not a JSON object, skipped.\n", (unsigned long long)(ctx->total + 1));
        ctx->failed++;
        return 1;
    }

    for (i = 0; i < ctx->ncols; i++)
    {
        if (!json_field_to_bind(ctx->env, row, &ctx->cols[i], ctx->pos))
        {
            fprintf(stderr, "Row %llu, column %s: cannot convert JSON value, inserted as NULL.\n",
                    (unsigned long long)(ctx->total + 1), ctx->cols[i].name);
            OCI_BindSetNullAtPos(ctx->cols[i].bind, ctx->pos);
        }
    }

    ctx->pos++;
    ctx->total++;

    if (ctx->pos >= ctx->arraysize)
    {
        flush_batch(ctx->con, ctx->st, ctx->pos, &ctx->inserted, &ctx->failed, ctx->total - ctx->pos);
        ctx->pos = 0;
    }

    return 1;
}

static int do_import(OCI_Environment *env, OCI_Connection *con, const char *table,
                     const char *file, int arraysize, int lines, int commit_every)
{
    import_ctx ctx;
    OCI_TypeInfo *tbl;
    OCI_UInt32 ncols;
    OCI_UInt32 i;
    char sql[8192];
    clock_t start = clock();
    int ok = 0;

    memset(&ctx, 0, sizeof(ctx));
    ctx.env = env;
    ctx.con = con;
    ctx.arraysize = (OCI_UInt32)arraysize;

    /* ---- describe target table ---- */

    tbl = OCI_TypeInfoGet(con, table, OCI_TIF_TABLE);
    if (!tbl)
    {
        fprintf(stderr, "Cannot describe table %s.\n", table);
        return 0;
    }

    ncols = OCI_TypeInfoGetColumnCount(tbl);
    if (ncols == 0 || ncols > MAX_COLS)
    {
        fprintf(stderr, "Unsupported column count: %u.\n", ncols);
        return 0;
    }

    ctx.cols = (import_column *)calloc(ncols, sizeof(import_column));
    ctx.ncols = (int)ncols;

    /* ---- build insert statement and allocate bind storage ---- */

    {
        size_t off = 0;

        off += (size_t)snprintf(sql + off, sizeof(sql) - off, "insert into %s (", table);

        for (i = 0; i < ncols; i++)
        {
            OCI_Column *col = OCI_TypeInfoGetColumn(tbl, i);

            strncpy(ctx.cols[i].name, OCI_ColumnGetName(col), sizeof(ctx.cols[i].name) - 1);
            ctx.cols[i].kind = column_bind_kind(col);

            off += (size_t)snprintf(sql + off, sizeof(sql) - off, "%s\"%s\"", i ? "," : "", ctx.cols[i].name);
        }

        off += (size_t)snprintf(sql + off, sizeof(sql) - off, ") values (");

        for (i = 0; i < ncols; i++)
        {
            off += (size_t)snprintf(sql + off, sizeof(sql) - off, "%s:%u", i ? "," : "", i + 1);
        }

        snprintf(sql + off, sizeof(sql) - off, ")");
    }

    ctx.st = OCI_StatementCreate(con);
    if (!ctx.st || !OCI_StatementPrepare(ctx.st, sql))
    {
        fprintf(stderr, "Cannot prepare insert statement.\n");
        goto cleanup;
    }

    OCI_StatementBindArraySetSize(ctx.st, (OCI_UInt32)arraysize);

    for (i = 0; i < ncols; i++)
    {
        import_column *c = &ctx.cols[i];
        char bname[16];

        snprintf(bname, sizeof(bname), ":%u", i + 1);

        switch (c->kind)
        {
            case BIND_TEXT:
            {
                OCI_Column *col = OCI_TypeInfoGetColumn(tbl, i);

                c->size = OCI_ColumnGetSize(col);
                if (c->size == 0 || c->size > MAX_STRING_SIZE)
                {
                    c->size = MAX_STRING_SIZE;
                }

                c->text = (char *)calloc((size_t)arraysize, c->size + 1);
                c->bind = OCI_StatementBindStringArray(ctx.st, bname, c->text, c->size, 0, OCI_BDM_IN);
                break;
            }
            case BIND_NUMBER:
                c->numbers = OCI_NumberArrayCreate(env, (OCI_UInt32)arraysize);
                c->bind = OCI_StatementBindNumberArray(ctx.st, bname, c->numbers, 0, OCI_BDM_IN);
                break;
            case BIND_DATE:
                c->dates = OCI_DateArrayCreate(env, (OCI_UInt32)arraysize);
                c->bind = OCI_StatementBindDateArray(ctx.st, bname, c->dates, 0, OCI_BDM_IN);
                break;
            case BIND_TIMESTAMP:
                c->timestamps = OCI_TimestampArrayCreate(env, OCI_TIMESTAMP, (OCI_UInt32)arraysize);
                c->bind = OCI_StatementBindTimestampArray(ctx.st, bname, c->timestamps, OCI_TIMESTAMP, 0, OCI_BDM_IN);
                break;
            case BIND_BOOLEAN:
                c->bools = (OCI_Boolean *)calloc((size_t)arraysize, sizeof(OCI_Boolean));
                c->bind = OCI_StatementBindBooleanArray(ctx.st, bname, c->bools, 0, OCI_BDM_IN);
                break;
        }

        if (!c->bind)
        {
            fprintf(stderr, "Cannot bind column %s.\n", c->name);
            goto cleanup;
        }
    }

    /* ---- read input and fill batches ---- */

    if (lines)
    {
        FILE *in = fopen(file, "r");
        char *linebuf = NULL;
        size_t cap = 0;
        int c;
        size_t len = 0;

        if (!in)
        {
            fprintf(stderr, "Cannot open input file: %s\n", file);
            goto cleanup;
        }

        cap = 1 << 16;
        linebuf = (char *)malloc(cap);

        while ((c = fgetc(in)) != EOF)
        {
            if (len + 2 >= cap)
            {
                cap *= 2;
                linebuf = (char *)realloc(linebuf, cap);
            }

            if (c == '\n')
            {
                linebuf[len] = 0;
                len = 0;

                if (linebuf[0])
                {
                    OCI_Json *json = OCI_JsonCreate(con);

                    if (OCI_JsonLoadText(json, linebuf, (OCI_UInt32)strlen(linebuf), OCI_JTV_ALLOW_NONE, OCI_JTE_DIRECT))
                    {
                        import_row(&ctx, OCI_JsonGetRoot(json));
                    }
                    else
                    {
                        fprintf(stderr, "Skipping invalid JSON line.\n");
                        ctx.failed++;
                    }

                    OCI_JsonFree(json);
                }
                continue;
            }

            linebuf[len++] = (char)c;
        }

        if (len > 0)
        {
            OCI_Json *json = OCI_JsonCreate(con);

            linebuf[len] = 0;
            if (OCI_JsonLoadText(json, linebuf, (OCI_UInt32)len, OCI_JTV_ALLOW_NONE, OCI_JTE_DIRECT))
            {
                import_row(&ctx, OCI_JsonGetRoot(json));
            }
            OCI_JsonFree(json);
        }

        free(linebuf);
        fclose(in);
    }
    else
    {
        /* whole-file json array */
        FILE *in = fopen(file, "rb");
        char *text;
        long size;

        if (!in)
        {
            fprintf(stderr, "Cannot open input file: %s\n", file);
            goto cleanup;
        }

        fseek(in, 0, SEEK_END);
        size = ftell(in);
        fseek(in, 0, SEEK_SET);

        text = (char *)malloc((size_t)size + 1);
        if (fread(text, 1, (size_t)size, in) != (size_t)size)
        {
            fprintf(stderr, "Cannot read input file.\n");
            free(text);
            fclose(in);
            goto cleanup;
        }
        text[size] = 0;
        fclose(in);

        {
            OCI_Json *json = OCI_JsonCreate(con);

            if (!OCI_JsonLoadText(json, text, (OCI_UInt32)size, OCI_JTV_ALLOW_NONE, OCI_JTE_DIRECT))
            {
                fprintf(stderr, "Invalid JSON input.\n");
                OCI_JsonFree(json);
                free(text);
                goto cleanup;
            }

            free(text);

            {
                OCI_JsonNode *root = OCI_JsonGetRoot(json);

                if (OCI_JsonNodeGetType(root) == OCI_JNT_ARRAY)
                {
                    OCI_UInt32 n = OCI_JsonNodeGetItemCount(root);
                    OCI_UInt32 k;

                    for (k = 0; k < n; k++)
                    {
                        import_row(&ctx, OCI_JsonNodeGetItem(root, k));

                        if (commit_every > 0 && ctx.total % (OCI_UInt64)commit_every == 0)
                        {
                            if (ctx.pos > 0)
                            {
                                flush_batch(con, ctx.st, ctx.pos, &ctx.inserted, &ctx.failed, ctx.total - ctx.pos);
                                ctx.pos = 0;
                            }
                            OCI_ConnectionCommit(con);
                        }
                    }
                }
                else if (OCI_JsonNodeGetType(root) == OCI_JNT_OBJECT)
                {
                    import_row(&ctx, root);
                }
                else
                {
                    fprintf(stderr, "JSON root must be an array of row objects or a single object.\n");
                    OCI_JsonFree(json);
                    goto cleanup;
                }
            }

            OCI_JsonFree(json);
        }
    }

    /* ---- final partial batch ---- */

    if (ctx.pos > 0)
    {
        flush_batch(con, ctx.st, ctx.pos, &ctx.inserted, &ctx.failed, ctx.total - ctx.pos);
    }

    if (ctx.failed > 0)
    {
        OCI_ConnectionRollback(con);
        printf("Errors encountered, transaction rolled back.\n");
    }
    else
    {
        OCI_ConnectionCommit(con);
    }

    {
        double secs = (double)(clock() - start) / CLOCKS_PER_SEC;

        printf("%llu row(s) inserted into %s in %.2fs",
               (unsigned long long)ctx.inserted, table, secs);
        if (secs > 0.001)
        {
            printf(" (%.0f rows/s)", (double)ctx.inserted / secs);
        }
        printf("\n");

        if (ctx.failed)
        {
            printf("%llu row(s) failed.\n", (unsigned long long)ctx.failed);
        }
    }

    ok = 1;

cleanup:

    for (i = 0; i < (OCI_UInt32)ctx.ncols; i++)
    {
        import_column *c = &ctx.cols[i];

        free(c->text);
        free(c->bools);
        if (c->numbers)    OCI_NumberArrayFree(c->numbers);
        if (c->dates)      OCI_DateArrayFree(c->dates);
        if (c->timestamps) OCI_TimestampArrayFree(c->timestamps);
    }

    free(ctx.cols);

    if (ctx.st)
    {
        OCI_StatementFree(ctx.st);
    }

    return ok;
}

/* -------------------------------------------------------------------------- */
/* main                                                                        */
/* -------------------------------------------------------------------------- */

static void usage(const char *prog)
{
    printf(
        "datatransfer - JSON export/import utility (OCILIB)\n"
        "\n"
        "Usage:\n"
        "  %s export user[/pwd]@db <table> <out.json> [--arraysize N] [--lines] [--query \"sql\"]\n"
        "  %s import user[/pwd]@db <table> <in.json>  [--arraysize N] [--lines] [--commit-every N]\n"
        "\n"
        "Examples:\n"
        "  %s export usr/pwd@//localhost:1522/freepdb1 employees emp.json\n"
        "  %s export usr/pwd@//localhost:1522/freepdb1 employees emp.jsonl --lines\n"
        "  %s import usr/pwd@//localhost:1522/freepdb1 employees emp.json --commit-every 5000\n",
        prog, prog, prog, prog, prog);
}

int main(int argc, char *argv[])
{
    char usr[128] = "", pwd[128] = "", db[512] = "";
    const char *table = NULL;
    const char *file = NULL;
    const char *query = NULL;
    int arraysize = DEFAULT_ARRAYSIZE;
    int lines = 0;
    int commit_every = 0;
    int is_export;
    int i;
    OCI_Environment *env;
    OCI_Connection *con;
    int ok;

    if (argc < 5)
    {
        usage(argv[0]);
        return EXIT_FAILURE;
    }

    is_export = equals_ci(argv[1], "export");
    if (!is_export && !equals_ci(argv[1], "import"))
    {
        usage(argv[0]);
        return EXIT_FAILURE;
    }

    if (!parse_connect_string(argv[2], usr, sizeof(usr), pwd, sizeof(pwd), db, sizeof(db)))
    {
        fprintf(stderr, "Invalid connect string. Expected user[/password]@connect_string\n");
        return EXIT_FAILURE;
    }

    table = argv[3];
    file  = argv[4];

    for (i = 5; i < argc; i++)
    {
        if (equals_ci(argv[i], "--arraysize") && i + 1 < argc)
        {
            arraysize = atoi(argv[++i]);
            if (arraysize < 1) arraysize = 1;
        }
        else if (equals_ci(argv[i], "--commit-every") && i + 1 < argc)
        {
            commit_every = atoi(argv[++i]);
        }
        else if (equals_ci(argv[i], "--lines"))
        {
            lines = 1;
        }
        else if (equals_ci(argv[i], "--query") && i + 1 < argc)
        {
            query = argv[++i];
        }
        else
        {
            fprintf(stderr, "Unknown option: %s\n", argv[i]);
            usage(argv[0]);
            return EXIT_FAILURE;
        }
    }

    env = OCI_EnvironmentCreate(err_handler, NULL, NULL, OCI_ENV_DEFAULT);
    if (!env)
    {
        fprintf(stderr, "Cannot initialize OCILIB environment.\n");
        return EXIT_FAILURE;
    }

    con = connect_db(env, usr, pwd, db);
    if (!con)
    {
        fprintf(stderr, "Connection failed.\n");
        OCI_EnvironmentFree(env);
        return EXIT_FAILURE;
    }

    if (is_export)
    {
        char sql[8192];

        if (query)
        {
            strncpy(sql, query, sizeof(sql) - 1);
            sql[sizeof(sql) - 1] = 0;
        }
        else
        {
            snprintf(sql, sizeof(sql), "select * from %s", table);
        }

        ok = do_export(con, sql, file, arraysize, lines);
    }
    else
    {
        ok = do_import(env, con, table, file, arraysize, lines, commit_every);
    }

    OCI_ConnectionFree(con);
    OCI_EnvironmentFree(env);

    return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
