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

#include "sodacollection.h"

#include "macros.h"
#include "memory.h"
#include "sodadatabase.h"
#include "sodadocument.h"
#include "sodadocumentcursor.h"
#include "sodaoptions.h"
#include "stringlist.h"
#include "stringutils.h"

/* --------------------------------------------------------------------------------------------- *
  * OcilibSodaCollectionGetStringAttribute
  * --------------------------------------------------------------------------------------------- */

static OCI_Char* OcilibSodaCollectionGetStringAttribute
(
    OCI_SodaCollection* coll,
    OCI_Int32           attr,
    OCI_Char         ** str
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Char*, NULL,
        /* context */ OCI_IPC_SODA_COLL, coll
    );

    dbtext   * dbval  = NULL;
    ub4        dbsize = 0;
    OCI_Char * value  = NULL;

    CHECK_PTR(OCI_IPC_SODA_COLL, coll);

    if (NULL == *str)
    {
        CHECK_ATTRIB_GET
        (
            OCI_HTYPE_SODA_COLLECTION,
            (ub4)attr,
            coll->handle,
            &dbval,
            &dbsize
        );

        value = OcilibStringDuplicateFromDBString(coll->sdb->env, dbval, dbcharcount(dbsize));

        CHECK(NULL != value);

        *str = value;
    }

    SET_RETVAL(*str);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaCollectionRefreshContentInfo
 * --------------------------------------------------------------------------------------------- */

static OCI_Boolean OcilibSodaCollectionRefreshContentInfo
(
    OCI_SodaCollection* coll
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_SODA_COLL, coll
    );

    ub1 sql_type = 0;
    ub1 fmt      = 0;

    CHECK_PTR(OCI_IPC_SODA_COLL, coll);

    CHECK_ATTRIB_GET
    (
        OCI_HTYPE_SODA_COLLECTION,
        OCI_ATTR_SODA_CTNT_SQL_TYPE,
        coll->handle,
        &sql_type,
        NULL
    );

    CHECK_ATTRIB_GET
    (
        OCI_HTYPE_SODA_COLLECTION,
        OCI_ATTR_SODA_CTNT_FORMAT,
        coll->handle,
        &fmt,
        NULL
    );

    coll->content_sql_type = sql_type;
    coll->content_format   = fmt;
    coll->binary_content   = (sql_type == SQLT_BLOB ||  sql_type == SQLT_BIN || (sql_type == SQLT_JSON && fmt == OCI_JSON_FORMAT_OSON));

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaCollectionInitialize
 * --------------------------------------------------------------------------------------------- */

