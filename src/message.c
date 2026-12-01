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

#include "message.h"

#include "agent.h"
#include "date.h"
#include "json.h"
#include "macros.h"
#include "memory.h"
#include "object.h"
#include "stringutils.h"
#include "typeinfo.h"

/* --------------------------------------------------------------------------------------------- *
 * OcilibMessageCreate
 * --------------------------------------------------------------------------------------------- */

OCI_Message * OcilibMessageCreate
(
    OCI_TypeInfo *typinf
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Message*, NULL,
        /* context */ OCI_IPC_TYPE_INFO, typinf
    );

    OCI_Message* msg = NULL;

    CHECK_PTR(OCI_IPC_TYPE_INFO, typinf);

    /* allocate message structure */

    ALLOC_HANDLE(OCI_IPC_MSG, msg);

    msg->typinf = typinf;
    msg->ind    = OCI_IND_NULL;

    /* allocate message properties descriptor */

    CHECK
    (
        OcilibMemoryAllocDescriptor
        (
            msg->typinf->con->env,
            (dvoid *)msg->typinf->con->env->handle,
            (dvoid **)&msg->handle,
            OCI_DTYPE_AQMSG_PROPERTIES
        )
    );

    /* allocate internal payload object for object and JSON payload types */

    if (OcilibTypeInfoIsObject(msg->typinf))
    {
        msg->obj = OcilibObjectCreate(typinf);
        CHECK_NULL(msg->obj);
    }
    else if (OcilibTypeInfoIsJson(msg->typinf))
    {
        msg->json = OcilibJsonCreate(typinf->con);
        CHECK_NULL(msg->json);

        /* unlike object payloads, OCI does not allocate JSON descriptors on dequeue:
           it fills in place a caller-provided descriptor and silently drops the
           payload when none is supplied. Pre-seed the payload slot so that it always
           points to the message's own JSON descriptor */

        msg->payload = msg->json->handle;
    }

    CLEANUP_AND_EXIT_FUNC
    (
        if (FAILURE && NULL != msg)
        {
            OcilibMessageFree(msg);
            msg = NULL;
        }

        SET_RETVAL(msg);
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibMessageFree
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibMessageFree
(
    OCI_Message *msg
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_MSG, msg
    );

    CHECK_PTR(OCI_IPC_MSG, msg);

    /* free local OCI_Agent object */

    if (NULL != msg->sender)
    {
        OcilibAgentFree(msg->sender);
    }

    /* free local OCI_Date object */

    if (NULL != msg->date)
    {
        OcilibDateFree(msg->date);
    }

    /* free internal payload, depending on payload type */

    if (OcilibTypeInfoIsObject(msg->typinf))
    {
        if (NULL != msg->obj)
        {
            msg->obj->hstate = OCI_OBJECT_ALLOCATED;

            OcilibObjectFree(msg->obj);

            msg->obj = NULL;
        }
    }
    else if (OcilibTypeInfoIsJson(msg->typinf))
    {
        if (NULL != msg->json)
        {
            msg->json->hstate = OCI_OBJECT_ALLOCATED;

            OcilibJsonFree(msg->json);

            msg->json = NULL;
        }
    }
    else if (NULL != msg->payload)
    {
        CHECK_OCI
        (
            msg->typinf->con->err,
            OCIRawResize,
            msg->typinf->con->env->handle, msg->typinf->con->err, 0,
            (OCIRaw **) &msg->payload
        );
    }

    msg->payload = NULL;

    /* free message string properties */

    FREE(msg->correlation);
    FREE(msg->except_queue);

    /* free message ID */

    if (NULL != msg->id)
    {
        CHECK_OCI
        (
            msg->typinf->con->err,
            OCIRawResize,
            msg->typinf->con->env->handle, msg->typinf->con->err,
            0, (OCIRaw **) &msg->id
        );

        msg->id = NULL;
    }

    /* free OCI descriptor */

    OcilibMemoryFreeDescriptor(msg->typinf->con->env, (dvoid*)msg->handle, OCI_DTYPE_AQMSG_PROPERTIES);

    OcilibErrorResetSource(NULL, msg);

    FREE(msg);

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibMessageReset
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibMessageReset
(
    OCI_Message *msg
)
{
    const OCI_UInt32 len = 0;

    OCI_Boolean res =
        (
            OcilibMessageSetExpiration(msg, -1)       &&
            OcilibMessageSetEnqueueDelay(msg, 0)      &&
            OcilibMessageSetPriority(msg,0)           &&
            OcilibMessageSetOriginalID(msg, NULL, len)     &&
            OcilibMessageSetSender(msg, NULL)              &&
            OcilibMessageSetConsumers(msg, NULL, len)      &&
            OcilibMessageSetCorrelation(msg, NULL)         &&
            OcilibMessageSetExceptionQueue(msg, NULL)
        );

    if (res)
    {
        if (OcilibTypeInfoIsObject(msg->typinf))
        {
            res = OcilibMessageSetObject(msg, NULL);
        }
        else if (OcilibTypeInfoIsJson(msg->typinf))
        {
            res = OcilibMessageSetJson(msg, NULL);
        }
        else
        {
            res = OcilibMessageSetRaw(msg, NULL, len);
        }
    }

    return res;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibMessageGetObject
 * --------------------------------------------------------------------------------------------- */

OCI_Object * OcilibMessageGetObject
(
    OCI_Message *msg
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Object*, NULL,
        /* context */ OCI_IPC_MSG, msg
    );

    CHECK_PTR(OCI_IPC_MSG, msg);
    CHECK_COMPAT(msg->typinf->typecode != OCI_UNKNOWN);

    CHECK(OCI_IND_NULL != msg->ind);

    SET_RETVAL((OCI_Object *) msg->obj);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibMessageGetObject
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibMessageSetObject
(
    OCI_Message *msg,
    OCI_Object  *obj
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_MSG, msg
    );

    CHECK_PTR(OCI_IPC_MSG, msg);
    CHECK_COMPAT(msg->typinf->typecode != OCI_UNKNOWN);

    if (NULL != obj)
    {
        /* assign the given object to the message internal object */

        CHECK(OcilibObjectCopy((OCI_Object *) msg->obj, obj));

        msg->ind = OCI_IND_NOTNULL;
    }
    else
    {
        msg->ind = OCI_IND_NULL;
    }

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibMessageGetJson
 * --------------------------------------------------------------------------------------------- */

OCI_Json * OcilibMessageGetJson
(
    OCI_Message *msg
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Json*, NULL,
        /* context */ OCI_IPC_MSG, msg
    );

    CHECK_PTR(OCI_IPC_MSG, msg);
    CHECK_COMPAT(OcilibTypeInfoIsJson(msg->typinf));

    CHECK(OCI_IND_NULL != msg->ind);

    SET_RETVAL(msg->json);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibMessageSetJson
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibMessageSetJson
(
    OCI_Message *msg,
    OCI_Json    *json
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_MSG, msg
    );

    CHECK_PTR(OCI_IPC_MSG, msg);
    CHECK_COMPAT(OcilibTypeInfoIsJson(msg->typinf));

    if (NULL != json)
    {
        CHECK(OcilibJsonCopy(msg->json, json));

        msg->payload = msg->json->handle;
        msg->ind     = OCI_IND_NOTNULL;
    }
    else
    {
        msg->ind = OCI_IND_NULL;
    }

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibMessageGetRaw
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibMessageGetRaw
(
    OCI_Message *msg,
    void        *raw,
    OCI_UInt32  *size
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_MSG, msg
    );

    CHECK_PTR(OCI_IPC_MSG,  msg);
    CHECK_PTR(OCI_IPC_VOID, size);
    CHECK_COMPAT(msg->typinf->typecode == OCI_UNKNOWN && !OcilibTypeInfoIsJson(msg->typinf));

    if ((msg->payload) && (OCI_IND_NULL != msg->ind))
    {
        OCI_UInt32 raw_size = 0;

        OCI_CALL(raw_size, OCIRawSize, msg->typinf->con->env->handle, (OCIRaw *) msg->payload);

        if (raw == NULL)
        {
            *size = raw_size;
        }
        else
        {
            if (*size > raw_size)
            {
                *size = raw_size;
            }

            oratext *rawptr = NULL;

            OCI_CALL(rawptr, OCIRawPtr, msg->typinf->con->env->handle, msg->payload);

            CHECK_NULL(rawptr);

            memcpy(raw, rawptr, (OCI_Size)(*size));
        }
    }
    else
    {
        *size = 0;
    }

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibMessageSetRaw
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibMessageSetRaw
(
    OCI_Message *msg,
    const void  *raw,
    OCI_UInt32   size
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_MSG, msg
    );

    CHECK_PTR(OCI_IPC_MSG, msg);
    CHECK_COMPAT(msg->typinf->typecode == OCI_UNKNOWN && !OcilibTypeInfoIsJson(msg->typinf));

    CHECK_OCI
    (
        msg->typinf->con->err,
        OCIRawAssignBytes,
        msg->typinf->con->env->handle, msg->typinf->con->err,
        (ub1*) raw, (ub4) size, (OCIRaw **) &msg->payload
    );

    if (NULL != msg->payload && (size > 0))
    {
        msg->ind = OCI_IND_NOTNULL;
    }
    else
    {
        msg->ind = OCI_IND_NULL;
    }

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibMessageGetAttemptCount
 * --------------------------------------------------------------------------------------------- */

OCI_Int32 OcilibMessageGetAttemptCount
(
    OCI_Message *msg
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Int32, 0,
        /* context */ OCI_IPC_MSG, msg
    );

    sb4 value = 0;

    CHECK_PTR(OCI_IPC_MSG, msg);

    CHECK_ATTRIB_GET
    (
        OCI_DTYPE_AQMSG_PROPERTIES, OCI_ATTR_ATTEMPTS,
        msg->handle, &value, NULL,
        msg->typinf->con->err
    );

    SET_RETVAL(value);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibMessageGetEnqueueDelay
 * --------------------------------------------------------------------------------------------- */

OCI_Int32 OcilibMessageGetEnqueueDelay
(
    OCI_Message *msg
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Int32, 0,
        /* context */ OCI_IPC_MSG, msg
    );

    sb4 value = 0;

    CHECK_PTR(OCI_IPC_MSG, msg);

    CHECK_ATTRIB_GET
    (
        OCI_DTYPE_AQMSG_PROPERTIES, OCI_ATTR_DELAY,
        msg->handle, &value, NULL,
        msg->typinf->con->err
    );

    SET_RETVAL(value);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibMessageSetEnqueueDelay
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibMessageSetEnqueueDelay
(
    OCI_Message *msg,
    OCI_Int32    value
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_MSG, msg
    );

    sb4 sval = (sb4) value;

    CHECK_PTR(OCI_IPC_MSG, msg);

    CHECK_ATTRIB_SET
    (
        OCI_DTYPE_AQMSG_PROPERTIES, OCI_ATTR_DELAY,
        msg->handle, &sval, sizeof(sval),
        msg->typinf->con->err
    );

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibMessageGetEnqueueTime
 * --------------------------------------------------------------------------------------------- */

OCI_Date * OcilibMessageGetEnqueueTime
(
    OCI_Message *msg
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Date*, NULL,
        /* context */ OCI_IPC_MSG, msg
    );

    CHECK_PTR(OCI_IPC_MSG, msg);

    msg->date = OcilibDateInitialize(msg->typinf->con->env, msg->date, NULL, TRUE, FALSE);
    CHECK_NULL(msg->date);

    CHECK_ATTRIB_GET
    (
        OCI_DTYPE_AQMSG_PROPERTIES, OCI_ATTR_ENQ_TIME,
        msg->handle, msg->date->handle, NULL,
        msg->typinf->con->err
    );

    SET_RETVAL(msg->date);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibMessageGetExpiration
 * --------------------------------------------------------------------------------------------- */

OCI_Int32 OcilibMessageGetExpiration
(
    OCI_Message *msg
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Int32, 0,
        /* context */ OCI_IPC_MSG, msg
    );

    sb4 value = 0;

    CHECK_PTR(OCI_IPC_MSG, msg);

    CHECK_ATTRIB_GET
    (
        OCI_DTYPE_AQMSG_PROPERTIES, OCI_ATTR_EXPIRATION,
        msg->handle, &value, NULL,
        msg->typinf->con->err
    );

    SET_RETVAL(value);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibMessageSetExpiration
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibMessageSetExpiration
(
    OCI_Message *msg,
    OCI_Int32    value
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_MSG, msg
    );

    sb4 sval = (sb4) value;

    CHECK_PTR(OCI_IPC_MSG, msg);

    CHECK_ATTRIB_SET
    (
        OCI_DTYPE_AQMSG_PROPERTIES, OCI_ATTR_EXPIRATION,
        msg->handle, &sval, sizeof(sval),
        msg->typinf->con->err
    );

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibMessageGetState
 * --------------------------------------------------------------------------------------------- */

OCI_MsgState OcilibMessageGetState
(
    OCI_Message *msg
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_MsgState, OCI_UNKNOWN,
        /* context */ OCI_IPC_MSG, msg
    );

    sb4 value = 0;

    CHECK_PTR(OCI_IPC_MSG, msg);

    CHECK_ATTRIB_GET
    (
        OCI_DTYPE_AQMSG_PROPERTIES, OCI_ATTR_MSG_STATE,
        msg->handle, &value, NULL,
        msg->typinf->con->err
    );

    /* increment value to handle return code OCI_UNKNOWN on failure */

    SET_RETVAL((OCI_MsgState)(++value));

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibMessageGetPriority
 * --------------------------------------------------------------------------------------------- */

OCI_Int32 OcilibMessageGetPriority
(
    OCI_Message *msg
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Int32, 0,
        /* context */ OCI_IPC_MSG, msg
    );

    sb4 value = 0;

    CHECK_PTR(OCI_IPC_MSG, msg);

    CHECK_ATTRIB_GET
    (
        OCI_DTYPE_AQMSG_PROPERTIES, OCI_ATTR_PRIORITY,
        msg->handle, &value, NULL,
        msg->typinf->con->err
    );

    SET_RETVAL(value);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibMessageSetPriority
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibMessageSetPriority
(
    OCI_Message *msg,
    OCI_Int32    value
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_MSG, msg
    );

    sb4 sval = (sb4) value;

    CHECK_PTR(OCI_IPC_MSG, msg);

    CHECK_ATTRIB_SET
    (
        OCI_DTYPE_AQMSG_PROPERTIES, OCI_ATTR_PRIORITY,
        msg->handle, &sval, sizeof(sval),
        msg->typinf->con->err
    );

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibMessageGetID
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibMessageGetID
(
    OCI_Message *msg,
    void        *id,
    OCI_UInt32  *len
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_MSG, msg
    );

    CHECK_PTR(OCI_IPC_MSG,  msg);
    CHECK_PTR(OCI_IPC_VOID, id);
    CHECK_PTR(OCI_IPC_VOID, len);

    OCI_UInt32 max_len = *len;
    *len = 0;

    if (msg->id)
    {
        ub4 raw_len = 0;

        OCI_CALL(raw_len, OCIRawSize, msg->typinf->con->env->handle, msg->id);

        *len = min(max_len, raw_len);

        oratext *rawptr = NULL;

        OCI_CALL(rawptr, OCIRawPtr, msg->typinf->con->env->handle, msg->id);

        CHECK_NULL(rawptr);

        memcpy(id, rawptr, (OCI_Size) (*len));
    }

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibMessageGetOriginalID
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibMessageGetOriginalID
(
    OCI_Message *msg,
    void        *id,
    OCI_UInt32  *len
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_MSG, msg
    );

    OCIRaw    *value   = NULL;
    OCI_UInt32 max_len = 0;

    CHECK_PTR(OCI_IPC_MSG,  msg);
    CHECK_PTR(OCI_IPC_VOID, id);
    CHECK_PTR(OCI_IPC_VOID, len);

    max_len = *len;
    *len    = 0;

    CHECK_ATTRIB_GET
    (
        OCI_DTYPE_AQMSG_PROPERTIES, OCI_ATTR_ORIGINAL_MSGID,
        msg->handle, &value, NULL,
        msg->typinf->con->err
    );

    if (NULL != value)
    {
        ub4 raw_len = 0;

        OCI_CALL(raw_len, OCIRawSize, msg->typinf->con->env->handle, value);

        *len = min(max_len, raw_len);

        oratext *rawptr;

        OCI_CALL(rawptr, OCIRawPtr, msg->typinf->con->env->handle, value);

        CHECK_NULL(rawptr);

        memcpy(id, rawptr, (OCI_Size) (*len));
    }

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibMessageSetOriginalID
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibMessageSetOriginalID
(
    OCI_Message *msg,
    const void  *id,
    OCI_UInt32   len
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_MSG, msg
    );

    OCIRaw *value = NULL;

    CHECK_PTR(OCI_IPC_MSG, msg);

    CHECK_OCI
    (
        msg->typinf->con->err,
        OCIRawAssignBytes,
        msg->typinf->con->env->handle, msg->typinf->con->err,
        (ub1*) id, (ub4) len, (OCIRaw **) &value
    );

    CHECK_ATTRIB_SET
    (
        OCI_DTYPE_AQMSG_PROPERTIES, OCI_ATTR_ORIGINAL_MSGID,
        msg->handle, value, 0,
        msg->typinf->con->err
    );

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibMessageGetCorrelation
 * --------------------------------------------------------------------------------------------- */

const OCI_Char * OcilibMessageGetCorrelation
(
    OCI_Message *msg
)
{
    ENTER_FUNC
    (
        /* returns */ const OCI_Char*, NULL,
        /* context */ OCI_IPC_MSG, msg
    );

    CHECK_PTR(OCI_IPC_MSG, msg);

    if (!msg->correlation)
    {
        OCI_UInt32 size = 0;

        CHECK(OcilibStringGetAttribute(msg->typinf->con,
                                       msg->handle,
                                       OCI_DTYPE_AQMSG_PROPERTIES,
                                       OCI_ATTR_CORRELATION,
                                       &msg->correlation,
                                       &size));
    }

    SET_RETVAL(msg->correlation);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibMessageSetCorrelation
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibMessageSetCorrelation
(
    OCI_Message    *msg,
    const OCI_Char *correlation
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_MSG, msg
    );

    CHECK_PTR(OCI_IPC_MSG, msg);

    CHECK(OcilibStringSetAttribute(msg->typinf->con,
                                   msg->handle,
                                   OCI_DTYPE_AQMSG_PROPERTIES,
                                   OCI_ATTR_CORRELATION,
                                   &msg->correlation,
                                   correlation));

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibMessageGetExceptionQueue
 * --------------------------------------------------------------------------------------------- */

const OCI_Char * OcilibMessageGetExceptionQueue
(
    OCI_Message *msg
)
{
    ENTER_FUNC
    (
        /* returns */ const OCI_Char*, NULL,
        /* context */ OCI_IPC_MSG, msg
    );

    CHECK_PTR(OCI_IPC_MSG, msg);

    if (!msg->except_queue)
    {
        OCI_UInt32 size = 0;

        CHECK(OcilibStringGetAttribute(msg->typinf->con,
                                       msg->handle,
                                       OCI_DTYPE_AQMSG_PROPERTIES,
                                       OCI_ATTR_EXCEPTION_QUEUE,
                                       &msg->except_queue,
                                       &size));
    }

    SET_RETVAL(msg->except_queue);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibMessageSetExceptionQueue
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibMessageSetExceptionQueue
(
    OCI_Message    *msg,
    const OCI_Char *queue
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_MSG, msg
    );

    CHECK_PTR(OCI_IPC_MSG, msg);

    CHECK(OcilibStringSetAttribute(msg->typinf->con,
                                   msg->handle,
                                   OCI_DTYPE_AQMSG_PROPERTIES,
                                   OCI_ATTR_EXCEPTION_QUEUE,
                                   &msg->except_queue,
                                   queue));

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibMessageGetSender
 * --------------------------------------------------------------------------------------------- */

OCI_Agent * OcilibMessageGetSender
(
    OCI_Message *msg
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Agent*, NULL,
        /* context */ OCI_IPC_MSG, msg
    );

    OCIAQAgent *handle = NULL;

    CHECK_PTR(OCI_IPC_MSG, msg);

    CHECK_ATTRIB_GET
    (
        OCI_DTYPE_AQMSG_PROPERTIES, OCI_ATTR_SENDER_ID,
        msg->handle, &handle, NULL,
        msg->typinf->con->err
    );

    if (NULL != handle)
    {
        msg->sender = OcilibAgentInitialize(msg->typinf->con, msg->sender,
                                            handle, NULL, NULL);
        CHECK_NULL(msg->sender);
    }

    SET_RETVAL(msg->sender);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibMessageSetSender
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibMessageSetSender
(
    OCI_Message *msg,
    OCI_Agent   *sender
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_MSG, msg
    );

    CHECK_PTR(OCI_IPC_MSG, msg);

    CHECK_ATTRIB_SET
    (
        OCI_DTYPE_AQMSG_PROPERTIES, OCI_ATTR_SENDER_ID,
        msg->handle, (sender ? sender->handle : NULL), 0,
        msg->typinf->con->err
    );

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibMessageSetConsumers
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibMessageSetConsumers
(
    OCI_Message *msg,
    OCI_Agent  **consumers,
    OCI_UInt32   count
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_MSG, msg
    );

    OCIAQAgent **handles = NULL;

    CHECK_PTR(OCI_IPC_MSG, msg);

    /* allocate local array of OCIAQAgent handles if needed */

    if (NULL != consumers && (count > 0))
    {
        ALLOC_DATA(OCI_IPC_ARRAY, handles, count);

        for(OCI_UInt32 i = 0; i < count; i++)
        {
            handles[i] = consumers[i]->handle;
        }
    }
    else
    {
        count = 0;
    }

    CHECK_ATTRIB_SET
    (
        OCI_DTYPE_AQMSG_PROPERTIES, OCI_ATTR_RECIPIENT_LIST,
        msg->handle, handles, count,
        msg->typinf->con->err
    );

    /* free local array of OCIAQAgent handles if needed */

    if (NULL != handles)
    {
        FREE(handles);
    }

    SET_SUCCESS();

    EXIT_FUNC();
}
