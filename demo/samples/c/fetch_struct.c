#include "ocilib.h"

/* requires script demo/samples/sql/products.sql */

typedef struct product_t
{
    OCI_Int32 code;
    char     *name;
} product_t;

typedef struct product_ind_t
{
    OCI_Boolean code;
    OCI_Boolean name;
} product_ind_t;

void err_handler(void *ctx, OCI_Error *err)
{
    (void)ctx;

    printf("%s\n", OCI_ErrorGetString(err));
}

int main(void)
{

    product_t     prd;
    product_ind_t ind;

    OCI_Int32 i = 0;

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

    OCI_StatementExecute(st, "select * from products");

    OCI_Resultset * rs = OCI_StatementGetResultset(st);

    OCI_ResultsetSetStructNumericType(rs, 0, OCI_NUM_INT32);

    while (OCI_ResultsetFetchNext(rs))
    {
        OCI_ResultsetGetStruct(rs, &prd, &ind);

        printf("row #%d           \n"
               "                     \n"
               "...prd.code     : %d \n"
               "...prd.name     : %s \n"
               "                     \n",
               ++i, prd.code, prd.name);
    }

    printf("\n\n%llu row(s) fetched\n", OCI_ResultsetGetRowCount(rs));

    OCI_StatementFree(st);
    OCI_ConnectionFree(cn);
    OCI_AuthInfoFree(auth);
    OCI_EnvironmentFree(env);

    return EXIT_SUCCESS;
}
