#include "ocilib.h"

#define SIZE_STR 260

void err_handler(void *ctx, OCI_Error *err)
{
    (void)ctx;

    printf("%s\n", OCI_ErrorGetString(err));
}

int main(void)
{
    OCI_Date *d1, *d2;

    char     str[SIZE_STR + 1];
    OCI_Size len;

    OCI_Environment *env = OCI_EnvironmentCreate(err_handler, NULL, NULL, OCI_ENV_DEFAULT);

    if (!env)
    {
        return EXIT_FAILURE;
    }

    d1 = OCI_DateCreate(env);
    d2 = OCI_DateCreate(env);

    strcpy(str, "13041978 20:20:12");

    OCI_DateFromText(d1, str, "DDMMYYYY HH24:MI:SS");
    len = SIZE_STR;
    OCI_DateToText(d1, "DD/MM/YYYY HH24:MI:SS", str, &len);
    printf("\nDate is %s\n", str);

    OCI_DateSysDate(d1);
    len = SIZE_STR;
    OCI_DateToText(d1, "DD/MM/YYYY HH24:MI:SS", str, &len);
    printf("\nSysdate is %s\n", str);

    OCI_DateAddDays(d1, 5);
    OCI_DateAddMonths(d1, 2);
    len = SIZE_STR;
    OCI_DateToText(d1, "DD/MM/YYYY HH24:MI:SS", str, &len);
    printf("\nDate + 5 days and 2 months is %s\n", str);

    OCI_DateCopy(d2, d1);
    OCI_DateLastDay(d1);
    len = SIZE_STR;
    OCI_DateToText(d1, "DD/MM/YYYY HH24:MI:SS", str, &len);
    printf("\nLast day of the month : %s\n", str);

    printf("\nNumber of days until the end of the months : %i\n", OCI_DateDaysBetween(d1, d2));

    OCI_DateFree(d1);
    OCI_DateFree(d2);

    OCI_EnvironmentFree(env);

    return EXIT_SUCCESS;
}
