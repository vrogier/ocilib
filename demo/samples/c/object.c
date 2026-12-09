#include "ocilib.h"

/* requires script demo/samples/sql/object.sql */

void err_handler(void *ctx, OCI_Error *err)
{
    (void)ctx;

    printf("%s\n", OCI_ErrorGetString(err));
}

int main(void)
{
    OCI_Object *sale, *vendor;
    OCI_Date   *date;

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
    date = OCI_DateCreate(env);

    OCI_DateSysDate(date);

    vendor = OCI_ObjectCreate(OCI_TypeInfoGet(cn, "t_vendor", OCI_TIF_TYPE));
    OCI_ObjectSetInt32(vendor, "CODE", 134);
    OCI_ObjectSetString(vendor, "NAME", "JOHN SMITH");

    sale = OCI_ObjectCreate(OCI_TypeInfoGet(cn, "t_sale", OCI_TIF_TYPE));

    OCI_ObjectSetInt32(sale, "CODE", 1);
    OCI_ObjectSetDouble(sale, "PRICE", 12.99);
    OCI_ObjectSetString(sale, "NAME", "USB KEY 2go");
    OCI_ObjectSetString(sale, "REF", "A56547WSAA");
    OCI_ObjectSetObject(sale, "VENDOR", vendor);
    OCI_ObjectSetDate(sale, "DATE_SALE", date);
    OCI_DateFree(date);

    OCI_StatementPrepare(st, "insert into sales values(:sale)");
    OCI_StatementBindObject(st, ":sale", sale, OCI_BDM_IN);
    OCI_StatementExecutePrepared(st);

    printf("\n%llu row(s) inserted\n", OCI_StatementGetAffectedRows(st));

    OCI_ObjectFree(sale);
    OCI_ObjectFree(vendor);

    OCI_StatementExecute(st, "select * from sales");
    OCI_Resultset * rs = OCI_StatementGetResultset(st);
    while (OCI_ResultsetFetchNext(rs))
    {
        sale   = OCI_ResultsetGetObject(rs, 0);
        vendor = OCI_ObjectGetObject(sale, "VENDOR");

        printf("Sale %d - %s vendor %s\n", OCI_ObjectGetInt32(sale, "CODE"), OCI_ObjectGetString(sale, "NAME"), OCI_ObjectGetString(vendor, "NAME"));
    }

    OCI_StatementFree(st);
    OCI_ConnectionFree(cn);
    OCI_AuthInfoFree(auth);
    OCI_EnvironmentFree(env);

    return EXIT_SUCCESS;
}
