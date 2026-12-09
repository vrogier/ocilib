#include "ocilib.h"

/* requires script demo/samples/sql/products.sql */

void err_handler(void *ctx, OCI_Error *err)
{
    (void)ctx;

    printf("%s\n", OCI_ErrorGetString(err));
}

int main(void)
{

    char name[50];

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

    /* sql format with params ----------------------------------------------- */

    OCI_Int32 code = 1;
    OCI_StatementExecuteFormat(st, "select name from products where code = %i", code);

    OCI_Resultset * rs = OCI_StatementGetResultset(st);
    while (OCI_ResultsetFetchNext(rs))
    {
        printf("article : %s\n", OCI_ResultsetGetString(rs, 0));
    }

    /* sql immediate (parse, exec, one fetch) ------------------------------- */

    OCI_ConnectionImmediate(cn, "select name from products where code = 2", OCI_ARG_TEXT, name);
    printf("article : %s\n", name);

    /* sql immediate (parse, exec, one fetch) with params ------------------- */

    code = 1;
    OCI_ConnectionImmediateFormat(cn, "select name from products where code = %i", code, OCI_ARG_TEXT, name);
    printf("article : %s\n", name);

    OCI_StatementFree(st);
    OCI_ConnectionFree(cn);
    OCI_AuthInfoFree(auth);
    OCI_EnvironmentFree(env);

    return EXIT_SUCCESS;
}
