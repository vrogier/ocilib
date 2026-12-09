#include "ocilib.h"

/* requires script demo/samples/sql/reference.sql */

#define SIZE_STR 100

void err_handler(void *ctx, OCI_Error *err)
{
    (void)ctx;

    printf("%s\n", OCI_ErrorGetString(err));
}

void dump_ref(OCI_Reference *ref)
{
    char     data[SIZE_STR + 1];
    OCI_Size len;

    /* print ref hexadecimal value */

    len = SIZE_STR;
    OCI_ReferenceToText(ref, data, &len);
    printf("...Ref Hex value : %s\n", data);

    /* get object from ref */

    OCI_Object * vendor = OCI_ReferenceGetObject(ref);

    /* print object values */

    printf("...%i - %s\n", OCI_ObjectGetInt32(vendor, "code"), OCI_ObjectGetString(vendor, "name"));
}

int main(void)
{
    OCI_Reference *ref;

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

    OCI_StatementExecute(st, "select ref(v) from vendors v");
    OCI_Resultset * rs = OCI_StatementGetResultset(st);

    printf("\n\n=> fetch refs from object table\n\n");

    while (OCI_ResultsetFetchNext(rs))
    {
        dump_ref(OCI_ResultsetGetReference(rs, 0));
    }

    printf("\n\n=> bind a local ref object to a PL/SQL statement\n\n");

    ref = OCI_ReferenceCreate(OCI_TypeInfoGet(cn, "vendor_t", OCI_TIF_TYPE));

    OCI_StatementPrepare(st, "begin select ref(v) into :vendor from vendors v where v.code = 1; end; ");

    OCI_StatementBindReference(st, ":vendor", ref, OCI_BDM_OUT);
    OCI_StatementExecutePrepared(st);

    dump_ref(ref);

    OCI_ReferenceFree(ref);
    OCI_StatementFree(st);
    OCI_ConnectionFree(cn);
    OCI_AuthInfoFree(auth);
    OCI_EnvironmentFree(env);

    return EXIT_SUCCESS;
}
