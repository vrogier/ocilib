#include "ocilib.h"

/* requires script demo/samples/sql/super_types.sql */

void err_handler(void *ctx, OCI_Error *err)
{
    (void)ctx;

    printf("%s\n", OCI_ErrorGetString(err));
}

int main(void)
{

    char     buffer[512];
    OCI_Size size = sizeof(buffer) / sizeof(buffer[0]);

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

    OCI_Object * racing_car = OCI_ObjectCreate(OCI_TypeInfoGet(cn, "racing_car_type", OCI_TIF_TYPE));

    OCI_StatementPrepare(st, "begin :obj := racing_car_type(1,'Formula1', 123456789, 300); end;");
    OCI_StatementBindObject(st, "obj", racing_car, OCI_BDM_OUT);
    OCI_StatementExecutePrepared(st);
    OCI_ObjectToText(racing_car, buffer, &size);
    printf("Object => %s\n", buffer);

    OCI_TypeInfo * racing_car_type_inf = OCI_ObjectGetTypeInfo(racing_car);
    OCI_TypeInfo * car_type_inf        = OCI_TypeInfoGetSuperType(racing_car_type_inf);
    OCI_TypeInfo * vehicule_type_inf   = OCI_TypeInfoGetSuperType(car_type_inf);

    printf("Is type '%s' final => %d\n", OCI_TypeInfoGetName(racing_car_type_inf), OCI_TypeInfoIsFinalType(racing_car_type_inf));
    printf("Is type '%s' final => %d\n", OCI_TypeInfoGetName(car_type_inf), OCI_TypeInfoIsFinalType(car_type_inf));
    printf("Is type '%s' final => %d\n", OCI_TypeInfoGetName(vehicule_type_inf), OCI_TypeInfoIsFinalType(vehicule_type_inf));

    OCI_ObjectFree(racing_car);
    OCI_StatementFree(st);
    OCI_ConnectionFree(cn);

    OCI_AuthInfoFree(auth);
    OCI_EnvironmentFree(env);

    return EXIT_SUCCESS;
}