OCI_SodaCollection* OcilibSodaCollectionInitialize
(
    OCI_SodaCollection* coll,
    OCI_SodaDatabase  * sdb,
    OCISodaColl       * handle
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_SodaCollection*, NULL,
        /* context */ OCI_IPC_SODA_DB, sdb
    );

    OCI_Boolean alloc = FALSE;
    CHECK_PTR(OCI_IPC_SODA_DB, sdb);
    CHECK_PTR(OCI_IPC_VOID, handle);

    if (NULL == coll)
    {
        ALLOC_HANDLE(OCI_IPC_SODA_COLL, coll);
        alloc = TRUE;
    }

    coll->sdb    = sdb;
    coll->handle = handle;

    CHECK(OcilibSodaCollectionRefreshContentInfo(coll));

    SET_RETVAL(coll);

    CLEANUP_AND_EXIT_FUNC
    (
        if (FAILURE && alloc && NULL != coll)
        {
            OcilibSodaCollectionFree(coll);
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaCollectionFree
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibSodaCollectionFree
(
    OCI_SodaCollection* coll
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_SODA_COLL, coll
    );

    CHECK_PTR(OCI_IPC_SODA_COLL, coll);

    if (NULL != coll->handle)
    {
        OcilibMemoryFreeHandle(coll->sdb->env, (dvoid*)coll->handle, OCI_HTYPE_SODA_COLLECTION);
    }

    OcilibErrorResetSource(NULL, coll);

    FREE(coll->name);
    FREE(coll->descriptor);
    FREE(coll);

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaCollectionGetName
 * --------------------------------------------------------------------------------------------- */

const OCI_Char* OcilibSodaCollectionGetName
(
    OCI_SodaCollection* coll
)
{
    return OcilibSodaCollectionGetStringAttribute(coll, OCI_ATTR_SODA_COLL_NAME, &coll->name);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaCollectionGetMetadata
 * --------------------------------------------------------------------------------------------- */

const OCI_Char* OcilibSodaCollectionGetMetadata
(
    OCI_SodaCollection* coll
)
{
    return OcilibSodaCollectionGetStringAttribute(coll, OCI_ATTR_SODA_DESCRIPTOR, &coll->descriptor);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaCollectionGetConnection
 * --------------------------------------------------------------------------------------------- */

OCI_Connection* OcilibSodaCollectionGetConnection
(
    OCI_SodaCollection* coll
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Connection*, NULL,
        /* context */ OCI_IPC_SODA_COLL, coll
    );

    CHECK_PTR(OCI_IPC_SODA_COLL, coll);
    CHECK_PTR(OCI_IPC_SODA_DB, coll->sdb);
    CHECK_PTR(OCI_IPC_CONNECTION, coll->sdb->con);

    SET_RETVAL(coll->sdb->con);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaCollectionIsMapped
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibSodaCollectionIsMapped
(
    OCI_SodaCollection* coll
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_SODA_COLL, coll
    );

    OCI_Boolean mapped = FALSE;
    OCI_Char  * view   = NULL;

    CHECK_PTR(OCI_IPC_SODA_COLL, coll);

    if (coll->sdb->env->version_runtime >= OCI_23_4)
    {
        (void)OcilibSodaCollectionGetStringAttribute(coll, OCI_ATTR_SODA_VIEW_NAME, &view);

        mapped = IS_STRING_VALID(view);
    }

    SET_RETVAL(mapped);

    CLEANUP_AND_EXIT_FUNC
    (
        FREE(view);
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaCollectionDrop
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibSodaCollectionDrop
(
    OCI_SodaCollection* coll
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_SODA_COLL, coll
    );

    boolean dropped = FALSE;

    CHECK_PTR(OCI_IPC_SODA_COLL, coll);
    CHECK_PTR(OCI_IPC_SODA_DB, coll->sdb);
    CHECK_SODA_ENABLED(coll->sdb->con);

    CHECK_OCI
    (
        OCISodaCollDrop,
        coll->sdb->con->handle,
        coll->handle,
        &dropped,
        CTX_ERR,
        (ub4)OCI_DEFAULT
    );

    if (dropped)
    {
        OcilibMemoryFreeHandle(coll->sdb->env, (dvoid*)coll->handle, OCI_HTYPE_SODA_COLLECTION);
        coll->handle = NULL;
    }

    SET_RETVAL((OCI_Boolean)dropped);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaCollectionTruncate
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibSodaCollectionTruncate
(
    OCI_SodaCollection* coll
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_SODA_COLL, coll
    );

    CHECK_PTR(OCI_IPC_SODA_COLL, coll);
    CHECK_PTR(OCI_IPC_SODA_DB, coll->sdb);
    CHECK_SODA_ENABLED(coll->sdb->con);
    CHECK_FEATURE(coll->sdb->con, OCI_FEATURE_SODA, OCI_20_1);

    CHECK_OCI
    (
        OCISodaCollTruncate,
        coll->sdb->con->handle,
        coll->handle,
        CTX_ERR,
        (ub4)OCI_DEFAULT
    );

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaCollectionInsertDocument
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibSodaCollectionInsertDocument
(
    OCI_SodaCollection* coll,
    OCI_SodaDocument  * doc
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_SODA_COLL, coll
    );

    OCISodaDoc* reshandle = NULL;

    CHECK_PTR(OCI_IPC_SODA_COLL, coll);
    CHECK_PTR(OCI_IPC_SODA_DOC, doc);
    CHECK_PTR(OCI_IPC_SODA_DB, coll->sdb);
    CHECK_SODA_ENABLED(coll->sdb->con);

    reshandle = doc->handle;

    CHECK_OCI
    (
        OCISodaInsertAndGet,
        coll->sdb->con->handle,
        coll->handle,
        &reshandle,
        CTX_ERR,
        (ub4)OCI_DEFAULT
    );

    CHECK(OcilibSodaDocumentRefreshMetadata(doc, reshandle));

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaCollectionFind
 * --------------------------------------------------------------------------------------------- */

OCI_SodaDocumentCursor* OcilibSodaCollectionFind
(
    OCI_SodaCollection * coll,
    OCI_SodaOptions    * options
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_SodaDocumentCursor*, NULL,
        /* context */ OCI_IPC_SODA_COLL, coll
    );

    OCI_SodaDocumentCursor * cursor    = NULL;
    OCI_SodaOptions        * tmpopts   = NULL;
    OCI_SodaOptions        * workopts  = NULL;
    OCISodaOperationOptions* opthandle = NULL;

    CHECK_PTR(OCI_IPC_SODA_COLL, coll);
    CHECK_PTR(OCI_IPC_SODA_DB, coll->sdb);
    CHECK_SODA_ENABLED(coll->sdb->con);

    ALLOC_HANDLE(OCI_IPC_SODA_DOC_CURSOR, cursor);
    cursor->coll = coll;

    if (NULL != options)
    {
        workopts = options;
    }
    else
    {
        tmpopts = OcilibSodaOptionsCreate(coll->sdb);
        CHECK_NULL(tmpopts);

        workopts = tmpopts;
    }

    opthandle = workopts->handle;

    CHECK_OCI
    (
        OCISodaFind,
        coll->sdb->con->handle,
        coll->handle,
        opthandle,
        (ub4)OCILIB_SODA_DOC_FLAGS(coll->sdb),
        &cursor->handle,
        CTX_ERR,
        OCI_DEFAULT
    );

    CHECK(NULL != OcilibSodaDocumentCursorInitialize(cursor, coll, cursor->handle));

    SET_RETVAL(cursor);

    CLEANUP_AND_EXIT_FUNC
    (
        if (NULL != tmpopts)
        {
            OcilibSodaOptionsFree(tmpopts);
        }

        if (FAILURE && NULL != cursor)
        {
            OcilibSodaDocumentCursorFree(cursor);
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaCollectionFindOne
 * --------------------------------------------------------------------------------------------- */

OCI_SodaDocument* OcilibSodaCollectionFindOne
(
    OCI_SodaCollection * coll,
    OCI_SodaOptions    * options
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_SodaDocument*, NULL,
        /* context */ OCI_IPC_SODA_COLL, coll
    );

    OCI_SodaDocument       * doc       = NULL;
    OCI_SodaOptions        * tmpopts   = NULL;
    OCI_SodaOptions        * workopts  = NULL;
    OCISodaOperationOptions* opthandle = NULL;
    sword                    oci_ret   = 0;

    CHECK_PTR(OCI_IPC_SODA_COLL, coll);
    CHECK_PTR(OCI_IPC_SODA_DB, coll->sdb);
    CHECK_SODA_ENABLED(coll->sdb->con);

    if (NULL != options)
    {
        workopts = options;
    }
    else
    {
        tmpopts = OcilibSodaOptionsCreate(coll->sdb);
        CHECK_NULL(tmpopts);

        workopts = tmpopts;
    }

    opthandle = workopts->handle;

    ALLOC_HANDLE(OCI_IPC_SODA_DOC, doc);
    doc->sdb = coll->sdb;

    OCI_CALL(oci_ret, OCISodaFindOne, coll->sdb->con->handle,
             coll->handle,
             opthandle,
             (ub4)OCILIB_SODA_DOC_FLAGS(coll->sdb),
             &doc->handle,
             CTX_ERR,
             OCI_DEFAULT
             );

    if (OCI_NO_DATA == oci_ret)
    {
        OcilibSodaDocumentFree(doc);
        doc = NULL;
        JUMP_CLEANUP();
    }

    if (OCI_SUCCESS != oci_ret && OCI_SUCCESS_WITH_INFO != oci_ret)
    {
        THROW(OcilibExceptionOCI, oci_ret);
    }

    CHECK(NULL != doc->handle);

    CHECK(NULL != OcilibSodaDocumentInitialize(doc->sdb, doc, doc->handle, NULL, 0, NULL, 0));

    SET_RETVAL(doc);

    CLEANUP_AND_EXIT_FUNC
    (
        if (NULL != tmpopts)
        {
            OcilibSodaOptionsFree(tmpopts);
        }

        if (FAILURE && NULL != doc)
        {
            OcilibSodaDocumentFree(doc);
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaCollectionFindOneByKey
 * --------------------------------------------------------------------------------------------- */

OCI_SodaDocument* OcilibSodaCollectionFindOneByKey
(
    OCI_SodaCollection* coll,
    const OCI_Char    * key
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_SodaDocument*, NULL,
        /* context */ OCI_IPC_SODA_COLL, coll
    );

    OCI_SodaDocument* doc     = NULL;
    sword             oci_ret = 0;
    OCISodaDoc      * handle  = NULL;

    CHECK_PTR(OCI_IPC_SODA_COLL, coll);
    CHECK_PTR(OCI_IPC_STRING, key);
    CHECK_PTR(OCI_IPC_SODA_DB, coll->sdb);
    CHECK_SODA_ENABLED(coll->sdb->con);

    OCI_CALL(oci_ret, OCISodaFindOneWithKey, coll->sdb->con->handle,
             coll->handle,
             (const OraText*)(key),
             (ub4)OcilibStringDBSize(key),
             (ub4)OCILIB_SODA_DOC_FLAGS(coll->sdb),
             &handle,
             CTX_ERR,
             OCI_DEFAULT
             );

    if (OCI_NO_DATA == oci_ret)
    {
        JUMP_CLEANUP();
    }

    if (OCI_SUCCESS != oci_ret && OCI_SUCCESS_WITH_INFO != oci_ret)
    {
        THROW(OcilibExceptionOCI, oci_ret);
    }

    CHECK(NULL != handle);

    doc = OcilibSodaDocumentInitialize(coll->sdb, NULL, handle, NULL, 0, NULL, 0);

    SET_RETVAL(doc);

    CLEANUP_AND_EXIT_FUNC
    (

        if (FAILURE && NULL != doc)
        {
            OcilibSodaDocumentFree(doc);
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaCollectionDocumentCount
 * --------------------------------------------------------------------------------------------- */

OCI_UInt64 OcilibSodaCollectionDocumentCount
(
    OCI_SodaCollection * coll,
    OCI_SodaOptions    * options
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_UInt64, 0,
        /* context */ OCI_IPC_SODA_COLL, coll
    );

    OCI_SodaOptions        * tmpopts   = NULL;
    OCI_SodaOptions        * workopts  = NULL;
    OCISodaOperationOptions* opthandle = NULL;
    ub8                      numdocs   = 0;

    CHECK_PTR(OCI_IPC_SODA_COLL, coll);
    CHECK_PTR(OCI_IPC_SODA_DB, coll->sdb);
    CHECK_SODA_ENABLED(coll->sdb->con);

    if (NULL != options)
    {
        workopts = options;
    }
    else
    {
        tmpopts = OcilibSodaOptionsCreate(coll->sdb);
        CHECK_NULL(tmpopts);

        workopts = tmpopts;
    }

    opthandle = workopts->handle;

    CHECK_OCI
    (
        OCISodaDocCount,
        coll->sdb->con->handle,
        coll->handle,
        opthandle,
        &numdocs,
        CTX_ERR,
        OCI_DEFAULT
    );

    SET_RETVAL((OCI_UInt64)numdocs);

    CLEANUP_AND_EXIT_FUNC
    (
        if (NULL != tmpopts)
        {
            OcilibSodaOptionsFree(tmpopts);
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaCollectionDocumentCountWithFilter
 * --------------------------------------------------------------------------------------------- */

OCI_UInt64 OcilibSodaCollectionDocumentCountWithFilter
(
    OCI_SodaCollection* coll,
    const OCI_Char    * filterSpec
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_UInt64, 0,
        /* context */ OCI_IPC_SODA_COLL, coll
    );

    ub8 numdocs = 0;

    CHECK_PTR(OCI_IPC_SODA_COLL, coll);
    CHECK_PTR(OCI_IPC_STRING, filterSpec);
    CHECK_PTR(OCI_IPC_SODA_DB, coll->sdb);
    CHECK_SODA_ENABLED(coll->sdb->con);

    CHECK_OCI
    (
        OCISodaDocCountWithFilter,
        coll->sdb->con->handle,
        coll->handle,
        (const OraText*)(filterSpec),
        (ub4)OcilibStringDBSize(filterSpec),
        &numdocs,
        CTX_ERR,
        OCI_DEFAULT
    );

    SET_RETVAL((OCI_UInt64)numdocs);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaCollectionReplaceOne
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibSodaCollectionReplaceOne
(
    OCI_SodaCollection * coll,
    OCI_SodaOptions    * options,
    OCI_SodaDocument   * doc,
    OCI_Boolean          refresh
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_SODA_COLL, coll
    );

    boolean                  replaced  = FALSE;
    OCI_SodaOptions        * tmpopts   = NULL;
    OCI_SodaOptions        * workopts  = NULL;
    OCISodaOperationOptions* opthandle = NULL;

    CHECK_PTR(OCI_IPC_SODA_COLL, coll);
    CHECK_PTR(OCI_IPC_SODA_DOC, doc);
    CHECK_PTR(OCI_IPC_SODA_DB, coll->sdb);
    CHECK_SODA_ENABLED(coll->sdb->con);

    if (NULL != options)
    {
        workopts = options;
    }
    else
    {
        tmpopts = OcilibSodaOptionsCreate(coll->sdb);
        CHECK_NULL(tmpopts);

        workopts = tmpopts;
    }

    opthandle = workopts->handle;

    if (refresh)
    {
        OCISodaDoc *reshandle = doc->handle;

        CHECK_OCI
        (
            OCISodaReplOneAndGet,
            coll->sdb->con->handle,
            coll->handle,
            opthandle,
            &reshandle,
            &replaced,
            CTX_ERR,
            OCI_DEFAULT
        );

        if (replaced)
        {
            CHECK(OcilibSodaDocumentRefreshMetadata(doc, reshandle));
        }
    }
    else
    {
        CHECK_OCI
        (
            OCISodaReplOne,
            coll->sdb->con->handle,
            coll->handle,
            opthandle,
            doc->handle,
            &replaced,
            CTX_ERR,
            OCI_DEFAULT
        );
    }

    SET_RETVAL((OCI_Boolean)replaced);

    CLEANUP_AND_EXIT_FUNC
    (
        if (NULL != tmpopts)
        {
            OcilibSodaOptionsFree(tmpopts);
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaCollectionReplaceOneByKey
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibSodaCollectionReplaceOneByKey
(
    OCI_SodaCollection* coll,
    const OCI_Char    * key,
    OCI_SodaDocument  * doc,
    OCI_Boolean         refresh
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_SODA_COLL, coll
    );

    boolean   replaced = FALSE;
    dbtext  * dbkey    = NULL;
    OCI_Int32 dbkeylen = -1;

    CHECK_PTR(OCI_IPC_SODA_COLL, coll);
    CHECK_PTR(OCI_IPC_STRING, key);
    CHECK_PTR(OCI_IPC_SODA_DOC, doc);
    CHECK_PTR(OCI_IPC_SODA_DB, coll->sdb);
    CHECK_SODA_ENABLED(coll->sdb->con);

    dbkey    = (dbtext *) (key);
    dbkeylen = OcilibStringDBSize(key);

    if (refresh)
    {
        OCISodaDoc *reshandle = doc->handle;

        CHECK_OCI
        (
            OCISodaReplOneAndGetWithKey,
            coll->sdb->con->handle,
            coll->handle,
            (const OraText*)dbkey,
            (ub4)dbkeylen,
            &reshandle,
            &replaced,
            CTX_ERR,
            OCI_DEFAULT
        );

        if (replaced)
        {
            CHECK(OcilibSodaDocumentRefreshMetadata(doc, reshandle));
        }
    }
    else
    {
        CHECK_OCI
        (
            OCISodaReplOneWithKey,
            coll->sdb->con->handle,
            coll->handle,
            (const OraText*)dbkey,
            (ub4)dbkeylen,
            doc->handle,
            &replaced,
            CTX_ERR,
            OCI_DEFAULT
        );
    }

    SET_RETVAL((OCI_Boolean)replaced);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaCollectionRemove
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibSodaCollectionRemove
(
    OCI_SodaCollection * coll,
    OCI_SodaOptions    * options,
    OCI_UInt64         * count
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_SODA_COLL, coll
    );

    OCI_SodaOptions        * tmpopts   = NULL;
    OCI_SodaOptions        * workopts  = NULL;
    OCISodaOperationOptions* opthandle = NULL;
    ub8                      numdocs   = 0;

    CHECK_PTR(OCI_IPC_SODA_COLL, coll);
    CHECK_PTR(OCI_IPC_SODA_DB, coll->sdb);
    CHECK_SODA_ENABLED(coll->sdb->con);

    if (NULL != options)
    {
        workopts = options;
    }
    else
    {
        tmpopts = OcilibSodaOptionsCreate(coll->sdb);
        CHECK_NULL(tmpopts);

        workopts = tmpopts;
    }

    opthandle = workopts->handle;

    CHECK_OCI
    (
        OCISodaRemove,
        coll->sdb->con->handle,
        coll->handle,
        opthandle,
        &numdocs,
        CTX_ERR,
        OCI_DEFAULT
    );

    if (NULL != count)
    {
        *count = (OCI_UInt64)numdocs;
    }

    SET_SUCCESS();

    CLEANUP_AND_EXIT_FUNC
    (
        if (NULL != tmpopts)
        {
            OcilibSodaOptionsFree(tmpopts);
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaCollectionRemoveOneByKey
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibSodaCollectionRemoveOneByKey
(
    OCI_SodaCollection* coll,
    const OCI_Char    * key
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_SODA_COLL, coll
    );

    boolean removed = FALSE;

    CHECK_PTR(OCI_IPC_SODA_COLL, coll);
    CHECK_PTR(OCI_IPC_STRING, key);
    CHECK_PTR(OCI_IPC_SODA_DB, coll->sdb);
    CHECK_SODA_ENABLED(coll->sdb->con);

    CHECK_OCI
    (
        OCISodaRemoveOneWithKey,
        coll->sdb->con->handle,
        coll->handle,
        (const OraText*)(key),
        (ub4)OcilibStringDBSize(key),
        &removed,
        CTX_ERR,
        OCI_DEFAULT
    );

    SET_RETVAL((OCI_Boolean)removed);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaCollectionInsertMany
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibSodaCollectionInsertMany
(
    OCI_SodaCollection * coll,
    OCI_SodaDocument  ** docs,
    OCI_UInt32           count,
    OCI_Boolean          refresh
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_SODA_COLL, coll
    );

    OCISodaDoc          **handles        = NULL;
    OCISodaOutputOptions *outopts        = NULL;
    OCI_UInt32            i              = 0;
    OCI_Boolean           result_handles = FALSE;

    CHECK_PTR(OCI_IPC_SODA_COLL, coll);
    CHECK(NULL != docs);
    CHECK_PTR(OCI_IPC_SODA_DB, coll->sdb);
    CHECK_SODA_ENABLED(coll->sdb->con);
    CHECK(count > 0);

    handles = OcilibMemoryAlloc(coll->sdb->env, OCI_IPC_VOID, sizeof(*handles), count, TRUE);

    CHECK_NULL(handles);

    CHECK
    (
        OcilibMemoryAllocHandle
        (
            coll->sdb->env,
            (dvoid *)coll->sdb->env->handle,
            (dvoid **)&outopts,
            OCI_HTYPE_SODA_OUTPUT_OPTIONS
        )
    );

    for (i = 0; i < count; i++)
    {
        CHECK_PTR(OCI_IPC_SODA_DOC, docs[i]);
        handles[i] = docs[i]->handle;
    }

    if (refresh)
    {
        CHECK_OCI
        (
            OCISodaBulkInsertAndGet,
            coll->sdb->con->handle,
            coll->handle,
            handles,
            (ub4)count,
            outopts,
            CTX_ERR,
            OCI_DEFAULT
        );
    }
    else
    {
        CHECK_OCI
        (
            OCISodaBulkInsert,
            coll->sdb->con->handle,
            coll->handle,
            handles,
            (ub4)count,
            outopts,
            CTX_ERR,
            OCI_DEFAULT
        );
    }

    if (refresh)
    {
        /* the array entries are consumable result handles once insert-and-get succeeds */

        result_handles = TRUE;

        for (i = 0; i < count; i++)
        {
            OCISodaDoc *resh = handles[i];

            handles[i] = NULL;   /* the refresh releases it on every path */

            CHECK(OcilibSodaDocumentRefreshMetadata(docs[i], resh));
        }
    }

    SET_SUCCESS();

    CLEANUP_AND_EXIT_FUNC
    (
        if (result_handles && NULL != handles)
        {
            /* unconsumed result handles: entries before the failure point are NULLed
               as consumed; the array itself is released below either way */

            for (i = 0; i < count; i++)
            {
                if (NULL != handles[i])
                {
                    OcilibMemoryFreeHandle(coll->sdb->env, (dvoid *)handles[i], OCI_HTYPE_SODA_DOCUMENT);
                }
            }
        }
        if (NULL != outopts)
        {
            OcilibMemoryFreeHandle(coll->sdb->env, (dvoid *)outopts, OCI_HTYPE_SODA_OUTPUT_OPTIONS);
        }
        if (NULL != handles)
        {
            OcilibMemoryFree(coll->sdb->env, handles);
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaCollectionCreateIndex
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibSodaCollectionCreateIndex
(
    OCI_SodaCollection * coll,
    const OCI_Char     * indexSpec
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_SODA_COLL, coll
    );

    CHECK_PTR(OCI_IPC_SODA_COLL, coll);
    CHECK_PTR(OCI_IPC_STRING, indexSpec);
    CHECK_PTR(OCI_IPC_SODA_DB, coll->sdb);
    CHECK_SODA_ENABLED(coll->sdb->con);

    CHECK_OCI
    (
        OCISodaIndexCreate,
        coll->sdb->con->handle,
        coll->handle,
        (const OraText*)(indexSpec),
        (ub4)OcilibStringDBSize(indexSpec),
        CTX_ERR,
        OCI_SODA_ATOMIC_COMMIT
    );

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaCollectionDropIndex
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibSodaCollectionDropIndex
(
    OCI_SodaCollection * coll,
    const OCI_Char     * name
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_SODA_COLL, coll
    );

    boolean dropped = FALSE;

    CHECK_PTR(OCI_IPC_SODA_COLL, coll);
    CHECK_PTR(OCI_IPC_STRING, name);
    CHECK_PTR(OCI_IPC_SODA_DB, coll->sdb);
    CHECK_SODA_ENABLED(coll->sdb->con);

    CHECK_OCI
    (
        OCISodaIndexDrop,
        coll->sdb->con->handle,
        (OraText*)(name),
        (ub4)OcilibStringDBSize(name),
        &dropped,
        CTX_ERR,
        OCI_SODA_ATOMIC_COMMIT
    );

    SET_RETVAL((OCI_Boolean)dropped);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaCollectionGetDataGuide
 * --------------------------------------------------------------------------------------------- */

OCI_SodaDocument * OcilibSodaCollectionGetDataGuide
(
    OCI_SodaCollection * coll
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_SodaDocument*, NULL,
        /* context */ OCI_IPC_SODA_COLL, coll
    );

    OCI_SodaDocument *doc     = NULL;
    OCISodaDoc       *handle  = NULL;
    sword             oci_ret = 0;

    CHECK_PTR(OCI_IPC_SODA_COLL, coll);
    CHECK_PTR(OCI_IPC_SODA_DB, coll->sdb);
    CHECK_SODA_ENABLED(coll->sdb->con);

    OCI_CALL(oci_ret, OCISodaDataGuideGet, coll->sdb->con->handle,
             coll->handle,
             0,
             &handle,
             CTX_ERR,
             OCI_DEFAULT
             );

    if (OCI_NO_DATA == oci_ret)
    {
        OcilibErrorResetSource(NULL, coll);
        SET_RETVAL(NULL);
    }
    else if (OCI_SUCCESS != oci_ret && OCI_SUCCESS_WITH_INFO != oci_ret)
    {
        THROW(OcilibExceptionOCI, oci_ret);
    }
    else
    {
        CHECK(NULL != handle);

        doc = OcilibSodaDocumentInitialize(coll->sdb, NULL, handle, NULL, 0, NULL, 0);

        SET_RETVAL(doc);
    }

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaCollectionSave
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibSodaCollectionSave
(
    OCI_SodaCollection * coll,
    OCI_SodaDocument   * doc,
    OCI_Boolean          refresh
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_SODA_COLL, coll
    );

    /* NULL unless the wide charset save emulation performs its lookup:
       released in the cleanup section on every path */

    OCI_SodaDocument *found = NULL;

    CHECK_PTR(OCI_IPC_SODA_COLL, coll);
    CHECK_PTR(OCI_IPC_SODA_DOC, doc);
    CHECK_PTR(OCI_IPC_SODA_DB, coll->sdb);
    CHECK_SODA_ENABLED(coll->sdb->con);

    if (refresh)
    {
#if defined(OCI_CHARSET_WIDE)

        /* OCISodaSaveAndGet() crashes in UTF-16 environments (OCI bug):
           save then emulate the get with a lookup */

        CHECK_OCI
        (
            OCISodaSave,
            coll->sdb->con->handle,
            coll->handle,
            doc->handle,
            CTX_ERR,
            OCI_DEFAULT
        );

        const OCI_Char *key = OcilibSodaDocumentGetKey(doc);

        CHECK(NULL != key);

        found = OcilibSodaCollectionFindOneByKey(coll, key);
        CHECK_NULL(found);

        OCISodaDoc *fresh = found->handle;
        found->handle = NULL;    /* consumed by RefreshMetadata */

        CHECK(OcilibSodaDocumentRefreshMetadata(doc, fresh));

#else

        OCISodaDoc *reshandle = doc->handle;

        CHECK_OCI
        (
            OCISodaSaveAndGet,
            coll->sdb->con->handle,
            coll->handle,
            &reshandle,
            CTX_ERR,
            OCI_DEFAULT
        );

        CHECK(OcilibSodaDocumentRefreshMetadata(doc, reshandle));

#endif
    }
    else
    {
        CHECK_OCI
        (
            OCISodaSave,
            coll->sdb->con->handle,
            coll->handle,
            doc->handle,
            CTX_ERR,
            OCI_DEFAULT
        );
    }

    SET_SUCCESS();

    CLEANUP_AND_EXIT_FUNC
    (
        if (NULL != found)
        {
            OcilibSodaDocumentFree(found);
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaCollectionListIndexes
 * --------------------------------------------------------------------------------------------- */

OCI_StringList* OcilibSodaCollectionListIndexes
(
    OCI_SodaCollection * coll
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_StringList*, NULL,
        /* context */ OCI_IPC_SODA_COLL, coll
    );

    OCIColl   *list  = NULL;
    OCI_Char **names = NULL;
    sb4        size  = 0;
    sb4        i     = 0;
    OCI_UInt32 found = 0;

    CHECK_PTR(OCI_IPC_SODA_COLL, coll);
    CHECK_PTR(OCI_IPC_SODA_DB, coll->sdb);
    CHECK_SODA_ENABLED(coll->sdb->con);

    CHECK_OCI
    (
        OCISodaIndexList,
        coll->sdb->con->handle,
        coll->handle,
        (ub4)0,
        &list,
        CTX_ERR,
        OCI_DEFAULT
    );

    CHECK_OCI
    (
        OCICollSize,
        coll->sdb->env->handle, CTX_ERR,
        list,
        &size
    );

    names = OcilibMemoryAlloc(coll->sdb->env, OCI_IPC_VOID, sizeof(*names),
                              (OCI_UInt32)(size > 0 ? size : 1), TRUE);

    CHECK_NULL(names);

    for (i = 0; i < size; i++)
    {
        dvoid     *elem    = NULL;
        dvoid     *elemind = NULL;
        boolean    exists  = FALSE;
        OCI_UInt32 bufsize = 0;

        CHECK_OCI
        (
            OCICollGetElem,
            coll->sdb->env->handle, CTX_ERR,
            list,
            i,
            &exists,
            &elem,
            &elemind
        );

        if (exists && NULL != elem)
        {
            /* elements are OCIString*: *elem is the handle itself */
            names[found] = OcilibStringFromStringPtr(coll->sdb->env,
                                                     *(OCIString **)elem,
                                                     &names[found],
                                                     &bufsize);
            CHECK_NULL(names[found]);
            found++;
        }
    }

    /* the list handle adopts the array in all cases - including failure */

    SET_RETVAL(OcilibStringListCreate(coll->sdb->env, names, found));
    names = NULL;

    CLEANUP_AND_EXIT_FUNC
    (
        if (NULL != list)
        {
            sword ret;

            OCI_CALL(ret, OCIObjectFree, coll->sdb->env->handle, CTX_ERR,
                     (dvoid *)list, (ub2)0);
        }
        if (NULL != names)
        {
            OCI_UInt32 j;
            for (j = 0; j < found; j++)
            {
                if (NULL != names[j])
                {
                    OcilibMemoryFree(coll->sdb->env, names[j]);
                }
            }
            OcilibMemoryFree(coll->sdb->env, names);
        }
    );
}
