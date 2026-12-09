#include "ocilib.h"

void err_handler(void *ctx, OCI_Error *err)
{
    (void)ctx;

    printf("%s\n", OCI_ErrorGetString(err));
}

int main(void)
{
    OCI_Environment *env = OCI_EnvironmentCreate(err_handler, NULL, NULL, OCI_ENV_DEFAULT);

    OCI_AuthInfo *auth = OCI_AuthInfoCreate(env);
    OCI_AuthInfoSetCredentials(auth, "sys_usr", "sys_pwd");
    OCI_AuthInfoSetSessionMode(auth, OCI_SESSION_SYSDBA | OCI_SESSION_PRELIM_AUTH);

    /* start remote instance */

    OCI_DatabaseStartup(env,
                        auth,
                        "db",
                        OCI_DB_SPM_FULL,
                        OCI_DB_SPF_FORCE,
                        NULL);

    /* shutdown remote instance */

    OCI_DatabaseShutdown(env,
                         auth,
                         "db",
                         OCI_DB_SDM_FULL,
                         OCI_DB_SDF_ABORT);

    OCI_AuthInfoFree(auth);
    OCI_EnvironmentFree(env);

    return EXIT_SUCCESS;
}
