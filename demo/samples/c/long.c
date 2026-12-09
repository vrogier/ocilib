#include "ocilib.h"

/* requires script demo/samples/sql/long.sql */

#define FILENAME "data.lst"
#define SIZE_BUF 512
#define SIZE_LST 2345

void err_handler(void *ctx, OCI_Error *err)
{
    (void)ctx;

    printf("%s\n", OCI_ErrorGetString(err));
}

int main(void)
{
    char      buffer[SIZE_BUF];
    OCI_Int32 i, n;

    OCI_Environment *env = OCI_EnvironmentCreate(err_handler, NULL, NULL, OCI_ENV_DEFAULT);

    if (!env)
    {
        return EXIT_FAILURE;
    }

    const char *db  = getenv("OCILIB_DEMO_DB");
    const char *usr = getenv("OCILIB_DEMO_USR");
    const char *pwd = getenv("OCILIB_DEMO_PWD");

    OCI_AuthInfo *auth = OCI_AuthInfoCreate(env);
    OCI_AuthInfoSetCredentials(auth, usr, pwd);

    OCI_Connection * cn = OCI_ConnectionCreate(auth, db);
    OCI_Statement  * st = OCI_StatementCreate(cn);

    /* create the data file */

    FILE * f = fopen(FILENAME, "wb");

    if (f)
    {
        for (i = 0, n = SIZE_LST; i <= n; i++)
        {
            fputc('A' + (i % CHAR_MAX), f);
        }

        fclose(f);
    }

    /* open the data file */

    f = fopen(FILENAME, "rb");

    if (f)
    {
        fseek(f, 0, SEEK_END);
        n = ftell(f);
        rewind(f);

        printf("\n%d bytes to write\n", n);

        OCI_Long * lg = OCI_LongCreate(st, OCI_BLONG);

        OCI_StatementPrepare(st, "insert into test_long_raw(code, content) values (1, :data)");
        OCI_StatementBindLong(st, ":data", lg, n, OCI_BDM_IN);
        OCI_StatementExecutePrepared(st);

        /* write data into table by chunks of SIZE_BUF bytes */

        while ((n = (OCI_Int32) fread(buffer, 1, sizeof(buffer), f)))
        {
            OCI_LongWrite(lg, buffer, n);
        }

        printf("\n%d bytes written\n", OCI_LongGetSize(lg));
        fclose(f);

        OCI_LongFree(lg);
        OCI_ConnectionCommit(cn);
    }

    /* FETCHING LONGS  -------------------------------------------- */

    OCI_StatementExecute(st, "select content from test_long_raw where code = 1");
    OCI_StatementSetPieceSize(st, 10000);

    OCI_Resultset * rs = OCI_StatementGetResultset(st);

    /* read data by chunks of 2048 bytes*/
    while (OCI_ResultsetFetchNext(rs))
    {
        OCI_Long *lg = OCI_ResultsetGetLong(rs, 0);

        while ((n = OCI_LongRead(lg, buffer, sizeof(buffer)))) {}

        printf("\n%d bytes read\n", OCI_LongGetSize(lg));
    }

    OCI_StatementFree(st);
    OCI_ConnectionFree(cn);
    OCI_AuthInfoFree(auth);
    OCI_EnvironmentFree(env);

    return EXIT_SUCCESS;
}
