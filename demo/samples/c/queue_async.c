#include "ocilib.h"

/* requires script demo/samples/sql/queue.sql */

void err_handler(void *ctx, OCI_Error *err)
{
    (void)ctx;

    printf("%s\n", OCI_ErrorGetString(err));
}

void on_message(void *ctx, OCI_Dequeue *deq)
{
    (void)ctx;

    OCI_Message *msg = OCI_DequeueGet(deq);
    OCI_Object  *obj = OCI_MessageGetObject(msg);

    printf("Consumer %s - MSG '%s' => %s\n", OCI_DequeueGetConsumer(deq), OCI_ObjectGetString(obj, "TITLE"), OCI_ObjectGetString(obj, "CONTENT"));
}

int main(void)
{
    OCI_Agent *agents[2];

    OCI_Environment *env = OCI_EnvironmentCreate(err_handler, NULL, NULL, OCI_ENV_DEFAULT | OCI_ENV_EVENTS);

    if (!env)
    {
        return EXIT_FAILURE;
    }

    const char *db  = getenv("OCILIB_DEMO_DB");
    const char *usr = getenv("OCILIB_DEMO_USR");
    const char *pwd = getenv("OCILIB_DEMO_PWD");

    OCI_AuthInfo *auth = OCI_AuthInfoCreate(env);
    OCI_AuthInfoSetCredentials(auth, usr, pwd);

    OCI_Connection * con = OCI_ConnectionCreate(auth, db);

    OCI_QueueTableCreate(con, "message_queue_table", "message_t", NULL, NULL, TRUE, OCI_AGM_NONE, NULL,  0, 0, NULL);
    OCI_QueueCreate(con, "message_queue", "message_queue_table", OCI_AQT_NORMAL, 0, 0, 0, FALSE, NULL);
    OCI_QueueStart(con, "message_queue", TRUE, TRUE);

    OCI_TypeInfo * inf = OCI_TypeInfoGet(con, "message_t", OCI_TIF_TYPE);

    OCI_Enqueue * enq  = OCI_EnqueueCreate(inf, "message_queue");
    OCI_Dequeue * deq1 = OCI_DequeueCreate(inf, "message_queue");
    OCI_Dequeue * deq2 = OCI_DequeueCreate(inf, "message_queue");

    agents[0] = OCI_AgentCreate(con, "C1", NULL);
    agents[1] = OCI_AgentCreate(con, "C2", NULL);

    OCI_DequeueSetConsumer(deq1, "C1");
    OCI_DequeueSetNavigation(deq1, OCI_ADN_FIRST_MSG);
    OCI_DequeueSetVisibility(deq1, OCI_AMV_IMMEDIATE);

    OCI_DequeueSetConsumer(deq2, "C2");
    OCI_DequeueSetNavigation(deq2, OCI_ADN_FIRST_MSG);
    OCI_DequeueSetVisibility(deq2, OCI_AMV_IMMEDIATE);

    OCI_EnvironmentSetSubscriptionPort(env, 9998);

    {
        OCI_Dequeue *deqs[2] = { deq1, deq2 };
        OCI_DequeueSubscribe(con, deqs, 2, 0, on_message, NULL);
    }

    OCI_Message * msg = OCI_MessageCreate(inf);
    OCI_Object  * obj = OCI_ObjectCreate(inf);

    OCI_ObjectSetString(obj, "title", "NEXT MEETING");
    OCI_ObjectSetString(obj, "content", "12:00 PM IN STARBUCKS");

    OCI_MessageSetObject(msg, obj);
    OCI_MessageSetConsumers(msg, agents, 2);

    OCI_EnqueuePut(enq, msg);

    OCI_MessageFree(msg);
    OCI_ObjectFree(obj);

    OCI_ConnectionCommit(con);

    printf("Wait for messages to be delivered and a press a key....\n\n");
    getchar();

    OCI_DequeueUnsubscribe(deq1);
    OCI_DequeueUnsubscribe(deq2);

    OCI_AgentFree(agents[0]);
    OCI_AgentFree(agents[1]);
    OCI_EnqueueFree(enq);
    OCI_DequeueFree(deq1);
    OCI_DequeueFree(deq2);

    OCI_QueueStop(con, "message_queue", TRUE, TRUE, FALSE);
    OCI_QueueDrop(con, "message_queue");
    OCI_QueueTableDrop(con, "message_queue_table", TRUE);

    OCI_ConnectionFree(con);

    OCI_AuthInfoFree(auth);
    OCI_EnvironmentFree(env);

    return EXIT_SUCCESS;
}
