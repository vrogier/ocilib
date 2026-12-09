#include "ocilib.h"

/* requires script demo/samples/sql/products.sql */

#define ARRAY_SIZE 1000
#define STRING_SIZE 20

void err_handler(void *ctx, OCI_Error *err)
{
    (void)ctx;

    printf("%s\n", OCI_ErrorGetString(err));
}

int main(void)
{

    OCI_Int32 tab_int[ARRAY_SIZE];
    char      tab_str[ARRAY_SIZE][STRING_SIZE+1];

    OCI_Int32 i;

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

    OCI_StatementPrepare(st, "insert into products values(:i, :s)");
    OCI_StatementBindArraySetSize(st, ARRAY_SIZE);
    OCI_StatementBindInt32Array(st, ":i", (OCI_Int32*)tab_int, 0, OCI_BDM_IN);
    OCI_StatementBindStringArray(st, ":s", (char*)tab_str, STRING_SIZE, 0, OCI_BDM_IN);

    for (i = 0; i < ARRAY_SIZE; i++)
    {
        tab_int[i] = i + 1;
        sprintf(tab_str[i], "Name %d", i + 1);
    }

    if (!OCI_StatementExecutePrepared(st))
    {
        printf("Number of DML array errors : %d\n", OCI_StatementGetBatchErrorCount(st));

        OCI_Error * err = OCI_StatementGetBatchError(st);

        while (err)
        {
            printf("Error at row %d : %s\n", OCI_ErrorGetRow(err), OCI_ErrorGetString(err));

            err = OCI_StatementGetBatchError(st);
        }
    }

    printf("row inserted : %llu\n", OCI_StatementGetAffectedRows(st));

    OCI_StatementFree(st);
    OCI_ConnectionFree(cn);
    OCI_AuthInfoFree(auth);
    OCI_EnvironmentFree(env);

    return EXIT_SUCCESS;
}
