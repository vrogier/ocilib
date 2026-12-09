#include "ocilib.h"

/* requires script demo/samples/sql/products.sql */

void err_handler(void *ctx, OCI_Error *err)
{
    (void)ctx;

    printf("%s\n", OCI_ErrorGetString(err));
}

int main(void)
{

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

    /* prepare and execute in 2 steps */

    OCI_StatementPrepare(st, "delete from products where code = 1");
    OCI_StatementExecutePrepared(st);
    printf("%llu row deleted\n", OCI_StatementGetAffectedRows(st));

    /* prepare/execute in 1 step */

    OCI_StatementExecute(st, "delete from products where code = 2");
    printf("%llu row deleted\n", OCI_StatementGetAffectedRows(st));

    OCI_ConnectionCommit(cn);
    OCI_StatementFree(st);
    OCI_ConnectionFree(cn);
    OCI_AuthInfoFree(auth);
    OCI_EnvironmentFree(env);

    return EXIT_SUCCESS;
}
