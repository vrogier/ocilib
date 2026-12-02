/*
 * OCILIB - C Driver for Oracle (C Wrapper for Oracle OCI)
 *
 * Website: http://www.ocilib.net
 *
 * Copyright (c) 2007-2026 Vincent ROGIER <vince.rogier@gmail.com>
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include "dequeue.h"

#include "agent.h"
#include "callback.h"
#include "json.h"
#include "macros.h"
#include "memory.h"
#include "message.h"
#include "object.h"
#include "stringutils.h"
#include "typeinfo.h"

static void OcilibSubscribeCheckpoint(int n)
{
    fprintf(stderr, "SUBCP%02d", n);
    fputc(10, stderr);
    fflush(stderr);
}

static const OCI_UInt32 NavigationModeValues[] =
{
    OCI_ADN_FIRST_MSG,
    OCI_ADN_NEXT_MSG,
    OCI_ADN_NEXT_TRANSACTION
};

static const OCI_UInt32 VisibilityModeValues[] =
{
    OCI_AMV_IMMEDIATE,
    OCI_AMV_ON_COMMIT
};

static const OCI_UInt32 OcilibDequeueModeValues[]=
{
    OCI_ADM_BROWSE,
    OCI_ADM_LOCKED,
    OCI_ADM_REMOVE,
    OCI_ADM_REMOVE_NODATA
};

/* --------------------------------------------------------------------------------------------- *
 * OcilibDequeueCreate
 * --------------------------------------------------------------------------------------------- */

