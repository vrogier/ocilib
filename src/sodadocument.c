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

#include "sodadocument.h"

#include "macros.h"
#include "memory.h"
#include "sodadatabase.h"
#include "stringutils.h"
#include "json.h"

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaDocumentRefreshContent
 * --------------------------------------------------------------------------------------------- */

static OCI_Boolean OcilibSodaDocumentRefreshContent
(
    OCI_SodaDocument* doc
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_SODA_DOC, doc
    );

    void      * data    = NULL;
    ub4         size    = 0;
    OCI_Boolean is_json = FALSE;

    CHECK_PTR(OCI_IPC_SODA_DOC, doc);

    if (doc->sdb->con->env->version_runtime >= OCI_23_4)
    {
        boolean flag      = 0;
        ub4     flag_size = sizeof(flag);
        sword   res       = doc->sdb->con->env->api->OCIAttrGet
                            (
                                (dvoid*)doc->handle,
                                (ub4)OCI_HTYPE_SODA_DOCUMENT,
                                (dvoid*)&flag,
                                (ub4*)&flag_size,
                                (ub4)OCI_ATTR_SODA_JSON_DESC,
                                CTX_ERR
                            );

        if (OCI_SUCCESS == res)
        {
            is_json = (flag != 0);
        }
    }

    CHECK_ATTRIB_GET
    (
        OCI_HTYPE_SODA_DOCUMENT,
        OCI_ATTR_SODA_CONTENT,
        doc->handle,
        &data,
        &size
    );

    doc->content_is_json = is_json;
    doc->content         = data;
    doc->content_len     = is_json ? 0 : size;

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaDocumentInitialize
 * --------------------------------------------------------------------------------------------- */

