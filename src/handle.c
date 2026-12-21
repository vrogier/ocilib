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

#include "handle.h"

#include "macros.h"

/* --------------------------------------------------------------------------------------------- *
 * OcilibHandleGetEnvironment
 * --------------------------------------------------------------------------------------------- */

OCI_Environment * OcilibHandleGetEnvironment
(
    void *handle
)
{
    return (NULL != handle) ? ((OCI_Handle *) handle)->env : NULL;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibHandleGetConnection
 *
 * Derives the connection owning a source object, if any. The object type is
 * read from the object header: every object self-describes. Ownership chains
 * are structural invariants, so only src_ptr itself is null-checked; types
 * without a connection (scalars, environment-scoped objects) fall through to
 * NULL, meaning environment-scoped. Plain leaf helper by design: it is called
 * from the error-handle resolver, which sits below the entry machinery.
 * --------------------------------------------------------------------------------------------- */

OCI_Connection * OcilibHandleGetConnection
(
    void *src_ptr
)
{
    if (NULL == src_ptr)
    {
        return NULL;
    }

    /* object ownership chains are structural invariants: a resultset always
       has its statement, a define its resultset, soda objects their database
       handle, and so on - no nullability checks needed beyond src_ptr itself */

    switch (((OCI_Handle *) src_ptr)->htype)
    {
        case OCI_IPC_CONNECTION:
            return (OCI_Connection *) src_ptr;
        case OCI_IPC_STATEMENT:
            return ((OCI_Statement *) src_ptr)->con;
        case OCI_IPC_RESULTSET:
            return ((OCI_Resultset *) src_ptr)->stmt->con;
        case OCI_IPC_TRANSACTION:
            return ((OCI_Transaction *) src_ptr)->con;
        case OCI_IPC_COLUMN:
            return ((OCI_Column *) src_ptr)->con;
        case OCI_IPC_BIND:
            return ((OCI_Bind *) src_ptr)->stmt->con;
        case OCI_IPC_DEFINE:
            return ((OCI_Define *) src_ptr)->rs->stmt->con;
        case OCI_IPC_LOB:
            return ((OCI_Lob *) src_ptr)->con;
        case OCI_IPC_FILE:
            return ((OCI_File *) src_ptr)->con;
        case OCI_IPC_LONG:
            return ((OCI_Long *) src_ptr)->handle->con;
        case OCI_IPC_OBJECT:
            return ((OCI_Object *) src_ptr)->con;
        case OCI_IPC_COLLECTION:
            return ((OCI_Collection *) src_ptr)->con;
        case OCI_IPC_ELEMENT:
            return ((OCI_Element *) src_ptr)->typinf->con;
        case OCI_IPC_ITERATOR:
            return ((OCI_Iterator *) src_ptr)->coll->con;
        case OCI_IPC_REF:
            return ((OCI_Reference *) src_ptr)->con;
        case OCI_IPC_TYPE_INFO:
            return ((OCI_TypeInfo *) src_ptr)->con;
        case OCI_IPC_DIRPATH:
        {
            OCI_DirectPath *dp = (OCI_DirectPath *) src_ptr;
            return (NULL != dp->con) ? dp->con : dp->typinf->con;
        }
        case OCI_IPC_MSG:
            return ((OCI_Message *) src_ptr)->typinf->con;
        case OCI_IPC_ENQUEUE:
            return ((OCI_Enqueue *) src_ptr)->typinf->con;
        case OCI_IPC_DEQUEUE:
            return ((OCI_Dequeue *) src_ptr)->typinf->con;
        case OCI_IPC_AGENT:
            return ((OCI_Agent *) src_ptr)->con;
        case OCI_IPC_XMLTYPE:
            return ((OCI_XmlType *) src_ptr)->con;
        case OCI_IPC_JSON:
            return ((OCI_Json *) src_ptr)->con;
        case OCI_IPC_JSON_NODE:
            return ((OCI_JsonNode *) src_ptr)->json->con;
        case OCI_IPC_SODA_DB:
            return ((OCI_SodaDatabase *) src_ptr)->con;
        case OCI_IPC_SODA_COLL:
            return ((OCI_SodaCollection *) src_ptr)->sdb->con;
        case OCI_IPC_SODA_DOC:
            return ((OCI_SodaDocument *) src_ptr)->sdb->con;
        case OCI_IPC_SODA_OPTIONS:
            return ((OCI_SodaOptions *) src_ptr)->sdb->con;
        case OCI_IPC_SODA_COLL_CURSOR:
            return ((OCI_SodaCollectionCursor *) src_ptr)->sdb->con;
        case OCI_IPC_SODA_DOC_CURSOR:
            return ((OCI_SodaDocumentCursor *) src_ptr)->coll->sdb->con;
        case OCI_IPC_ARRAY:
            return ((OCI_Array *) src_ptr)->con;
        case OCI_IPC_EVENT:
            return ((OCI_Event *) src_ptr)->sub->con;
        default:
            return NULL;
    }
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibHandleGetUserData
 * --------------------------------------------------------------------------------------------- */

void * OcilibHandleGetUserData
(
    void *handle
)
{
    ENTER_FUNC_NO_OCI
    (
        /* returns */ void*, NULL,
        /* context */ OCI_IPC_VOID, handle
    );

    CHECK_NULL(handle);

    SET_RETVAL(((OCI_Handle *) handle)->usrdata);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibHandleSetUserData
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibHandleSetUserData
(
    void *handle,
    void *data
)
{
    ENTER_FUNC_NO_OCI
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_VOID, handle
    );

    CHECK_NULL(handle);

    ((OCI_Handle *) handle)->usrdata = data;

    SET_SUCCESS();

    EXIT_FUNC();
}