OCI_Dequeue * OcilibDequeueCreate
(
    OCI_TypeInfo   *typinf,
    const OCI_Char *name
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Dequeue*, NULL,
        /* context */ OCI_IPC_TYPE_INFO, typinf
    );

    OCI_Dequeue* dequeue = NULL;

    CHECK_PTR(OCI_IPC_TYPE_INFO, typinf);
    CHECK_PTR(OCI_IPC_STRING,    name);

    /* allocate dequeue structure */

    ALLOC_HANDLE(OCI_IPC_DEQUEUE, dequeue);

    dequeue->typinf = typinf;
    dequeue->name   = OcilibStringDuplicate(dequeue->typinf->con->env, name, 0);

    /* allocate dequeue options descriptor */

    CHECK(OcilibMemoryAllocDescriptor(dequeue->typinf->con->env,
                                      (dvoid *)dequeue->typinf->con->env->handle,
                                      (dvoid **)&dequeue->handle,
                                      OCI_DTYPE_AQDEQ_OPTIONS));

    /* create local message for OCI_DequeueGet() */

    dequeue->msg = OcilibMessageCreate(dequeue->typinf);
    CHECK_NULL(dequeue->msg);

    CLEANUP_AND_EXIT_FUNC
    (
        if (FAILURE && NULL != dequeue)
        {
            OcilibDequeueFree(dequeue);
            dequeue = NULL;
        }

        SET_RETVAL(dequeue);
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibDequeueFree
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibDequeueFree
(
    OCI_Dequeue *dequeue
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_DEQUEUE, dequeue
    );

    CHECK_PTR(OCI_IPC_DEQUEUE, dequeue);

    /* Unsubscribe notification if needed. This is best effort, consistently
       with subscription disposal: destruction must still release local resources
       when the server-side unregistration cannot be performed */

    if (NULL != dequeue->subhp)
    {
        OcilibDequeueUnsubscribe(dequeue);
    }

    /* free local message  */

    if (NULL != dequeue->msg)
    {
        OcilibMessageFree(dequeue->msg);
    }

    /* free local agent  */

    if (NULL != dequeue->agent)
    {
        OcilibAgentFree(dequeue->agent);
    }

    /* free OCI descriptor */

    OcilibMemoryFreeDescriptor(dequeue->typinf->con->env, (dvoid*)dequeue->handle, OCI_DTYPE_AQDEQ_OPTIONS);

    /* free data  */

    OcilibErrorResetSource(NULL, dequeue);

    FREE(dequeue->name);
    FREE(dequeue->pattern);
    FREE(dequeue->consumer);
    FREE(dequeue->agent_list);
    FREE(dequeue);

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibDequeueListen
 * --------------------------------------------------------------------------------------------- */

OCI_Agent * OcilibDequeueListen
(
    OCI_Dequeue *dequeue,
    OCI_Int32    timeout
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Agent*, NULL,
        /* context */ OCI_IPC_DEQUEUE, dequeue
    );

    CHECK_PTR(OCI_IPC_DEQUEUE, dequeue);

    /* listen only if OCI_DequeueSetAgentList has been called */

    CHECK_NULL(dequeue->agent_list);

    sword ret  = OCI_SUCCESS;
    sb4   code = OCI_SUCCESS;

    OCIAQAgent *handle = NULL;

    OCI_CALL(ret, OCIAQListen, dequeue->typinf->con->handle, dequeue->typinf->con->err,
             dequeue->agent_list, (ub4) dequeue->agent_count,
             (sb4) timeout, &handle, OCI_DEFAULT);

    /* check returned error code */

    if (OCI_ERROR == ret)
    {
        OCI_ERROR_GET(dequeue->typinf->con->err, &code, NULL, 0);

        /* raise error only if the call has not been timed out */

        if (OCI_ERR_AQ_LISTEN_TIMEOUT != code)
        {
            THROW(OcilibExceptionOCI, dequeue->typinf->con->err, ret);
        }
    }

    /* initialize local agent object */

    OCI_Agent* agent = NULL;

    if (NULL != handle && OCI_SUCCESSFUL(ret))
    {
        dequeue->agent= OcilibAgentInitialize(dequeue->typinf->con,
                                              dequeue->agent, handle,
                                              NULL, NULL);

        CHECK_NULL(dequeue->agent);

        agent = dequeue->agent;
    }

    SET_RETVAL(agent);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibDequeueGetMessage
 * --------------------------------------------------------------------------------------------- */

OCI_Message * OcilibDequeueGetMessage
(
    OCI_Dequeue *dequeue
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Message*, NULL,
        /* context */ OCI_IPC_DEQUEUE, dequeue
    );

    sword ret   = OCI_ERROR;
    void *p_ind = NULL;

    dbtext * dbstr = NULL;

    char* mbcs_queue_name = NULL;

    CHECK_PTR(OCI_IPC_DEQUEUE, dequeue);

    /* reset message */

    CHECK(OcilibMessageReset(dequeue->msg));

    /* dequeue message */

    dbstr = (dbtext *) (dequeue->name);

    if (OcilibTypeInfoIsObject(dequeue->typinf) && NULL != dequeue->msg->obj)
    {
        p_ind = dequeue->msg->obj->tab_ind;
    }
    else
    {
        if (OcilibTypeInfoIsJson(dequeue->typinf) && NULL != dequeue->msg->json)
        {
            dequeue->msg->payload = dequeue->msg->json->handle;
            dequeue->msg->ind     = OCI_IND_NOTNULL;
        }

        p_ind = &dequeue->msg->ind;
    }

    /* OCIAQDeq() parameter  'queue_name' is supposed to be either MBCS or UTF16 depending on the
    * environment. It appears that whatever mode is used, OCIAQDeq() only takes MBCS strings !
    * Oracle might fix this issue at some point.
    * Thus let's try to handle oracle future version fixing this issue.
    * Make a first attempt using the correct way.
    * If an error is reported let's try again using an MBCS string.
    */

#ifdef OCI_CHARSET_WIDE
    const OCI_Size attempt_max = 2;
#else
    const OCI_Size attempt_max = 1;
#endif

    OCI_Size attempt_count = 0;

    while (OCI_ERROR == ret && ++attempt_count <= attempt_max)
    {
        void* name = attempt_count == 1 ? (void*)dbstr : (void*) mbcs_queue_name;

        OCI_CALL(ret, OCIAQDeq, dequeue->typinf->con->handle, dequeue->typinf->con->err,
                 (OraText *)name, dequeue->handle, dequeue->msg->handle,
                 dequeue->typinf->handle, &dequeue->msg->payload,
                 (void **) &p_ind, &dequeue->msg->id, OCI_DEFAULT);

        /* check returned error code */

        if (OCI_ERROR == ret)
        {
            sb4 code = 0;

            OCI_ERROR_GET(dequeue->typinf->con->err, &code, NULL, 0);

#ifdef OCI_CHARSET_WIDE

            if (dbstr == name && (OCI_ERR_AQ_QUEUE_NAME_INVALID == code ||
                                  OCI_ERR_AQ_QUEUE_NOT_EXIST == code))
            {
                /* non valid queue name in UTF16 mode, we have an Oracle client with OCIAQDeq()
                 * accepting only MBCS strings.* Let's try again with an MBCS string for queue name
                 */

                const OCI_Size len = ostrlen(dequeue->name);
                mbcs_queue_name = OcilibMemoryAlloc(dequeue->typinf->con->env, OCI_IPC_STRING, sizeof(char), len + 1, FALSE);
                OcilibStringNativeToMbcs(dequeue->name, mbcs_queue_name, len);
            }
            else

#endif
            /* raise error only if the call has not been timed out */

            if (OCI_ERR_AQ_DEQUEUE_TIMEOUT != code)
            {
                THROW(OcilibExceptionOCI, dequeue->typinf->con->err, ret);
            }
        }
    }

    /* reset message */

    OCI_Message* msg = NULL;

    if (OCI_SUCCESSFUL(ret))
    {
        msg = dequeue->msg;

        /* get payload */

        if (OcilibTypeInfoIsJson(dequeue->typinf))
        {
            if (OCI_ADM_REMOVE_NODATA != OcilibDequeueGetMode(dequeue))
            {
                dequeue->msg->ind  = OCI_IND_NOTNULL;
                dequeue->msg->json = OcilibJsonInitialize
                                     (
                                         dequeue->typinf->con,
                                         dequeue->msg->json,
                                         (OCI_JS_HANDLE *) dequeue->msg->payload
                                     );

                CHECK_NULL(dequeue->msg->json);
            }
            else
            {
                dequeue->msg->ind = OCI_IND_NULL;
            }
        }
        else if (p_ind && (OCI_IND_NULL != (*(OCIInd *) p_ind)))
        {
            dequeue->msg->ind = *(OCIInd *) p_ind;

            if (OcilibTypeInfoIsObject(dequeue->typinf))
            {
                dequeue->msg->obj = OcilibObjectInitialize
                                    (
                                        dequeue->typinf->con,
                                        (OCI_Object*)dequeue->msg->obj,
                                        dequeue->msg->payload,
                                        dequeue->typinf,
                                        NULL, -1, TRUE
                                    );

                CHECK_NULL(dequeue->msg->obj);
            }
        }
    }

    SET_RETVAL(msg);

    CLEANUP_AND_EXIT_FUNC
    (

        FREE(mbcs_queue_name);
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibDequeueGetConsumerName
 * --------------------------------------------------------------------------------------------- */

const OCI_Char * OcilibDequeueGetConsumer
(
    OCI_Dequeue *dequeue
)
{
    ENTER_FUNC
    (
        /* returns */ const OCI_Char*, NULL,
        /* context */ OCI_IPC_DEQUEUE, dequeue
    );

    CHECK_PTR(OCI_IPC_DEQUEUE, dequeue);

    if (NULL == dequeue->consumer)
    {
        OCI_UInt32 size = 0;

        CHECK(OcilibStringGetAttribute(dequeue->typinf->con, dequeue->handle,
                                       OCI_DTYPE_AQDEQ_OPTIONS,
                                       OCI_ATTR_CONSUMER_NAME,
                                       &dequeue->consumer, &size));
    }

    SET_RETVAL(dequeue->consumer);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibDequeueSetConsumerName
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibDequeueSetConsumer
(
    OCI_Dequeue    *dequeue,
    const OCI_Char *consumer
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_DEQUEUE, dequeue
    );

    CHECK_PTR(OCI_IPC_DEQUEUE, dequeue);

    CHECK(OcilibStringSetAttribute(dequeue->typinf->con, dequeue->handle,
                                   OCI_DTYPE_AQDEQ_OPTIONS,
                                   OCI_ATTR_CONSUMER_NAME,
                                   &dequeue->consumer, consumer));

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibDequeueGetCorrelation
 * --------------------------------------------------------------------------------------------- */

const OCI_Char * OcilibDequeueGetCorrelation
(
    OCI_Dequeue *dequeue
)
{
    ENTER_FUNC
    (
        /* returns */ const OCI_Char*, NULL,
        /* context */ OCI_IPC_DEQUEUE, dequeue
    );

    CHECK_PTR(OCI_IPC_DEQUEUE, dequeue);

    if (NULL == dequeue->pattern)
    {
        OCI_UInt32 size = 0;

        CHECK(OcilibStringGetAttribute(dequeue->typinf->con, dequeue->handle,
                                       OCI_DTYPE_AQDEQ_OPTIONS,
                                       OCI_ATTR_CORRELATION,
                                       &dequeue->pattern, &size));
    }

    SET_RETVAL(dequeue->pattern);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibDequeueSetCorrelation
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibDequeueSetCorrelation
(
    OCI_Dequeue    *dequeue,
    const OCI_Char *pattern
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_DEQUEUE, dequeue
    );

    CHECK_PTR(OCI_IPC_DEQUEUE, dequeue);

    CHECK(OcilibStringSetAttribute(dequeue->typinf->con, dequeue->handle,
                                   OCI_DTYPE_AQDEQ_OPTIONS,
                                   OCI_ATTR_CORRELATION,
                                   &dequeue->pattern, pattern));

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibDequeueGetRelativeMsgID
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibDequeueGetRelativeMsgID
(
    OCI_Dequeue *dequeue,
    void        *id,
    OCI_UInt32  *len
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_DEQUEUE, dequeue
    );

    OCIRaw *value = NULL;

    CHECK_PTR(OCI_IPC_DEQUEUE, dequeue);
    CHECK_PTR(OCI_IPC_VOID,    id);
    CHECK_PTR(OCI_IPC_VOID,    len);

    CHECK_ATTRIB_GET
    (
        OCI_DTYPE_AQDEQ_OPTIONS, OCI_ATTR_DEQ_MSGID,
        dequeue->handle, &value, NULL,
        dequeue->typinf->con->err
    );

    if (NULL != value)
    {
        ub4 raw_len;

        OCI_CALL(raw_len, OCIRawSize, dequeue->typinf->con->env->handle, value);

        if (*len > raw_len)
        {
            *len = raw_len;
        }

        oratext *rawptr;

        OCI_CALL(rawptr, OCIRawPtr, dequeue->typinf->con->env->handle, value);

        CHECK_NULL(rawptr);

        memcpy(id, rawptr, (OCI_Size) (*len));
    }
    else
    {
        *len = 0;
    }

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibDequeueSetRelativeMsgID
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibDequeueSetRelativeMsgID
(
    OCI_Dequeue *dequeue,
    const void  *id,
    OCI_UInt32   len
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_DEQUEUE, dequeue
    );

    OCIRaw *value = NULL;

    CHECK_PTR(OCI_IPC_DEQUEUE, dequeue);

    CHECK_OCI
    (
        dequeue->typinf->con->err,
        OCIRawAssignBytes,
        dequeue->typinf->con->env->handle, dequeue->typinf->con->err,
        (ub1*) id, (ub4) len, (OCIRaw **) &value
    );

    CHECK_ATTRIB_SET
    (
        OCI_DTYPE_AQDEQ_OPTIONS, OCI_ATTR_DEQ_MSGID,
        dequeue->handle, &value, 0,
        dequeue->typinf->con->err
    );

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibDequeueGetVisibility
 * --------------------------------------------------------------------------------------------- */

OCI_QueueVisibility OcilibDequeueGetVisibility
(
    OCI_Dequeue *dequeue
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_QueueVisibility, OCI_UNKNOWN,
        /* context */ OCI_IPC_DEQUEUE, dequeue
    );

    ub4 value = OCI_UNKNOWN;

    CHECK_PTR(OCI_IPC_DEQUEUE, dequeue);

    CHECK_ATTRIB_GET
    (
        OCI_DTYPE_AQDEQ_OPTIONS, OCI_ATTR_VISIBILITY,
        dequeue->handle, &value, NULL,
        dequeue->typinf->con->err
    );

    SET_RETVAL((OCI_UInt32)value);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibDequeueSetVisibility
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibDequeueSetVisibility
(
    OCI_Dequeue        *dequeue,
    OCI_QueueVisibility visibility
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_DEQUEUE, dequeue
    );

    ub4 value = (ub4) visibility;

    CHECK_PTR(OCI_IPC_DEQUEUE, dequeue);
    CHECK_ENUM_VALUE(visibility, VisibilityModeValues, OCI_TEXT("Visibility Mode"));

    CHECK_ATTRIB_SET
    (
        OCI_DTYPE_AQDEQ_OPTIONS, OCI_ATTR_VISIBILITY,
        dequeue->handle, &value, 0,
        dequeue->typinf->con->err
    );

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibDequeueGetMode
 * --------------------------------------------------------------------------------------------- */

OCI_DequeueMode OcilibDequeueGetMode
(
    OCI_Dequeue *dequeue
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_DequeueMode, OCI_UNKNOWN,
        /* context */ OCI_IPC_DEQUEUE, dequeue
    );

    ub4 value = OCI_UNKNOWN;

    CHECK_PTR(OCI_IPC_DEQUEUE, dequeue);

    CHECK_ATTRIB_GET
    (
        OCI_DTYPE_AQDEQ_OPTIONS, OCI_ATTR_DEQ_MODE,
        dequeue->handle, &value, NULL,
        dequeue->typinf->con->err
    );

    SET_RETVAL((OCI_DequeueMode) value);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibDequeueSetMode
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibDequeueSetMode
(
    OCI_Dequeue    *dequeue,
    OCI_DequeueMode mode
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_DEQUEUE, dequeue
    );

    ub4 value = (ub4) mode;

    CHECK_PTR(OCI_IPC_DEQUEUE, dequeue);
    CHECK_ENUM_VALUE(mode, OcilibDequeueModeValues, OCI_TEXT("Dequeue Mode"));

    CHECK_ATTRIB_SET
    (
        OCI_DTYPE_AQDEQ_OPTIONS, OCI_ATTR_DEQ_MODE,
        dequeue->handle, &value, 0,
        dequeue->typinf->con->err
    );

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibDequeueGetNavigation
 * --------------------------------------------------------------------------------------------- */

OCI_DequeueNav OcilibDequeueGetNavigation
(
    OCI_Dequeue *dequeue
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_DequeueNav, OCI_UNKNOWN,
        /* context */ OCI_IPC_DEQUEUE, dequeue
    );

    ub4 value = OCI_UNKNOWN;

    CHECK_PTR(OCI_IPC_DEQUEUE, dequeue);

    CHECK_ATTRIB_GET
    (
        OCI_DTYPE_AQDEQ_OPTIONS, OCI_ATTR_NAVIGATION,
        dequeue->handle, &value, NULL,
        dequeue->typinf->con->err
    );

    SET_RETVAL((OCI_DequeueNav) value);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibDequeueSetNavigation
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibDequeueSetNavigation
(
    OCI_Dequeue   *dequeue,
    OCI_DequeueNav position
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_DEQUEUE, dequeue
    );

    ub4 value = (ub4) position;

    CHECK_PTR(OCI_IPC_DEQUEUE, dequeue);
    CHECK_ENUM_VALUE(position, NavigationModeValues, OCI_TEXT("Navigation Mode"));

    CHECK_ATTRIB_SET
    (
        OCI_DTYPE_AQDEQ_OPTIONS, OCI_ATTR_NAVIGATION,
        dequeue->handle, &value, 0,
        dequeue->typinf->con->err
    );

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibDequeueGetWaitTime
 * --------------------------------------------------------------------------------------------- */

OCI_Int32 OcilibDequeueGetWaitTime
(
    OCI_Dequeue *dequeue
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Int32, 0,
        /* context */ OCI_IPC_DEQUEUE, dequeue
    );

    sb4 value = 0;

    CHECK_PTR(OCI_IPC_DEQUEUE, dequeue);

    CHECK_ATTRIB_GET
    (
        OCI_DTYPE_AQDEQ_OPTIONS, OCI_ATTR_WAIT,
        dequeue->handle, &value, NULL,
        dequeue->typinf->con->err
    );

    SET_RETVAL((OCI_Int32) value);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibDequeueSetWaitTime
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibDequeueSetWaitTime
(
    OCI_Dequeue *dequeue,
    OCI_Int32    timeout
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_DEQUEUE, dequeue
    );

    sb4 value = (sb4) timeout;

    CHECK_PTR(OCI_IPC_DEQUEUE, dequeue);

    CHECK_ATTRIB_SET
    (
        OCI_DTYPE_AQDEQ_OPTIONS, OCI_ATTR_WAIT,
        dequeue->handle, &value, 0,
        dequeue->typinf->con->err
    );

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibDequeueSetAgentList
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibDequeueSetAgentList
(
    OCI_Dequeue *dequeue,
    OCI_Agent  **consumers,
    OCI_UInt32   count
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_DEQUEUE, dequeue
    );

    CHECK_PTR(OCI_IPC_ENQUEUE, dequeue);

    FREE(dequeue->agent_list);

    if (NULL != consumers && count > 0)
    {
        ALLOC_DATA(OCI_IPC_ARRAY, dequeue->agent_list, count);

        for (OCI_UInt32 i = 0; i < count; i++)
        {
            dequeue->agent_list[i] = consumers[i]->handle;
        }

        dequeue->agent_count = (ub4)count;
    }

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibDequeueSubscribe
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibDequeueSubscribe
(
    OCI_Connection    * con,
    OCI_Dequeue      ** dequeues,
    OCI_UInt32          count,
    OCI_UInt32          timeout,
    OCI_AQNotifyHandler callback
)
{
    OCISubscription** subs                   = NULL;
    dbtext          * dbstr                  = NULL;
    OCI_Int32         dbsize                 = -1;
    OCI_Boolean       registration_attempted = FALSE;

    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_CONNECTION, con
    );

    CHECK_PTR(OCI_IPC_CONNECTION, con);
    CHECK_PTR(OCI_IPC_ARRAY, dequeues);
    CHECK_DATABASE_NOTIFY_ENABLED();
    CHECK_MIN(count, 1);
    OcilibSubscribeCheckpoint(1);

#if OCI_VERSION_COMPILE >= OCI_10_2

    ub4 oci_timeout  = (ub4) timeout;
    ub4 oci_protocol = OCI_SUBSCR_PROTO_OCI;
    ub4 oci_msgpres  = OCI_SUBSCR_PRES_DEFAULT;

#endif

    ub4 oci_namespace = OCI_SUBSCR_NAMESPACE_AQ;

    /* validate the complete batch before changing any dequeue state */

    for (OCI_UInt32 i = 0; i < count; i++)
    {
        OCI_Dequeue* dequeue = dequeues[i];

        CHECK_PTR(OCI_IPC_DEQUEUE, dequeue);

        if (NULL != dequeue->subhp)
        {
            THROW(OcilibExceptionInvalidCombination,
                  OCI_TEXT("a dequeue is already subscribed: unsubscribe it before subscribing it again"));
        }

        for (OCI_UInt32 j = 0; j < i; j++)
        {
            if (dequeues[j] == dequeue)
            {
                THROW(OcilibExceptionInvalidCombination,
                      OCI_TEXT("the same dequeue cannot appear more than once in a subscription batch"));
            }
        }
    }

    OcilibSubscribeCheckpoint(2);
    ALLOC_DATA(OCI_IPC_VOID, subs, count);
    OcilibSubscribeCheckpoint(3);

    /* allocate and configure all subscription handles before registering the
       batch. Handles are attached to their dequeue only after a successful
       registration, so local setup failures leave all dequeues unchanged */

    for (OCI_UInt32 i = 0; i < count; i++)
    {
        OCI_Dequeue* dequeue = dequeues[i];

        OcilibSubscribeCheckpoint(4);
        CHECK(OcilibMemoryAllocHandle(con->env,
                                      con->env->handle,
                                      (dvoid**)(void*)&subs[i],
                                      OCI_HTYPE_SUBSCRIPTION));

#if OCI_VERSION_COMPILE >= OCI_10_2

        /* set timeout */

        if (oci_timeout > 0)
        {
            CHECK_ATTRIB_SET
            (
                OCI_HTYPE_SUBSCRIPTION, OCI_ATTR_SUBSCR_TIMEOUT,
                subs[i], &oci_timeout, sizeof(oci_timeout),
                con->err
            );
        }

        /* set protocol  */

        CHECK_ATTRIB_SET
        (
            OCI_HTYPE_SUBSCRIPTION, OCI_ATTR_SUBSCR_RECPTPROTO,
            subs[i], &oci_protocol, sizeof(oci_protocol),
            con->err
        );

        /* set presentation  */

        CHECK_ATTRIB_SET
        (
            OCI_HTYPE_SUBSCRIPTION, OCI_ATTR_SUBSCR_RECPTPRES,
            subs[i], &oci_msgpres, sizeof(oci_msgpres),
            con->err
        );

#else

        OCI_NOT_USED(timeout);

#endif

        /* set name  */

        if (NULL != dequeue->name)
        {
            /* for AQ subscription, the name should be "[schema.]queue[:consumer]" */

            OCI_Char buffer[OCI_SIZE_BUFFER] = OCI_TEXT("");

            OCI_Char *str = NULL;

            OCI_Size max_chars = sizeof(buffer) / sizeof(OCI_Char) - 1;

            ostrncat(buffer, dequeue->name, max_chars);

            if (dequeue->consumer && 0 != *dequeue->consumer)
            {
                max_chars -= ostrlen(dequeue->name);
                ostrncat(buffer, OCI_TEXT(":"), max_chars);
                max_chars -= (OCI_Size)1;

                ostrncat(buffer, dequeue->consumer, max_chars);
            }

            /* queue name must be uppercase */

            for (str = buffer; *str != 0; str++)
            {
                *str = (OCI_Char) otoupper(*str);
            }

            dbstr  = (dbtext *) (buffer);
            dbsize = OcilibStringDBSize(buffer);

            OcilibSubscribeCheckpoint(6);
            CHECK_ATTRIB_SET
            (
                OCI_HTYPE_SUBSCRIPTION, OCI_ATTR_SUBSCR_NAME,
                subs[i], dbstr, dbsize,
                con->err
            );
            OcilibSubscribeCheckpoint(7);

            dbstr = NULL;
        }

        /* set namespace  */

        CHECK_ATTRIB_SET
        (
            OCI_HTYPE_SUBSCRIPTION, OCI_ATTR_SUBSCR_NAMESPACE,
            subs[i], &oci_namespace, sizeof(oci_namespace),
            con->err
        );
        OcilibSubscribeCheckpoint(8);

        /* set context pointer to dequeue structure */

        CHECK_ATTRIB_SET
        (
            OCI_HTYPE_SUBSCRIPTION, OCI_ATTR_SUBSCR_CTX,
            subs[i], dequeue, 0,
            con->err
        );
        OcilibSubscribeCheckpoint(9);

        /* On MSVC, casting a function pointer to a data pointer generates a warning.
            As there is no other way to do regarding the OCI API, let's disable this
            warning just the time to set the callback attribute to the dequeue handle */

        WARNING_DISABLE_CAST_FUNC_TYPE
        WARNING_DISABLE_PEDANTIC

        /* internal callback handler */

        CHECK_ATTRIB_SET
        (
            OCI_HTYPE_SUBSCRIPTION,
            OCI_ATTR_SUBSCR_CALLBACK,
            subs[i],
            OcilibCallbackNotifyMessages,
            0,
            con->err
        );
        OcilibSubscribeCheckpoint(10);

        WARNING_RESTORE_CAST_FUNC_TYPE
            WARNING_RESTORE_PEDANTIC
    }

    registration_attempted = TRUE;

    OcilibSubscribeCheckpoint(11);
    CHECK_OCI
    (
        con->err,
        OCISubscriptionRegister,
        con->handle, subs, (ub2) count,
        con->err,(ub4) OCI_DEFAULT
    );

    OcilibSubscribeCheckpoint(12);

    /* registration succeeded: the configured handles become owned by their
       dequeues. The temporary slots are nulled so cleanup does not release them */

    for (OCI_UInt32 i = 0; i < count; i++)
    {
        dequeues[i]->subhp    = subs[i];
        dequeues[i]->callback = callback;
        subs[i]               = NULL;
    }

    OcilibSubscribeCheckpoint(13);
    SET_SUCCESS();

    CLEANUP_AND_EXIT_FUNC
    (
        if (NULL != subs)
        {
            if (FAILURE)
            {
                for (OCI_UInt32 i = 0; i < count; i++)
                {
                    if (NULL != subs[i])
                    {
                        /* Oracle does not specify whether a failed batch
                           registration can partially succeed. Best-effort
                           unregister every temporary handle before freeing it.
                           No previous subscriptions exist at this point because
                           re-subscription is rejected during validation */

                        if (registration_attempted)
                        {
                            con->env->api->OCISubscriptionUnRegister(con->handle, subs[i], con->err, (ub4) OCI_DEFAULT);
                        }

                        OcilibMemoryFreeHandle(con->env, (dvoid *) subs[i], OCI_HTYPE_SUBSCRIPTION);
                    }
                }
            }

            FREE(subs);
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibDequeueUnsubscribe
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibDequeueUnsubscribe
(
    OCI_Dequeue *dequeue
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_DEQUEUE, dequeue
    );

    CHECK_PTR(OCI_IPC_DEQUEUE, dequeue);
    CHECK_DATABASE_NOTIFY_ENABLED();

    if (NULL != dequeue->subhp)
    {
        /* unregister the subscription. Keep the callback and handle installed
           if unregistration fails, since the dequeue may still be subscribed */

        CHECK_OCI
        (
            dequeue->typinf->con->err,
            OCISubscriptionUnRegister,
            dequeue->typinf->con->handle, dequeue->subhp,
            dequeue->typinf->con->err,(ub4) OCI_DEFAULT
        );

        /* free OCI handle */

        OcilibMemoryFreeHandle(dequeue->typinf->con->env, (dvoid *) dequeue->subhp, OCI_HTYPE_SUBSCRIPTION);

        dequeue->subhp = NULL;
    }

    dequeue->callback = NULL;

    SET_SUCCESS();

    EXIT_FUNC();
}
