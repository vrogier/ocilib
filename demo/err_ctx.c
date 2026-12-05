#include "ocilib.h"

int main(void)
{

    OCI_Environment *env = OCI_EnvironmentCreate(NULL, NULL, NULL, OCI_ENV_DEFAULT);

    if (!env)
    {
        return EXIT_FAILURE;
    }

    OCI_AuthInfo *auth = OCI_AuthInfoCreate(env);
    OCI_AuthInfoSetCredentials(auth, "wrong_usr", "wrong_pwd");

    OCI_Connection * cn = OCI_ConnectionCreate(auth, "db");

    if (cn == NULL)
    {
        OCI_Error *err = OCI_GetLastError();

        printf("errcode %d, errmsg %s", OCI_ErrorGetCode(err), OCI_ErrorGetString(err));
    }

    OCI_AuthInfoFree(auth);
    OCI_EnvironmentFree(env);

    return EXIT_SUCCESS;
}