OCI_SodaDocument* OcilibSodaDocumentInitialize
(
    OCI_SodaDatabase * sdb,
    OCI_SodaDocument * doc,
    OCISodaDoc       * handle,
    const void       * content,
    OCI_UInt32         contentSize,
    const OCI_Char   * key,
    ub4                docFlags
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_SodaDocument*, NULL,
        /* context */ OCI_IPC_SODA_DB, sdb
    );

    OCISodaDoc * newHandle      = handle;
    OCI_Json   * src            = NULL;
    OCI_Json   * dest           = NULL;
    const void * newContent     = content;
    OCI_UInt32   newContentSize = contentSize;
    dbtext     * dbkey          = NULL;
    OCI_Int32    dbkeylen       = -1;

    OCI_Boolean alloc = FALSE;
    CHECK_PTR(OCI_IPC_SODA_DB, sdb);

    alloc = (NULL == doc);

    ALLOC_HANDLE(OCI_IPC_SODA_DOC, doc);

    if (docFlags == OCI_SODA_JSON_DESC)
    {
        newContent     = NULL;
        newContentSize = 0;
    }

    if (NULL != newContent && 0 == newContentSize)
    {
        newContentSize = (OCI_UInt32) (ostrlen((const OCI_Char *) newContent) * sizeof(OCI_Char));
    }

    if (NULL == newHandle)
    {
        if (NULL != key)
        {
            dbkey    = (dbtext *) (key);
            dbkeylen = OcilibStringDBSize(key);
        }

        /* an empty key is invalid input for OCISodaDocCreateWithKey() — */
        /* it is semantically meaningless for a keyed document and insert */
        /* operations reject it server-side; create keyless docs instead  */

        if (NULL != dbkey && dbkeylen > 0)
        {
            CHECK_OCI
            (
                OCISodaDocCreateWithKey,
                sdb->env->handle,
                newContent,
                (ub4)newContentSize,
                (const OraText*)dbkey,
                (ub4)dbkeylen,
                (ub4)docFlags,
                &newHandle,
                CTX_ERR,
                OCI_DEFAULT
            );
        }
        else
        {
            CHECK_OCI
            (
                OCISodaDocCreate,
                sdb->env->handle,
                newContent,
                (ub4)newContentSize,
                (ub4)docFlags,
                &newHandle,
                CTX_ERR,
                OCI_DEFAULT
            );
        }
    }

    doc->sdb    = sdb;
    doc->handle = newHandle;

    FREE(doc->key);
    FREE(doc->version);
    FREE(doc->created_on);
    FREE(doc->last_modified);
    FREE(doc->media_type);

    if (NULL != doc->content_text && doc->content_text != (OCI_Char*)doc->content)
    {
        FREE(doc->content_text);
    }

    if (NULL != doc->json)
    {
        OcilibJsonFree(doc->json);
        doc->json = NULL;
    }

    doc->content      = NULL;
    doc->content_len  = 0;
    doc->content_text = NULL;

    CHECK(OcilibSodaDocumentRefreshContent(doc));

    if (NULL == handle && OCI_SODA_JSON_DESC == docFlags && NULL != doc->content)
    {
        ALLOC_HANDLE(OCI_IPC_JSON, src);
        src = OcilibJsonInitialize(sdb->con, src, ((OCI_Json*)content)->handle);
        CHECK_NULL(src);

        ALLOC_HANDLE(OCI_IPC_JSON, dest);
        dest = OcilibJsonInitialize(sdb->con, dest, (OCIJson*)doc->content);
        CHECK_NULL(dest);

        CHECK(OcilibJsonCopy(dest, src));
    }

    SET_RETVAL(doc);

    CLEANUP_AND_EXIT_FUNC
    (

        if (NULL != src)
        {
            OcilibJsonFree(src);
        }

        if (NULL != dest)
        {
            OcilibJsonFree(dest);
        }

        if (FAILURE && alloc && NULL != doc)
        {
            OcilibSodaDocumentFree(doc);
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaDocumentCreateFromText
 * --------------------------------------------------------------------------------------------- */

OCI_SodaDocument* OcilibSodaDocumentCreateFromText
(
    OCI_SodaDatabase * sdb,
    const OCI_Char   * content,
    OCI_UInt32         contentSize,
    const OCI_Char   * key
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_SodaDocument*, NULL,
        /* context */ OCI_IPC_SODA_DB, sdb
    );

    CHECK_PTR(OCI_IPC_SODA_DB, sdb);
    CHECK_SODA_ENABLED(sdb->con);

    SET_RETVAL(OcilibSodaDocumentInitialize(sdb, NULL, NULL, content, contentSize, key, OCI_DEFAULT));

    EXIT_FUNC();

}

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaDocumentCreateFromJson
 * --------------------------------------------------------------------------------------------- */

OCI_SodaDocument* OcilibSodaDocumentCreateFromJson
(
    OCI_SodaDatabase * sdb,
    OCI_Json         * json,
    const OCI_Char   * key
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_SodaDocument*, NULL,
        /* context */ OCI_IPC_SODA_DB, sdb
    );

    CHECK_PTR(OCI_IPC_SODA_DB, sdb);
    CHECK_PTR(OCI_IPC_JSON, json);
    CHECK_SODA_ENABLED(sdb->con);
    CHECK_FEATURE(sdb->con, OCI_FEATURE_JSON, OCI_23_4);

    SET_RETVAL(OcilibSodaDocumentInitialize(sdb, NULL, NULL, json, 0, key, OCI_SODA_JSON_DESC));

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaDocumentFree
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibSodaDocumentFree
(
    OCI_SodaDocument* doc
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_SODA_DOC, doc
    );

    CHECK_PTR(OCI_IPC_SODA_DOC, doc);

    if (NULL != doc->json)
    {
        OcilibJsonFree(doc->json);
    }

    if (NULL != doc->handle)
    {
        OcilibMemoryFreeHandle(doc->sdb->env, (dvoid*)doc->handle, OCI_HTYPE_SODA_DOCUMENT);
    }

    OcilibErrorResetSource(NULL, doc);

    if (NULL != doc->content_text && doc->content_text != (OCI_Char*)doc->content)
    {
        FREE(doc->content_text);
    }

    doc->content = NULL;

    FREE(doc->key);
    FREE(doc->version);
    FREE(doc->created_on);
    FREE(doc->last_modified);
    FREE(doc->media_type);
    FREE(doc);

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaDocumentGetKey
 * --------------------------------------------------------------------------------------------- */

const OCI_Char* OcilibSodaDocumentGetKey
(
    OCI_SodaDocument* doc
)
{
    GET_PROP_STRING_CACHED
    (
        OCI_IPC_SODA_DOC,
        doc,
        key,
        doc->sdb->con,
        doc->handle,
        OCI_HTYPE_SODA_DOCUMENT,
        OCI_ATTR_SODA_KEY,
        FALSE
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaDocumentGetVersion
 * --------------------------------------------------------------------------------------------- */

const OCI_Char* OcilibSodaDocumentGetVersion
(
    OCI_SodaDocument* doc
)
{
    GET_PROP_STRING_CACHED
    (
        OCI_IPC_SODA_DOC,
        doc,
        version,
        doc->sdb->con,
        doc->handle,
        OCI_HTYPE_SODA_DOCUMENT,
        OCI_ATTR_SODA_VERSION,
        FALSE
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaDocumentGetCreatedOn
 * --------------------------------------------------------------------------------------------- */

const OCI_Char* OcilibSodaDocumentGetCreatedOn
(
    OCI_SodaDocument* doc
)
{
    GET_PROP_STRING_CACHED
    (
        OCI_IPC_SODA_DOC,
        doc,
        created_on,
        doc->sdb->con,
        doc->handle,
        OCI_HTYPE_SODA_DOCUMENT,
        OCI_ATTR_SODA_CREATE_TIMESTAMP,
        FALSE
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaDocumentGetLastModified
 * --------------------------------------------------------------------------------------------- */

const OCI_Char* OcilibSodaDocumentGetLastModified
(
    OCI_SodaDocument* doc
)
{
    GET_PROP_STRING_CACHED
    (
        OCI_IPC_SODA_DOC,
        doc,
        last_modified,
        doc->sdb->con,
        doc->handle,
        OCI_HTYPE_SODA_DOCUMENT,
        OCI_ATTR_SODA_LASTMOD_TIMESTAMP,
        FALSE
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaDocumentGetMediaType
 * --------------------------------------------------------------------------------------------- */

const OCI_Char* OcilibSodaDocumentGetMediaType
(
    OCI_SodaDocument* doc
)
{
    GET_PROP_STRING_CACHED
    (
        OCI_IPC_SODA_DOC,
        doc,
        media_type,
        doc->sdb->con,
        doc->handle,
        OCI_HTYPE_SODA_DOCUMENT,
        OCI_ATTR_SODA_MEDIA_TYPE,
        FALSE
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaDocumentRefreshMetadata
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibSodaDocumentRefreshMetadata
(
    OCI_SodaDocument* doc,
    OCISodaDoc      * reshandle
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_SODA_DOC, doc
    );

    /* initialized before any validation failure can jump to the cleanup section,
       which references them */

    OCISodaDoc* dochandle = NULL;
    OCISodaDoc* swapped   = NULL;

    CHECK_PTR(OCI_IPC_SODA_DOC, doc);
    CHECK_PTR(OCI_IPC_SODA_DB, doc->sdb);

    if (NULL != reshandle)
    {
        dochandle   = doc->handle;
        swapped     = reshandle;
        doc->handle = reshandle;

        FREE(doc->key);
        FREE(doc->version);
        FREE(doc->created_on);
        FREE(doc->last_modified);
        FREE(doc->media_type);

        /* failure propagation keys on the boolean populate, never on nullness:
           version/timestamps are legitimately empty server-side on json collections,
           so a NULL cache after a successful read is absence, not failure.
           the cache fields are always NULL here, so the scratch size needs no reset */

        OCI_UInt32 size = 0;

        CHECK(OcilibStringGetAttribute(doc->sdb->con, doc->handle, OCI_HTYPE_SODA_DOCUMENT,
                                       OCI_ATTR_SODA_KEY, &doc->key, &size, FALSE));
        CHECK(OcilibStringGetAttribute(doc->sdb->con, doc->handle, OCI_HTYPE_SODA_DOCUMENT,
                                       OCI_ATTR_SODA_VERSION, &doc->version, &size, FALSE));
        CHECK(OcilibStringGetAttribute(doc->sdb->con, doc->handle, OCI_HTYPE_SODA_DOCUMENT,
                                       OCI_ATTR_SODA_CREATE_TIMESTAMP, &doc->created_on, &size, FALSE));
        CHECK(OcilibStringGetAttribute(doc->sdb->con, doc->handle, OCI_HTYPE_SODA_DOCUMENT,
                                       OCI_ATTR_SODA_LASTMOD_TIMESTAMP, &doc->last_modified, &size, FALSE));
        CHECK(OcilibStringGetAttribute(doc->sdb->con, doc->handle, OCI_HTYPE_SODA_DOCUMENT,
                                       OCI_ATTR_SODA_MEDIA_TYPE, &doc->media_type, &size, FALSE));
    }

    SET_SUCCESS();

    CLEANUP_AND_EXIT_FUNC
    (
        if (NULL != swapped)
        {
            doc->handle = dochandle;

            OcilibMemoryFreeHandle(doc->sdb->env, (dvoid*)swapped, OCI_HTYPE_SODA_DOCUMENT);
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaDocumentGetText
 * --------------------------------------------------------------------------------------------- */

const OCI_Char* OcilibSodaDocumentGetText
(
    OCI_SodaDocument* doc
)
{
    ENTER_FUNC
    (
        /* returns */ const OCI_Char*, NULL,
        /* context */ OCI_IPC_SODA_DOC, doc
    );

    OCI_Json* json = NULL;

    CHECK_PTR(OCI_IPC_SODA_DOC, doc);

    if (NULL == doc->content_text)
    {
        if (doc->content_is_json)
        {
            CHECK(NULL != doc->content);

            ALLOC_HANDLE(OCI_IPC_JSON, json);
            json = OcilibJsonInitialize(doc->sdb->con, json, (OCIJson*)doc->content);
            CHECK(NULL != json);

            OCI_Size text_size = 0;

            CHECK(OcilibJsonToText(json, 0, NULL, &text_size));
            CHECK(text_size <= UINT_MAX);

            doc->content_text_size = (ub4) text_size;

            ALLOC_DATA(OCI_IPC_STRING, doc->content_text, doc->content_text_size + 1);

            text_size = (OCI_Size) doc->content_text_size + 1;

            CHECK(OcilibJsonToText(json, 0, doc->content_text, &text_size));

            OcilibJsonFree(json);
            json = NULL;
        }
        else
        {
#if defined(OCI_CHARSET_MBCS)

            doc->content_text_size = (ub4)dbcharcount(doc->content_len);

            ALLOC_DATA(OCI_IPC_STRING, doc->content_text, doc->content_text_size + 1);

            if (NULL != doc->content)
            {
                memcpy(doc->content_text, doc->content, (OCI_Size)doc->content_len);
            }

            doc->content_text[doc->content_text_size] = 0;

#else

            OCI_Int32 content_len = (OCI_Int32)dbcharcount(doc->content_len);

            if (NULL == doc->content || 0 == content_len)
            {
                doc->content_text = (OCI_Char*)OcilibMemoryAlloc(doc->sdb->env, OCI_IPC_STRING,
                                                                 sizeof(OCI_Char), 1, TRUE);
                CHECK(NULL != doc->content_text);
                doc->content_text_size = 0;
            }
            else
            {
                doc->content_text = OcilibStringDuplicateFromDBString(doc->sdb->env,
                                                                      (const dbtext*)doc->content,
                                                                      content_len);
                CHECK(NULL != doc->content_text);

                doc->content_text_size = (ub4)content_len;
            }

#endif
        }
    }

    SET_RETVAL(doc->content_text);

    CLEANUP_AND_EXIT_FUNC
    (
        if (NULL != json)
        {
            OcilibJsonFree(json);
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaDocumentGetJson
 * --------------------------------------------------------------------------------------------- */

OCI_Json* OcilibSodaDocumentGetJson
(
    OCI_SodaDocument* doc
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Json*, NULL,
        /* context */ OCI_IPC_SODA_DOC, doc
    );

    CHECK_PTR(OCI_IPC_SODA_DOC, doc);
    CHECK_FEATURE(doc->sdb->con, OCI_FEATURE_JSON, OCI_23_4);

    if (!doc->content_is_json)
    {
        SET_RETVAL(NULL);
    }
    else
    {
        CHECK(NULL != doc->content);

        if (NULL == doc->json)
        {
            doc->json = OcilibJsonInitialize(doc->sdb->con, NULL, (OCIJson*)doc->content);
            CHECK(NULL != doc->json);
        }

        SET_RETVAL(doc->json);
    }

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibSodaDocumentGetIsJson
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibSodaDocumentGetIsJson
(
    OCI_SodaDocument *doc
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_SODA_DOC, doc
    );

    const OCI_Char *media_type = NULL;

    CHECK_PTR(OCI_IPC_SODA_DOC, doc);

    media_type = OcilibSodaDocumentGetMediaType(doc);

    /* documents with no explicit media type are JSON by default in SODA */

    if (NULL == media_type || 0 == ostrcmp(media_type, OCI_TEXT("application/json")))
    {
        SET_SUCCESS();
    }

    EXIT_FUNC();
}
