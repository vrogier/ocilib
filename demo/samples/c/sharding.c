#include "ocilib.h"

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

    /* build a composite sharding key: NUMBER column + VARCHAR2 column */

    OCI_ShardingKey *skey = OCI_ShardingKeyCreate(env);
    OCI_Number      *num  = OCI_NumberCreate(env);
    OCI_NumberSetValue(num, OCI_NUM_INT32, &(int){42});

    OCI_ShardingKeyAddNumber(skey, num);
    OCI_ShardingKeyAddString(skey, OCI_TEXT("GOLD"));

    /* build a super sharding key (shard group) */

    OCI_ShardingKey *sskey = OCI_ShardingKeyCreate(env);
    OCI_ShardingKeyAddString(sskey, OCI_TEXT("EUROPE"));

    printf("sharding key (base64)       : %s\n", OCI_ShardingKeyToText(skey));
    printf("super sharding key (base64) : %s\n", OCI_ShardingKeyToText(sskey));

    /* on a non-sharded database the keys are accepted and a regular
       connection is established */

    OCI_AuthInfo *auth = OCI_AuthInfoCreate(env);
    OCI_AuthInfoSetCredentials(auth, usr, pwd);
    OCI_AuthInfoSetShardingKeys(auth, skey, sskey);

    OCI_Connection *cn = OCI_ConnectionCreate(auth, db);

    if (cn)
    {
        OCI_Statement *st = OCI_StatementCreate(cn);
        OCI_StatementExecute(st, OCI_TEXT("select cust_id, name, region from customers where rownum <= 5"));

        OCI_Resultset *rs = OCI_StatementGetResultset(st);
        while (OCI_ResultsetFetchNext(rs))
        {
            printf("cust_id=%s name=%s region=%s\n",
                   OCI_ResultsetGetString(rs, 0), OCI_ResultsetGetString(rs, 1), OCI_ResultsetGetString(rs, 2));
        }

        OCI_StatementFree(st);
        OCI_ConnectionFree(cn);
    }

    OCI_NumberFree(num);
    OCI_ShardingKeyFree(sskey);
    OCI_ShardingKeyFree(skey);
    OCI_AuthInfoFree(auth);
    OCI_EnvironmentFree(env);

    return EXIT_SUCCESS;
}
