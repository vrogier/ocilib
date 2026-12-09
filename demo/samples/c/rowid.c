#include "ocilib.h"

/* requires script demo/samples/sql/products.sql */

void err_handler(void *ctx, OCI_Error *err)
{
    (void)ctx;

    printf("%s\n", OCI_ErrorGetString(err));
}

int main(void)
{

    char rowid[OCI_SIZE_ROWID + 1] = "";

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

    OCI_ConnectionImmediate(cn, "select rowid from products where code = 1", OCI_ARG_TEXT, rowid);

    OCI_StatementPrepare(st, "select code, name, rowid from products where rowid = :id");
    OCI_StatementBindString(st, ":id", rowid, (OCI_UInt32) strlen(rowid), OCI_BDM_IN);
    OCI_StatementExecutePrepared(st);
    OCI_Resultset * rs = OCI_StatementGetResultset(st);
    OCI_ResultsetFetchNext(rs);
    printf("code [%d], name [%s], rowid [%s]", OCI_ResultsetGetInt32(rs, 0), OCI_ResultsetGetString(rs, 1), OCI_ResultsetGetString(rs, 2));

    OCI_StatementFree(st);
    OCI_ConnectionFree(cn);
    OCI_AuthInfoFree(auth);
    OCI_EnvironmentFree(env);

    return EXIT_SUCCESS;
}
