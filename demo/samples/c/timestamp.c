#include "ocilib.h"

void err_handler(void *ctx, OCI_Error *err)
{
    (void)ctx;

    printf("%s\n", OCI_ErrorGetString(err));
}

#define SIZE_STR 260

int main(void)
{

    char     str[SIZE_STR + 1];
    OCI_Size len;

    OCI_Environment *env = OCI_EnvironmentCreate(err_handler, NULL, NULL, OCI_ENV_DEFAULT);

    if (!env)
    {
        return EXIT_FAILURE;
    }

    OCI_Timestamp * tm  = OCI_TimestampCreate(env, OCI_TIMESTAMP);
    OCI_Interval  * itv = OCI_IntervalCreate(env, OCI_INTERVAL_DS);

    OCI_TimestampSysTimestamp(tm);
    len = SIZE_STR;
    OCI_TimestampToText(tm, "DD/MM/YYYY HH24:MI:SS:FF3", 3, str, &len);
    printf("%s\n", str);

    OCI_IntervalSetDaySecond(itv, 1, 1, 1, 1, 0);
    len = SIZE_STR;
    OCI_IntervalToText(itv, 10, 10, str, &len);
    printf("%s\n", str);

    OCI_TimestampIntervalAdd(tm, itv);
    len = SIZE_STR;
    OCI_TimestampToText(tm, "DD/MM/YYYY HH24:MI:SS:FF3", 3, str, &len);
    printf("%s\n", str);

    OCI_TimestampFree(tm);
    OCI_IntervalFree(itv);
    OCI_EnvironmentFree(env);

    return EXIT_SUCCESS;
}
