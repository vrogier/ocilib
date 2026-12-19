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

#include "callback.h"

#include "authinfo.h"
#include "event.h"
#include "helpers.h"
#include "list.h"
#include "long.h"
#include "macros.h"
#include "resultset.h"
#include "stringutils.h"
#include "timestamp.h"
#include "xmltype.h"

typedef struct HAEventParams
{
    OCIServer   *srvhp;
    OCIDateTime *dthp;
    ub4          source;
    ub4          event;
} HAEventParams;

/* --------------------------------------------------------------------------------------------- *
 * OcilibCallbackInBind
 * --------------------------------------------------------------------------------------------- */

sb4 OcilibCallbackInBind
(
    dvoid   *ictxp,
    OCIBind *bindp,
    ub4      iter,
    ub4      index,
    dvoid  **bufpp,
    ub4     *alenp,
    ub1     *piecep,
    dvoid  **indp
)
{
    ENTER_FUNC
    (
        /* returns */ sb4, OCI_ERROR,
        /* context */ OCI_IPC_BIND, ictxp
    );

    OCI_Bind * bnd = (OCI_Bind *) ictxp;
    sb2       *ind = (sb2 *) bnd ? bnd->buffer.inds : NULL;
    ub4        i   = 0;

    /* these checks may not be necessary but they keep compiler warnings
       away if the warning level is set to maximum !
    */

    OCI_NOT_USED(index);
    OCI_NOT_USED(bindp)

    /* check objects and bounds */

    CHECK_PTR(OCI_IPC_BIND, bnd);

    /* indicators must be set to -1 depending on data type,
       so let's do it for all */

    for (i = 0; i < bnd->buffer.count; i++, ind++)
    {
        *ind = -1;
    }

    /* setup bind index because OCI_RegisterXXX() might not have been called
       in the same order than the variables in the returning clause */

    if (0 == iter)
    {
        bnd->dynpos = bnd->stmt->dynidx++;
    }

    /* we do not need to do anything here except setting indicators */

    *bufpp  = (dvoid *) 0;
    *alenp  = (ub4    ) 0;
    *indp   = (dvoid *) bnd->buffer.inds;
    *piecep = (ub1    ) OCI_ONE_PIECE;

    SET_RETVAL(OCI_CONTINUE);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibCallbackOutBind
 * --------------------------------------------------------------------------------------------- */

sb4 OcilibCallbackOutBind
(
    dvoid   *octxp,
    OCIBind *bindp,
    ub4      iter,
    ub4      index,
    dvoid  **bufpp,
    ub4    **alenp,
    ub1     *piecep,
    dvoid  **indp,
    ub2    **rcodep
)
{
    ENTER_FUNC
    (
        /* returns */ sb4, OCI_ERROR,
        /* context */ OCI_IPC_BIND, octxp
    );

    OCI_Bind      *bnd  = (OCI_Bind *)octxp;
    OCI_Define    *def  = NULL;
    OCI_Resultset *rs   = NULL;
    ub4            rows = 0;

    /* these checks may not be necessary but they keep compiler warnings
       away if the warning level is set to maximum !
    */

    OCI_NOT_USED(bindp)

    /* check objects  */

    CHECK_PTR(OCI_IPC_BIND, bnd);

    /* update statement status */

    bnd->stmt->status |= OCI_STMT_EXECUTED;

    /* create resultset on the first row processed for each iteration */

    if (0 == index)
    {
        bnd->stmt->nb_rs  = bnd->stmt->nb_iters;
        bnd->stmt->cur_rs = 0;

        /* allocate resultset handles array */

        ALLOC_DATA(OCI_IPC_RESULTSET_ARRAY, bnd->stmt->rsts, bnd->stmt->nb_rs);

        /* create resultset as needed */

        if (NULL == bnd->stmt->rsts[iter])
        {
            CHECK_ATTRIB_GET
            (
                OCI_HTYPE_BIND, OCI_ATTR_ROWS_RETURNED,
                bnd->buffer.handle, &rows, NULL,
                bnd->stmt->con->err
            );

            bnd->stmt->rsts[iter] = OcilibResultsetCreate(bnd->stmt, (OCI_Int32) rows);

            CHECK_NULL(bnd->stmt->rsts[iter]);

            bnd->stmt->rsts[iter]->row_count = rows;
        }
    }

    CHECK_NULL(bnd->stmt->rsts);

    rs = bnd->stmt->rsts[iter];

    CHECK_NULL(rs);

    /* Let's Oracle update its buffers */

    def = &rs->defs[bnd->dynpos];

    switch (def->col.datatype)
    {
        case OCI_CDT_CURSOR:
        case OCI_CDT_TIMESTAMP:
        case OCI_CDT_INTERVAL:
        case OCI_CDT_LOB:
        case OCI_CDT_FILE:
        case OCI_CDT_VECTOR:
        case OCI_CDT_JSON:
        {
            *bufpp = def->buf.data[index];
            break;
        }
        default:
        {
            *bufpp = (((ub1*)def->buf.data) + (OCI_Size) (def->col.bufsize * index));
            break;
        }
    }

    *alenp  = (ub4   *) (((ub1 *) def->buf.lens) + (OCI_Size) ((ub4) def->buf.sizelen * index));
    *indp   = (dvoid *) (((ub1 *) def->buf.inds) + (OCI_Size) ((ub4) sizeof(sb2)      * index));
    *piecep = (ub1    ) OCI_ONE_PIECE;
    *rcodep = (ub2   *) NULL;

    SET_RETVAL(OCI_CONTINUE);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibCallbackNotifyMessages
 * --------------------------------------------------------------------------------------------- */

ub4 OcilibCallbackNotifyMessages
(
    void            *oci_ctx,
    OCISubscription *subscrhp,
    void            *payload,
    ub4              paylen,
    void            *desc,
    ub4              mode
)
{
    ENTER_FUNC
    (
        /* returns */ ub4, OCI_SUCCESS,
        /* context */ OCI_IPC_DEQUEUE, oci_ctx
    );

    OCI_Dequeue *dequeue = (OCI_Dequeue *)oci_ctx;

    OCI_NOT_USED(paylen);
    OCI_NOT_USED(payload);
    OCI_NOT_USED(mode);
    OCI_NOT_USED(subscrhp);
    OCI_NOT_USED(desc);

    CHECK_PTR(OCI_IPC_DEQUEUE, dequeue);

    if (NULL != dequeue->callback)
    {
        dequeue->callback(dequeue->callback_ctx, dequeue);
    }

    SET_RETVAL(OCI_SUCCESS);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibCallbackNotifyChanges
 * --------------------------------------------------------------------------------------------- */

ub4 OcilibCallbackNotifyChanges
(
    void            *oci_ctx,
    OCISubscription *subscrhp,
    void            *payload,
    ub4              paylen,
    void            *desc,
    ub4              mode
)
{
    ENTER_FUNC
    (
        /* returns */ ub4, OCI_SUCCESS,
        /* context */ OCI_IPC_NOTIFY, oci_ctx
    );

    OCI_Subscription* sub = (OCI_Subscription*)oci_ctx;

    ub4 type = 0;

    OCI_NOT_USED(paylen);
    OCI_NOT_USED(payload);
    OCI_NOT_USED(mode);
    OCI_NOT_USED(subscrhp);

    CHECK_PTR(OCI_IPC_VOID, sub);

    CHECK(OcilibEventReset(&sub->event));

#if OCI_VERSION_COMPILE >= OCI_10_2

    /* get database that generated the notification */

    CHECK(OcilibStringGetAttribute(sub->con, desc, OCI_DTYPE_CHDES, OCI_ATTR_CHDES_DBNAME,
                                   &sub->event.dbname, &sub->event.dbname_size));

    /* get notification type */

    CHECK_ATTRIB_GET
    (
        OCI_DTYPE_CHDES, OCI_ATTR_CHDES_NFYTYPE,
        desc, &type, NULL,
        sub->err
    );

    switch(type)
    {
        case OCI_EVENT_STARTUP:
        case OCI_EVENT_SHUTDOWN:
        case OCI_EVENT_SHUTDOWN_ANY:
        {
            if (sub->type & OCI_CNT_DATABASES)
            {
                sub->event.type = type;
            }
            break;
        }
        case OCI_EVENT_DEREG:
        {
            sub->event.type = type;
            break;
        }
        case OCI_EVENT_OBJCHANGE:
        {
            if (sub->type & (OCI_CNT_OBJECTS | OCI_CNT_ROWS))
            {
                sub->event.type = type;
            }
            break;
        }
        default:
        {
            break;
        }
    }

    /* for object, much work to do for retrieving data */

    if (OCI_EVENT_OBJCHANGE == sub->event.type)
    {
        OCIColl *tables = NULL;

        /* get collection of modified tables */

        CHECK_ATTRIB_GET
        (
            OCI_DTYPE_CHDES, OCI_ATTR_CHDES_TABLE_CHANGES,
            desc, &tables, NULL,
            sub->err
        );

        if (tables)
        {
            dvoid     **tbl_elem  = NULL;
            dvoid      *tbl_ind   = NULL;
            OCI_Boolean tbl_exist = FALSE;
            sb4         nb_tables = 0;
            sb4         nb_rows   = 0;

            /* get number of tables in the collection */

            CHECK_OCI(sub->err, OCICollSize, sub->env->handle, sub->err, tables, &nb_tables);

            for (sb4 i = 0; i < nb_tables; i++)
            {
                nb_rows = 0;

                /* partial reset of the event object  */

                if (sub->event.objname)
                {
                    sub->event.objname[0] = 0;
                }

                if (sub->event.rowid)
                {
                    sub->event.rowid[0] = 0;
                }

                /* get table element */

                CHECK_OCI
                (
                    sub->err,
                    OCICollGetElem,
                    sub->env->handle, sub->err,  tables, i, (boolean*) &tbl_exist,
                    (dvoid**) (dvoid*) &tbl_elem, (dvoid**) &tbl_ind
                );

                /* get table name */

                CHECK(OcilibStringGetAttribute(sub->con, *tbl_elem, OCI_DTYPE_TABLE_CHDES,
                                               OCI_ATTR_CHDES_TABLE_NAME, &sub->event.objname,
                                               &sub->event.objname_size));

                /* get table modification type */

                CHECK_ATTRIB_GET
                (
                    OCI_DTYPE_TABLE_CHDES, OCI_ATTR_CHDES_TABLE_OPFLAGS,
                    *tbl_elem, &sub->event.op, NULL,
                    sub->err
                );

                sub->event.op &= (ub4) ~OCI_OPCODE_ALLROWS;
                sub->event.op &= (ub4) ~OCI_OPCODE_ALLOPS;

                /* if requested, get row details */

                if (sub->type & OCI_CNT_ROWS)
                {
                    OCIColl *rows = NULL;

                    /* get collection of modified rows */

                    CHECK_ATTRIB_GET
                    (
                        OCI_DTYPE_TABLE_CHDES, OCI_ATTR_CHDES_TABLE_ROW_CHANGES,
                        *tbl_elem, &rows, NULL,
                        sub->err
                    );

                    if (rows)
                    {
                        dvoid     **row_elem  = NULL;
                        dvoid      *row_ind   = NULL;
                        OCI_Boolean row_exist = FALSE;

                        /* get number of rows */

                        CHECK_OCI
                        (
                            sub->err,
                            OCICollSize,
                            sub->env->handle, sub->err,
                            rows, &nb_rows
                        );

                        for (sb4 j = 0; j < nb_rows; j++)
                        {
                            /* partial reset of the event  */

                            if (sub->event.rowid)
                            {
                                sub->event.rowid[0] = 0;
                            }

                            /* get row element */

                            CHECK_OCI
                            (
                                sub->err,
                                OCICollGetElem,
                                sub->env->handle, sub->err, rows, j, (boolean*) &row_exist,
                                (dvoid**) (dvoid*) &row_elem, (dvoid**) &row_ind
                            );

                            /* get rowid  */

                            CHECK(OcilibStringGetAttribute(sub->con, *row_elem, OCI_DTYPE_ROW_CHDES,
                                                           OCI_ATTR_CHDES_ROW_ROWID, &sub->event.rowid,
                                                           &sub->event.rowid_size));

                            /* get opcode  */

                            CHECK_ATTRIB_GET
                            (
                                OCI_DTYPE_ROW_CHDES, OCI_ATTR_CHDES_ROW_OPFLAGS,
                                *row_elem, &sub->event.op, NULL,
                                sub->err
                            );

                            if (NULL != sub->handler)
                            {
                                sub->handler(sub->handler_ctx, &sub->event);
                            }
                        }
                    }
                }

                if (0 == nb_rows)
                {
                    if (NULL != sub->handler)
                    {
                        sub->handler(sub->handler_ctx, &sub->event);
                    }
                }
            }
        }
    }
    else if (sub->event.type > 0)
    {
        if (NULL != sub->handler)
        {
            sub->handler(sub->handler_ctx, &sub->event);
        }
    }

    SET_RETVAL(OCI_SUCCESS);

#else

    OCI_NOT_USED(desc);
    OCI_NOT_USED(subscrhp);
    OCI_NOT_USED(type);

#endif

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibCallbackFailOver
 * --------------------------------------------------------------------------------------------- */

sb4 OcilibCallbackFailOver
(
    dvoid *svchp,
    dvoid *envhp,
    dvoid *fo_ctx,
    ub4    fo_type,
    ub4    fo_event
)
{
    ENTER_FUNC
    (
        /* returns */ sb4, OCI_FOC_OK,
        /* context */ OCI_IPC_CONNECTION, fo_ctx
    );

    OCI_Connection* con = (OCI_Connection*)fo_ctx;

    OCI_NOT_USED(envhp);
    OCI_NOT_USED(svchp);

    CHECK_PTR(OCI_IPC_CONNECTION, con);

    CHECK_NULL(con->taf_handler);

    SET_RETVAL((sb4)con->taf_handler(con->taf_handler_ctx, con, fo_type, fo_event));

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
* OcilibProcHAEventInvoke
* --------------------------------------------------------------------------------------------- */

static void OcilibProcHAEventInvoke
(
    OCI_Connection *con,
    HAEventParams * ha_params
)
{
    ENTER_VOID
    (
        /* context */ OCI_IPC_CONNECTION, con
    );

    OCI_Timestamp* tmsp = NULL;

    CHECK_PTR(OCI_IPC_CONNECTION, con);

    if (NULL != con && con->svr == ha_params->srvhp)
    {
        tmsp = OcilibTimestampInitialize(con->env, con, tmsp, ha_params->dthp, OCI_TIMESTAMP);

        CHECK_NULL(tmsp);

        if (NULL != con->env->ha_handler)
        {
            con->env->ha_handler(con->env->ha_handler_ctx, con, (OCI_UInt32)ha_params->source, (OCI_UInt32)ha_params->event, tmsp);
        }
    }

    if (NULL != tmsp)
    {
        tmsp->hstate = OCI_OBJECT_FETCHED_DIRTY;
        OcilibTimestampFree(tmsp);
    }

    EXIT_VOID();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibCallbackHAEvent
 * --------------------------------------------------------------------------------------------- */

void OcilibCallbackHAEvent
(
    dvoid *evtctx,
    dvoid *eventptr
)
{
    OCI_Environment *env = (OCI_Environment *)evtctx;

    ENTER_VOID
    (
        /* context */ OCI_IPC_ENVIRONMENT, env
    );

    CHECK_PTR(OCI_IPC_VOID, evtctx);

#if OCI_VERSION_COMPILE >= OCI_10_2

    CHECK_PTR(OCI_IPC_VOID, env->ha_handler);

    if (env->version_runtime >= OCI_10_2)
    {
        OCIEvent* evt = (OCIEvent*)eventptr;

        HAEventParams params;

        memset(&params, 0, sizeof(params));

        params.event  = OCI_HA_STATUS_DOWN;
        params.source = OCI_HA_SOURCE_INSTANCE;

        /* get event timestamp */

        CHECK_ATTRIB_GET
        (
            OCI_HTYPE_EVENT, OCI_ATTR_HA_TIMESTAMP,
            evt, &params.dthp, NULL,
            env->err
        );

        /* get status */

        CHECK_ATTRIB_GET
        (
            OCI_HTYPE_EVENT, OCI_ATTR_HA_STATUS,
            evt, &params.event, NULL,
            env->err
        );

        /* get source */

        CHECK_ATTRIB_GET
        (
            OCI_HTYPE_EVENT, OCI_ATTR_HA_SOURCE,
            evt, &params.source, NULL,
            env->err
        );

        /* get first server */

        CHECK_ATTRIB_GET
        (
            OCI_HTYPE_EVENT, OCI_ATTR_HA_SRVFIRST,
            evt, &params.srvhp, NULL,
            env->err
        );

        while (params.srvhp)
        {
            /* notify all related connections */

            LIST_ATOMIC_FOREACH_WITH_PARAM(env->cons, &params, OcilibProcHAEventInvoke);

            params.srvhp = NULL;

            /* get next server */

            CHECK_ATTRIB_GET
            (
                OCI_HTYPE_EVENT, OCI_ATTR_HA_SRVNEXT,
                evt, &params.srvhp, NULL,
                env->err
            );
        }
    }

#else

    OCI_NOT_USED(eventptr);

#endif

    EXIT_VOID();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibCallbackDynamicDefine
 * --------------------------------------------------------------------------------------------- */

OCI_SYM_LOCAL sb4 OcilibCallbackDynamicDefine
(
    void      *octxp,
    OCIDefine *defnp,
    ub4        iter,
    void     **bufpp,
    ub4      **alenpp,
    ub1       *piecep,
    void     **indpp,
    ub2      **rcodep
)
{
    ENTER_FUNC
    (
        /* returns */ sb4, OCI_ERROR,
        /* context */ OCI_IPC_DEFINE, octxp
    );

    OCI_Define * def = (OCI_Define *) octxp;

    /* these checks may not be necessary but they keep compiler warnings
       away if the warning level is set to maximum !
    */

    OCI_NOT_USED(defnp);
    OCI_NOT_USED(indpp)

    /* check objects and bounds */

    CHECK_PTR(OCI_IPC_DEFINE, def);

    /* get the long object for the given internal row */

    OCI_Long* lg = OcilibGetLongObjectFromDefine(def, iter);

    /* reset long objects */
    if (*piecep == OCI_FIRST_PIECE)
    {
        if (OCI_CDT_LONG == def->col.datatype)
        {
            def->buf.data[iter] = OcilibLongInitialize(def->rs->stmt,
                                                       (OCI_Long*)def->buf.data[iter],
                                                       def, def->col.subtype);
        }
        else if (OCI_CDT_XMLTYPE == def->col.datatype)
        {
            def->buf.data[iter] = OcilibXmlTypeInitialize(def->rs->stmt->con, def->rs->stmt,
                                                          (OCI_XmlType *)def->buf.data[iter], def);
        }

        lg = OcilibGetLongObjectFromDefine(def, iter);
    }
    else if (*piecep && **alenpp && *alenpp)
    {
        /* Update size from previous call */

        lg->size += (**alenpp);
    }

    ub4 char_fact     = (OCI_CLONG == lg->type) ? max(1, sizeof(OCI_Char) / sizeof(dbtext)) : 1;
    ub4 trailing_size = (OCI_CLONG == lg->type) ? sizeof(dbtext) * char_fact : 0;

    /* check buffer */

    ub4 bufsize = def->rs->stmt->piece_size;

    /* always keep trailing_size bytes of spare capacity so that the
       terminating null character can be appended past the last piece in
       OcilibLongFinalizeDynamicFetch() without overflowing the buffer */

    if (!lg->buffer)
    {
        lg->maxsize = bufsize + trailing_size;

        ALLOC_DATA(OCI_IPC_LONG_BUFFER, lg->buffer, lg->maxsize);
    }
    else if ((lg->size + bufsize + trailing_size) >= lg->maxsize)
    {
        lg->maxsize *= ((lg->size + bufsize + trailing_size) / lg->maxsize) + 1;

        lg->buffer = (ub1 *)OcilibMemoryRealloc(lg->handle->con->env, lg->buffer, (OCI_Size) OCI_IPC_LONG_BUFFER,
                                                (OCI_Size) lg->maxsize, 1, TRUE);
    }

    /* update piece info */

    if (*piecep == OCI_ONE_PIECE)
    {
        *piecep = OCI_ONE_PIECE;
    }
    else if (*piecep == OCI_FIRST_PIECE)
    {
        *piecep = OCI_FIRST_PIECE;
    }
    else if (*piecep == OCI_NEXT_PIECE)
    {
        *piecep = OCI_NEXT_PIECE;
    }

    lg->piecesize =(bufsize / char_fact) - trailing_size;

    *bufpp  = (lg->buffer + (OCI_Size) lg->size);
    *alenpp = (ub4   *) &lg->piecesize;
    *rcodep = (ub2   *) NULL;

    SET_RETVAL(OCI_CONTINUE);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibCallbackTokenRenewal
 * --------------------------------------------------------------------------------------------- */

#if OCI_VERSION_COMPILE >= OCI_19_13

/* OCILIB translation layer: Oracle hands the raw authentication handle to the
   application for renewal; OCILIB instead exposes a plain carrier and performs
   the attribute sets itself */

sword OcilibCallbackTokenRenewal
(
    void *ictx,
    void *authhp,
    ub4   mode
)
{
    /* raw OCI renewal callback: OCI invokes it on the pool authentication
       handle when a fresh token is required. Renewal validation outcomes
       cannot usefully be raised to the application — OCI only consumes the
       returned status and the acquisition failure reported to the application
       is the Oracle one — so they are logged instead. Any failure path returns
       OCI_ERROR, which is the initial return value */

    ENTER_FUNC
    (
        /* returns */ sword, OCI_ERROR,
        /* context */ OCI_IPC_POOL, ictx
    );

    OCI_Pool *pool        = (OCI_Pool *) ictx;
    OCI_Char *token_buf   = NULL;
    OCI_Char *pkey_buf    = NULL;
    void     *renewal_err = NULL;

    OCI_NOT_USED(mode);

    CHECK_PTR(OCI_IPC_POOL, pool);
    CHECK_NULL(pool->token_cbk);

    OCI_AuthTokenRenewal renewal;
    memset(&renewal, 0, sizeof(renewal));

    pool->token_cbk(pool->token_cbk_ctx, &renewal);

    if (NULL == renewal.token)
    {
        OCILIB_LOG(OCI_LOG_CAT_LIB, OCI_LOG_LEVEL_WARN,
                   OCI_TEXT("token renewal callback did not supply a token"));
        CHECK(FALSE);
    }

    /* renewal strings are borrowed from callback-owned storage: retain copies
       right away. Sizes are optional character counts, computed when not set */

    token_buf = OcilibStringDuplicate(pool->env, renewal.token, renewal.token_size);
    pkey_buf  = OcilibStringDuplicate(pool->env, renewal.iam_private_key, renewal.iam_private_key_size);

    OcilibAuthInfoNormalizePrivateKey(pkey_buf);

    const OCI_Boolean has_token      = (NULL != token_buf && 0 != token_buf[0]);
    const OCI_Boolean token_fits     = has_token && (OcilibStringDBSize(token_buf) <= OCI_TOKEN_BUFFER_SIZE);
    const OCI_Boolean renewal_is_iam = (NULL != renewal.iam_private_key);
    const OCI_Boolean has_valid_pkey = (NULL != pkey_buf && 0 != pkey_buf[0]);
    const OCI_Boolean key_pairing_ok = (!renewal_is_iam || has_valid_pkey);

    /* the renewal token type must match the pool initial token type:
       mixing bearer and IAM material on the same pool is rejected.
       An IAM renewal carries a private key, a bearer renewal does not */

    const OCI_Boolean type_matches = (renewal_is_iam != pool->token_is_bearer);

    if (!has_token)
    {
        OCILIB_LOG(OCI_LOG_CAT_LIB, OCI_LOG_LEVEL_WARN,
                   OCI_TEXT("token renewal: token string copy failed or is empty"));
    }
    else if (!token_fits)
    {
        OCILIB_LOG(OCI_LOG_CAT_LIB, OCI_LOG_LEVEL_WARN,
                   OCI_TEXT("token renewal: token exceeds the maximum size of 16K bytes"));
    }
    else if (!key_pairing_ok)
    {
        OCILIB_LOG(OCI_LOG_CAT_LIB, OCI_LOG_LEVEL_WARN,
                   OCI_TEXT("token renewal: IAM private key supplied but empty once normalized"));
    }
    else if (!type_matches)
    {
        OCILIB_LOG(OCI_LOG_CAT_LIB, OCI_LOG_LEVEL_WARN,
                   OCI_TEXT("token renewal: renewal token type (bearer/IAM) does not match the pool initial token type"));
    }

    CHECK(has_token && token_fits && key_pairing_ok && type_matches);

    /* OCIAttrSet requires a valid error handle: passing NULL crashes OCI
       when it reports an attribute error. Allocate a temporary one — the
       renewal can fire on any acquisition thread, so neither the pool nor
       the connection error handles are safe to borrow */

    CHECK(OcilibMemoryAllocHandle(pool->env, pool->env->handle, (dvoid **) &renewal_err, OCI_HTYPE_ERROR));

    CHECK_ATTRIB_SET
    (
        OCI_HTYPE_AUTHINFO, OCI_ATTR_TOKEN,
        authhp, token_buf, OcilibStringDBSize(token_buf),
        renewal_err
    );

    /* a renewed private key means an IAM token,
       otherwise the renewed token is an OAuth bearer token */

    if (NULL == pkey_buf)
    {
        boolean is_bearer = TRUE;

        CHECK_ATTRIB_SET
        (
            OCI_HTYPE_AUTHINFO, OCI_ATTR_TOKEN_ISBEARER,
            authhp, &is_bearer, sizeof(is_bearer),
            renewal_err
        );
    }
    else
    {
        CHECK_ATTRIB_SET
        (
            OCI_HTYPE_AUTHINFO, OCI_ATTR_IAM_PRIVKEY,
            authhp, pkey_buf, OcilibStringDBSize(pkey_buf),
            renewal_err
        );
    }

    SET_RETVAL(OCI_SUCCESS);

    CLEANUP_AND_EXIT_FUNC
    (
        if (NULL != renewal_err)
        {
            OcilibMemoryFreeHandle(pool->env, renewal_err, OCI_HTYPE_ERROR);
        }

        if (NULL != pool)
        {
            OcilibStringSecureFree(pool->env, token_buf);
            OcilibStringSecureFree(pool->env, pkey_buf);
        }
    );
}

#endif
