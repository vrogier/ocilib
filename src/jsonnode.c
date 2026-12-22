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

#include "jsonnode.h"

#include "macros.h"
#include "stringutils.h"
#include "number.h"
#include "date.h"
#include "timestamp.h"
#include "interval.h"

#define OCL_JSON_NODE_NUMBER_SETTER(otype)                  \
        ENTER_FUNC                                          \
        (                                                   \
    /* returns */ OCI_Boolean, FALSE,                       \
    /* context */ OCI_IPC_JSON_NODE, node                   \
        );                                                  \
                                                            \
        CHECK(OcilibJsonNodeSetValue(node, otype, &value)); \
        SET_SUCCESS();                                      \
        EXIT_FUNC();                                        \


#define OCL_JSON_NODE_NUMBER_GETTER(otype)                 \
        ENTER_FUNC                                         \
        (                                                  \
    /* returns */ OCI_Boolean, FALSE,                      \
    /* context */ OCI_IPC_JSON_NODE, node                  \
        );                                                 \
                                                           \
        CHECK_PTR(OCI_IPC_VOID, value);                    \
        CHECK(OcilibJsonNodeGetValue(node, otype, value)); \
        SET_SUCCESS();                                     \
        EXIT_FUNC();

#if OCI_VERSION_COMPILE >= OCI_21_1

static OCI_Float JsonNodeDecodeCanonicalFloat
(
    const ub1 *src
)
{
    ub1       bytes[4];
    ub4       bits  = 0;
    OCI_Float value = 0.0f;

    const boolean positive = (0 != (src[0] & 0x80));

    for (int i = 0; i < 4; i++)
    {
        bytes[i] = positive ? src[i] : (ub1) ~src[i];
    }

    if (positive)
    {
        bytes[0] &= 0x7f;
    }

    bits = ((ub4) bytes[0] << 24) |
           ((ub4) bytes[1] << 16) |
           ((ub4) bytes[2] << 8)  |
           ((ub4) bytes[3]);

    memcpy(&value, &bits, sizeof(value));

    return value;
}

static OCI_Double JsonNodeDecodeCanonicalDouble
(
    const ub1 *src
)
{
    ub1        bytes[8];
    ub8        bits  = 0;
    OCI_Double value = 0.0;

    const boolean positive = (0 != (src[0] & 0x80));

    for (int i = 0; i < 8; i++)
    {
        bytes[i] = positive ? src[i] : (ub1) ~src[i];
    }

    if (positive)
    {
        bytes[0] &= 0x7f;
    }

    bits = ((ub8) bytes[0] << 56) |
           ((ub8) bytes[1] << 48) |
           ((ub8) bytes[2] << 40) |
           ((ub8) bytes[3] << 32) |
           ((ub8) bytes[4] << 24) |
           ((ub8) bytes[5] << 16) |
           ((ub8) bytes[6] << 8)  |
           ((ub8) bytes[7]);

    memcpy(&value, &bits, sizeof(value));

    return value;
}

/* legitimate NULL/absent jzn results still record a DOM error: drain it or the next
   mutating call fails spuriously */

static void JsonNodeDrainDomError
(
    JsonDomDoc *jdoc
)
{
    if (NULL != jdoc &&
        NULL != jdoc->mthds_jznDomDoc &&
        NULL != jdoc->mthds_jznDomDoc->jznDomGetError)
    {
        sword jerr = 0;

        JsonDomGetError(jdoc, &jerr, TRUE);
    }
}

/* cycle check for attach: walk up from the target itself. An owned value is detached,
   so a cycle means the target sits inside the value's own subtree. Drain after the
   walk: orphan/root parent lookups can leave a DOM error behind */

static OCI_Boolean JsonNodeReachesNode
(
    jznDomDoc  *jdoc,
    jznDomNode *from,
    jznDomNode *target
)
{
    jznDomNode  *cur   = from;
    OCI_Boolean  found = FALSE;

    while (NULL != cur)
    {
        if (cur == target)
        {
            found = TRUE;
            break;
        }

        cur = (jznDomNode *) JsonDomGetParent(jdoc, cur);
    }

    JsonNodeDrainDomError(jdoc);

    return found;
}

#endif

static void JsonNodeCacheStr
(
    OCI_JsonNode  *node,
    const oratext *src,
    OCI_Size       src_len
)
{
    if (NULL != node->str)
    {
        OcilibMemoryFree(node->json->env, node->str);
    }
    node->str = NULL;

    node->str = (OCI_Char *) OcilibMemoryAlloc(node->json->env, OCI_IPC_VOID,
                                               src_len + 1, sizeof(OCI_Char), TRUE);
    if (NULL != node->str)
    {
        /* JZN payloads are UTF-8 bytes whatever the environment charset */

        OcilibStringUTF8ToNative((const char *) src, src_len, node->str, src_len + 1);
    }
}

static void JsonNodeDropCachedStr
(
    OCI_JsonNode *node
)
{
    if (NULL != node->str)
    {
        OcilibMemoryFree(node->json->env, node->str);
        node->str = NULL;
    }
}

static oratext * JsonNodeGetMbcsString
(
    OCI_Environment *env,
    const OCI_Char  *value,
    OCI_UInt32       length,
    OCI_Size        *ora_len
)
{
    OCI_Int32 dbsize = (length > 0) ? (OCI_Int32)(length * sizeof(OCI_Char)) : -1;
    char     *mbstr  = OcilibStringGetDBMbcsString(env, value, &dbsize);

    if (NULL != ora_len)
    {
        *ora_len = (OCI_Size) dbsize;
    }

    return (oratext *) mbstr;
}

#if OCI_VERSION_COMPILE >= OCI_21_1

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeSpliceInObject
 * --------------------------------------------------------------------------------------------- */

static OCI_Boolean OcilibJsonNodeSpliceInObject
(
    jznDomDoc    *jdoc,
    jznDomObject *parent,
    jznDomNode   *old_node,
    jznDomNode   *new_node
)
{
    const ub4 count = JsonDomGetNumFields(jdoc, parent);

    for (ub4 pos = 0; pos < count; pos++)
    {
        jznDomNameValuePair nvp;

        memset(&nvp, 0, sizeof(nvp));

        if (1 != JsonDomGetFields(jdoc, parent, pos, 1, &nvp))
        {
            return FALSE;
        }

        if (nvp.node_jznDomNameValuePair == old_node)
        {
            return (0 == JsonDomPutFieldValue(jdoc, parent,
                                              nvp.name_jznDomNameValuePair.fnm_jznDomObjFieldName,
                                              (ub2) nvp.name_jznDomNameValuePair.len_jznDomObjFieldName,
                                              new_node));
        }
    }

    return FALSE;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeSpliceInArray
 * --------------------------------------------------------------------------------------------- */

static OCI_Boolean OcilibJsonNodeSpliceInArray
(
    jznDomDoc   *jdoc,
    jznDomArray *parent,
    jznDomNode  *old_node,
    jznDomNode  *new_node
)
{
    const ub4 count = JsonDomGetArraySize(jdoc, parent);

    for (ub4 pos = 0; pos < count; pos++)
    {
        if (JsonDomGetArrayElement(jdoc, parent, pos) == old_node)
        {
            return (0 != JsonDomReplaceItem(jdoc, parent, new_node, pos));
        }
    }

    return FALSE;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeSplice
 * --------------------------------------------------------------------------------------------- */

static int OcilibJsonNodeSplice
(
    OCI_JsonNode *node,
    jznDomNode   *hnd
)
{
/* repoint an attached node at new content: update the parent reference. Positions resolved
   at mutation time - sibling inserts/removes invalidate cached positions. Orphans must be
   returned to the DOM allocator explicitly.
   returns 1 on success, 0 on DOM failure, -1 when a non-owned detached node is rejected */

    jznDomDoc  *jdoc   = node->json ? node->json->jdoc : NULL;
    jznDomNode *parent = NULL;
    OCI_Boolean ok     = FALSE;

    if (NULL == jdoc || NULL == node->handle || NULL == hnd)
    {
        return 0;
    }

    parent = JsonDomGetParent(jdoc, (jznDomNode *) node->handle);

    if (NULL != parent)
    {
        switch (JsonDomGetNodeType(jdoc, parent))
        {
            case JZNDOM_OBJECT:
            {
                ok = OcilibJsonNodeSpliceInObject(jdoc, (jznDomObject *) parent,
                                                  (jznDomNode *) node->handle, hnd);
                break;
            }
            case JZNDOM_ARRAY:
            {
                ok = OcilibJsonNodeSpliceInArray(jdoc, (jznDomArray *) parent,
                                                 (jznDomNode *) node->handle, hnd);
                break;
            }
            case JZNDOM_UNKNOWN:
            case JZNDOM_SCALAR:
            default:
            {
                break;
            }
        }
    }
    else if (node->handle == JsonDomGetRoot(jdoc))
    {
        /* getting the parent of a root node is a legitimate NULL result that
           can still leave a DOM error behind */

        JsonNodeDrainDomError(jdoc);

        /* Oracle 21 implements jznDomSetRootNode as void: verify the root instead of the return value */

        JsonDomSetRoot(jdoc, hnd);
        ok = (JsonDomGetRoot(jdoc) == hnd);
    }
    else
    {
        /* orphan parent/root lookup is a legitimate NULL that can leave a DOM error behind */

        JsonNodeDrainDomError(jdoc);

        if (!node->owned)
        {
            /* replacement destroys a detached node: through an alias the owner would
               be left pointing at freed memory, and the rebound node would leak */

            JsonDomFreeNode(jdoc, hnd);
            return -1;
        }

        ok = (0 != JsonDomFreeNode(jdoc, (jznDomNode *) node->handle));
    }

    if (!ok)
    {
        JsonDomFreeNode(jdoc, hnd);
        return 0;
    }

    JsonNodeDropCachedStr(node);

    return 1;
}

#else

static int OcilibJsonNodeSplice
(
    OCI_JsonNode *node,
    jznDomNode   *hnd
)
{
    OCI_NOT_USED(node);
    OCI_NOT_USED(hnd);
    return 0;
}

#endif

static int OcilibJsonNodeSetTemporal
(
    OCI_JsonNode *node,
    jznvaltype    vtype,
    void         *hnd
)
{
#if OCI_VERSION_COMPILE >= OCI_21_1

    jznDomScalar *tmp = NULL;

    if (NULL == node || NULL == node->json || NULL == node->json->jdoc || NULL == hnd)
    {
        return 0;
    }

    tmp = JsonDomNewScalarVal(node->json->jdoc, vtype, hnd);

    if (NULL == tmp)
    {
        return 0;
    }

    const int rc = OcilibJsonNodeSplice(node, (jznDomNode *) tmp);

    if (1 != rc)
    {
        return rc;
    }

    node->handle = (jznDomNode *) tmp;

    return 1;

#else

    OCI_NOT_USED(node);
    OCI_NOT_USED(vtype);
    OCI_NOT_USED(hnd);
    return 0;

#endif
}

static OCI_JsonType OcilibJsonNodeGetScalarType
(
    OCI_JsonNode *node
);

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeInitialize
 * --------------------------------------------------------------------------------------------- */

OCI_JsonNode * OcilibJsonNodeInitialize
(
    OCI_Json    *json,
    JsonDomNode *handle,
    OCI_JsonType type,
    OCI_Boolean  owned
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_JsonNode*, NULL,
        /* context */ OCI_IPC_JSON, json
    );

    OCI_JsonNode *node = NULL;

    CHECK_PTR(OCI_IPC_JSON, json);

    ALLOC_HANDLE(OCI_IPC_JSON_NODE, node);

    node->json   = json;
    node->handle = handle;
    node->type   = type;
    node->str    = NULL;
    node->owned  = owned;

    if (NULL != json->jdoc && NULL != handle)
    {
        jznnodetype ntype = JsonDomGetNodeType(json->jdoc, (jznDomNode *) handle);

        switch (ntype)
        {
            case JZNDOM_OBJECT:
            {
                node->type = OCI_JNT_OBJECT;
                break;
            }
            case JZNDOM_ARRAY:
            {
                node->type = OCI_JNT_ARRAY;
                break;
            }
            case JZNDOM_SCALAR:
            {
                node->type = OcilibJsonNodeGetScalarType(node);
                break;
            }
            case JZNDOM_UNKNOWN:
            {
                break;
            }
            default:
            {
                break;
            }
        }
    }

    SET_RETVAL(node);

    CLEANUP_AND_EXIT_FUNC
    (
        if (FAILURE)
        {
            FREE(node);
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeFree
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonNodeFree
(
    OCI_JsonNode *node
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_JSON_NODE, node
    );

    CHECK_PTR(OCI_IPC_JSON_NODE, node);

    OcilibErrorResetSource(NULL, node);

#if OCI_VERSION_COMPILE >= OCI_21_1

    /* no DOM query here: owned nodes are reachable only through this wrapper and are
       freed outright, so destroying a stale alias is always safe */

    if (node->owned && NULL != node->handle && NULL != node->json && NULL != node->json->jdoc)
    {
        JsonDomFreeNode(node->json->jdoc, (jznDomNode *) node->handle);
    }

#endif

    JsonNodeDropCachedStr(node);

    FREE(node);

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeGetScalarType
 * --------------------------------------------------------------------------------------------- */

static OCI_JsonType OcilibJsonNodeGetScalarType
(
    OCI_JsonNode *node
)
{
#if OCI_VERSION_COMPILE >= OCI_21_1

    OCI_JsonType type = OCI_JNT_NULL;
    jznScalarVal sval;
    sword        res = 0;

    if (NULL == node || NULL == node->json || NULL == node->json->jdoc)
    {
        return OCI_JNT_NULL;
    }

    res = JsonDomGetScalarInfo(node->json->jdoc, (jznDomScalar*)node->handle, &sval);

    if (0 == res)
    {
        switch ((OCI_Int32) sval.type_jznScalarVal)
        {
            case JZNVAL_NULL:
                type = OCI_JNT_NULL;
                break;
            case JZNVAL_STRING:
                type = OCI_JNT_STRING;
                break;
            case JZNVAL_NUMBER:
            case JZNVAL_SINT:
            case JZNVAL_SLONG:
            case JZNVAL_UINT:
            case JZNVAL_ULONG:
            case JZNVAL_FLOAT:
            case JZNVAL_DOUBLE:
            case JZNVAL_CANONICAL_FLOAT:
            case JZNVAL_CANONICAL_DOUBLE:
            case JZNVAL_ORA_NUMBER:
            case JZNVAL_OCI_NUMBER:
                type = OCI_JNT_NUMBER;
                break;
            case JZNVAL_FALSE:
            case JZNVAL_TRUE:
            case JZNVAL_ORA_BOOLEAN:
                type = OCI_JNT_BOOLEAN;
                break;
            case JZNVAL_BINARY:
                type = OCI_JNT_BINARY;
                break;
            case JZNVAL_ORA_DATE:
            case JZNVAL_ANSI_DATE:
            case JZNVAL_OCI_DATE:
                type = OCI_JNT_DATE;
                break;
            case JZNVAL_ORA_TIMESTAMP:
            case JZNVAL_ORA_TIMESTAMPTZ:
            case JZNVAL_OCI_DATETIME:
                type = OCI_JNT_TIMESTAMP;
                break;
            case JZNVAL_ORA_YEARMONTH_DUR:
            case JZNVAL_ORA_DAYSECOND_DUR:
            case JZNVAL_OCI_INTERVAL:
                type = OCI_JNT_INTERVAL;
                break;
            default:
                type = OCI_JNT_NULL;
                break;
        }
    }

    return type;

#else

    OCI_NOT_USED(node);
    return OCI_JNT_NULL;

#endif
}

OCI_JsonType OcilibJsonNodeGetType
(
    OCI_JsonNode *node
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_JsonType, OCI_JNT_NULL,
        /* context */ OCI_IPC_JSON_NODE, node
    );

#if OCI_VERSION_COMPILE >= OCI_21_1

    CHECK_PTR(OCI_IPC_JSON_NODE, node);
    CHECK_PTR(OCI_IPC_JSON, node->json);
    CHECK_PTR(OCI_IPC_CONNECTION, node->json->con);
    CHECK_FEATURE(node->json->con, OCI_FEATURE_JSON, OCI_21_1);
    CHECK_JSON_DOC(node->json);

    if (OCI_JNT_NULL == node->type)
    {
        jznnodetype ntype = JsonDomGetNodeType(node->json->jdoc, (jznDomNode*)node->handle);

        switch ((OCI_Int32) ntype)
        {
            case JZNDOM_OBJECT:
                node->type = OCI_JNT_OBJECT;
                break;
            case JZNDOM_ARRAY:
                node->type = OCI_JNT_ARRAY;
                break;
            case JZNDOM_SCALAR:
                node->type = OcilibJsonNodeGetScalarType(node);
                break;
            default:
                node->type = OCI_JNT_NULL;
                break;
        }
    }

    SET_RETVAL(node->type);

#else
    OCI_NOT_USED(node);
    CHECK(FALSE);
#endif

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeGetString
 * --------------------------------------------------------------------------------------------- */

const OCI_Char * OcilibJsonNodeGetString
(
    OCI_JsonNode *node,
    OCI_UInt32   *length
)
{
    ENTER_FUNC
    (
        /* returns */ const OCI_Char*, NULL,
        /* context */ OCI_IPC_JSON_NODE, node
    );

#if OCI_VERSION_COMPILE >= OCI_21_1

    jznScalarVal sval;
    sword        res = 0;

    CHECK_PTR(OCI_IPC_JSON_NODE, node);
    CHECK_PTR(OCI_IPC_JSON, node->json);
    CHECK_PTR(OCI_IPC_CONNECTION, node->json->con);
    CHECK_FEATURE(node->json->con, OCI_FEATURE_JSON, OCI_21_1);
    CHECK_JSON_DOC(node->json);
    if (node->type != OCI_JNT_STRING) { THROW_NO_ARGS(OcilibExceptionTypeNotCompatible); }

    res = JsonDomGetScalarInfo(node->json->jdoc, (jznDomScalar*)node->handle, &sval);

    CHECK_JSON(node->json->jdoc, res == 0);
    CHECK(sval.type_jznScalarVal == JZNVAL_STRING);

    JsonNodeCacheStr(node, sval.val_jznScalarVal, (OCI_Size) sval.len_jznScalarVal);
    CHECK_NULL(node->str);

    if (NULL != length)
    {
        *length = (OCI_UInt32) sval.len_jznScalarVal;
    }

    SET_RETVAL((const OCI_Char *) node->str);
#else
    OCI_NOT_USED(node);
    CHECK(FALSE);
#endif

    CLEANUP_AND_EXIT_FUNC
    (
        ;
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeIsNull
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonNodeIsNull
(
    OCI_JsonNode *node
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_JSON_NODE, node
    );

#if OCI_VERSION_COMPILE >= OCI_21_1

    OCI_JsonType type = OCI_JNT_NULL;

    CHECK_PTR(OCI_IPC_JSON_NODE, node);

    type = OcilibJsonNodeGetType(node);

    SET_RETVAL((OCI_Boolean)(OCI_JNT_NULL == type));

#else
    OCI_NOT_USED(node);
    CHECK(FALSE);
#endif

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeGetFieldCount
 * --------------------------------------------------------------------------------------------- */

OCI_UInt32 OcilibJsonNodeGetFieldCount
(
    OCI_JsonNode *node
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_UInt32, 0,
        /* context */ OCI_IPC_JSON_NODE, node
    );

#if OCI_VERSION_COMPILE >= OCI_21_1

    ub4 count = 0;

    CHECK_PTR(OCI_IPC_JSON_NODE, node);
    CHECK_PTR(OCI_IPC_JSON, node->json);
    CHECK_PTR(OCI_IPC_CONNECTION, node->json->con);
    CHECK_FEATURE(node->json->con, OCI_FEATURE_JSON, OCI_21_1);
    CHECK_JSON_DOC(node->json);

    count = JsonDomGetNumFields(node->json->jdoc, (jznDomObject*)node->handle);

    SET_RETVAL((OCI_UInt32) count);

#else
    OCI_NOT_USED(node);
    CHECK(FALSE);
#endif

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeGetFieldName
 * --------------------------------------------------------------------------------------------- */

const OCI_Char * OcilibJsonNodeGetFieldName
(
    OCI_JsonNode *node,
    OCI_UInt32    index
)
{
    ENTER_FUNC
    (
        /* returns */ const OCI_Char*, NULL,
        /* context */ OCI_IPC_JSON_NODE, node
    );

#if OCI_VERSION_COMPILE >= OCI_21_1

    jznDomNameValuePair nvp;
    ub4                 count = 0;

    CHECK_PTR(OCI_IPC_JSON_NODE, node);
    CHECK_PTR(OCI_IPC_JSON, node->json);
    CHECK_PTR(OCI_IPC_CONNECTION, node->json->con);
    CHECK_FEATURE(node->json->con, OCI_FEATURE_JSON, OCI_21_1);
    CHECK_JSON_DOC(node->json);
    if (node->type != OCI_JNT_OBJECT) { THROW_NO_ARGS(OcilibExceptionTypeNotCompatible); }

    if (index >= JsonDomGetNumFields(node->json->jdoc, (jznDomObject *)node->handle)) { THROW(OcilibExceptionOutOfBounds,
                                                                                              (OCI_Int32) index); }

    memset(&nvp, 0, sizeof(nvp));

    count = JsonDomGetFields(node->json->jdoc, (jznDomObject*)node->handle,
                             (ub4)index, 1, &nvp);

    CHECK_JSON(node->json->jdoc, count > 0);
    CHECK(nvp.name_jznDomNameValuePair.fnm_jznDomObjFieldName != NULL);

    JsonNodeCacheStr(node, nvp.name_jznDomNameValuePair.fnm_jznDomObjFieldName,
                     (OCI_Size) nvp.name_jznDomNameValuePair.len_jznDomObjFieldName);
    CHECK_NULL(node->str);

    SET_RETVAL((const OCI_Char *) node->str);

#else
    OCI_NOT_USED(node);
    OCI_NOT_USED(index);
    CHECK(FALSE);
#endif

    CLEANUP_AND_EXIT_FUNC
    (
        ;
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeGetFieldByName
 * --------------------------------------------------------------------------------------------- */

OCI_JsonNode * OcilibJsonNodeGetFieldByName
(
    OCI_JsonNode   *node,
    const OCI_Char *name
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_JsonNode*, NULL,
        /* context */ OCI_IPC_JSON_NODE, node
    );

#if OCI_VERSION_COMPILE >= OCI_21_1

    OCI_JsonNode *field   = NULL;
    oratext      *orakey  = NULL;
    OCI_Size      ora_len = 0;
    jznDomNode   *hnd     = NULL;

    CHECK_PTR(OCI_IPC_JSON_NODE, node);
    CHECK_PTR(OCI_IPC_STRING, name);
    CHECK_PTR(OCI_IPC_JSON, node->json);
    CHECK_PTR(OCI_IPC_CONNECTION, node->json->con);
    CHECK_FEATURE(node->json->con, OCI_FEATURE_JSON, OCI_21_1);
    CHECK_JSON_DOC(node->json);
    if (node->type != OCI_JNT_OBJECT) { THROW_NO_ARGS(OcilibExceptionTypeNotCompatible); }

    orakey = JsonNodeGetMbcsString(node->json->env, name, 0, &ora_len);

    CHECK_NULL(orakey);

    hnd = JsonDomGetFieldByName(node->json->jdoc, (jznDomObject*)node->handle,
                                orakey, (ub2) ora_len);

    if (NULL == hnd)
    {
        JsonNodeDrainDomError(node->json->jdoc);
    }
    else
    {
        field = OcilibJsonNodeInitialize(node->json, hnd, OCI_JNT_NULL, FALSE);

        CHECK_NULL(field);
    }

    SET_RETVAL(field);

#else
    OCI_NOT_USED(node);
    OCI_NOT_USED(name);
    CHECK(FALSE);
#endif

    CLEANUP_AND_EXIT_FUNC
    (

        OcilibStringReleaseDBMbcsString(node->json->env, (char *) orakey);

        if (FAILURE && NULL != field)
        {
            OcilibJsonNodeFree(field);
            field = NULL;
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeGetFieldByIndex
 * --------------------------------------------------------------------------------------------- */

OCI_JsonNode * OcilibJsonNodeGetFieldByIndex
(
    OCI_JsonNode *node,
    OCI_UInt32    index
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_JsonNode*, NULL,
        /* context */ OCI_IPC_JSON_NODE, node
    );

#if OCI_VERSION_COMPILE >= OCI_21_1

    OCI_JsonNode       *field = NULL;
    jznDomNameValuePair nvp;
    ub4                 count = 0;

    CHECK_PTR(OCI_IPC_JSON_NODE, node);
    CHECK_PTR(OCI_IPC_JSON, node->json);
    CHECK_PTR(OCI_IPC_CONNECTION, node->json->con);
    CHECK_FEATURE(node->json->con, OCI_FEATURE_JSON, OCI_21_1);
    CHECK_JSON_DOC(node->json);
    if (node->type != OCI_JNT_OBJECT) { THROW_NO_ARGS(OcilibExceptionTypeNotCompatible); }

    if (index >= JsonDomGetNumFields(node->json->jdoc, (jznDomObject *)node->handle)) { THROW(OcilibExceptionOutOfBounds,
                                                                                              (OCI_Int32) index); }

    memset(&nvp, 0, sizeof(nvp));

    count = JsonDomGetFields(node->json->jdoc, (jznDomObject*)node->handle,
                             (ub4)index, 1, &nvp);

    CHECK_JSON(node->json->jdoc, count > 0);
    CHECK(nvp.node_jznDomNameValuePair != NULL);

    field = OcilibJsonNodeInitialize(node->json, nvp.node_jznDomNameValuePair, OCI_JNT_NULL, FALSE);

    CHECK_NULL(field);

    SET_RETVAL(field);

#else
    OCI_NOT_USED(node);
    OCI_NOT_USED(index);
    CHECK(FALSE);
#endif

    CLEANUP_AND_EXIT_FUNC
    (
        if (FAILURE && NULL != field)
        {
            OcilibJsonNodeFree(field);
            field = NULL;
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeGetItemCount
 * --------------------------------------------------------------------------------------------- */

OCI_UInt32 OcilibJsonNodeGetItemCount
(
    OCI_JsonNode *node
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_UInt32, 0,
        /* context */ OCI_IPC_JSON_NODE, node
    );

#if OCI_VERSION_COMPILE >= OCI_21_1

    ub4 count = 0;

    CHECK_PTR(OCI_IPC_JSON_NODE, node);
    CHECK_PTR(OCI_IPC_JSON, node->json);
    CHECK_PTR(OCI_IPC_CONNECTION, node->json->con);
    CHECK_FEATURE(node->json->con, OCI_FEATURE_JSON, OCI_21_1);
    CHECK_JSON_DOC(node->json);

    count = JsonDomGetArraySize(node->json->jdoc, (jznDomArray*)node->handle);

    SET_RETVAL((OCI_UInt32) count);

#else
    OCI_NOT_USED(node);
    CHECK(FALSE);
#endif

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeGetItem
 * --------------------------------------------------------------------------------------------- */

OCI_JsonNode * OcilibJsonNodeGetItem
(
    OCI_JsonNode *node,
    OCI_UInt32    index
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_JsonNode*, NULL,
        /* context */ OCI_IPC_JSON_NODE, node
    );

#if OCI_VERSION_COMPILE >= OCI_21_1

    OCI_JsonNode *item = NULL;
    jznDomNode   *hnd  = NULL;

    CHECK_PTR(OCI_IPC_JSON_NODE, node);
    CHECK_PTR(OCI_IPC_JSON, node->json);
    CHECK_PTR(OCI_IPC_CONNECTION, node->json->con);
    CHECK_FEATURE(node->json->con, OCI_FEATURE_JSON, OCI_21_1);
    CHECK_JSON_DOC(node->json);
    if (node->type != OCI_JNT_ARRAY) { THROW_NO_ARGS(OcilibExceptionTypeNotCompatible); }

    if (index >= JsonDomGetArraySize(node->json->jdoc, (jznDomArray *)node->handle)) { THROW(OcilibExceptionOutOfBounds, (OCI_Int32) index);}

    hnd = JsonDomGetArrayElement(node->json->jdoc,
                                 (jznDomArray*)node->handle,
                                 (ub4)index);

    CHECK_JSON(node->json->jdoc, NULL != hnd);

    item = OcilibJsonNodeInitialize(node->json, hnd, OCI_JNT_NULL, FALSE);

    CHECK_NULL(item);

    SET_RETVAL(item);

#else
    OCI_NOT_USED(node);
    OCI_NOT_USED(index);
    CHECK(FALSE);
#endif

    CLEANUP_AND_EXIT_FUNC
    (
        if (FAILURE && NULL != item)
        {
            OcilibJsonNodeFree(item);
            item = NULL;
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeGetNumber
 * --------------------------------------------------------------------------------------------- */

OCI_Number * OcilibJsonNodeGetNumber
(
    OCI_JsonNode *node
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Number*, NULL,
        /* context */ OCI_IPC_JSON_NODE, node
    );

#if OCI_VERSION_COMPILE >= OCI_21_1

    OCI_Number  *value = NULL;
    jznScalarVal sval;
    JsonOCIVal   aux;
    sword        res   = 0;
    OCI_Char    *otstr = NULL;
    dbtext      *dbstr = NULL;
    dbtext      *dbfmt = NULL;

    CHECK_PTR(OCI_IPC_JSON_NODE, node);
    CHECK_PTR(OCI_IPC_JSON, node->json);
    CHECK_PTR(OCI_IPC_CONNECTION, node->json->con);
    CHECK_FEATURE(node->json->con, OCI_FEATURE_JSON, OCI_21_1);
    CHECK_JSON_DOC(node->json);
    if (node->type != OCI_JNT_NUMBER) { THROW_NO_ARGS(OcilibExceptionTypeNotCompatible); }

    memset(&sval, 0, sizeof(sval));
    memset(&aux,  0, sizeof(aux));

    res = JsonDomGetScalarInfoOci(node->json->jdoc, (jznDomScalar*)node->handle,
                                  &sval, &aux);

    CHECK_JSON(node->json->jdoc, res == 0);
    CHECK((sval.type_jznScalarVal == JZNVAL_ORA_NUMBER) ||
          (sval.type_jznScalarVal == JZNVAL_OCI_NUMBER) ||
          (sval.type_jznScalarVal == JZNVAL_NUMBER) ||
          (sval.type_jznScalarVal == JZNVAL_SINT) ||
          (sval.type_jznScalarVal == JZNVAL_SLONG) ||
          (sval.type_jznScalarVal == JZNVAL_UINT) ||
          (sval.type_jznScalarVal == JZNVAL_ULONG) ||
          (sval.type_jznScalarVal == JZNVAL_FLOAT) ||
          (sval.type_jznScalarVal == JZNVAL_DOUBLE) ||
          (sval.type_jznScalarVal == JZNVAL_CANONICAL_FLOAT) ||
          (sval.type_jznScalarVal == JZNVAL_CANONICAL_DOUBLE));

    value = OcilibNumberCreate(node->json->env);

    CHECK_NULL(value);

    if (sval.type_jznScalarVal == JZNVAL_ORA_NUMBER ||
        sval.type_jznScalarVal == JZNVAL_OCI_NUMBER)
    {
        memset(value->handle, 0, (OCI_Size) OCI_NUMBER_SIZE);

        if (aux.num_JsonOCIVal[0] > 0 && aux.num_JsonOCIVal[0] < OCI_NUMBER_SIZE)
        {
            memcpy(value->handle, aux.num_JsonOCIVal, (OCI_Size) OCI_NUMBER_SIZE);
        }
        else if (sval.oranumlen_jznScalarVal == (ub4) OCI_NUMBER_SIZE)
        {
            memcpy(value->handle, sval.oranumval_jznScalarVal, (OCI_Size) sval.oranumlen_jznScalarVal);
        }
        else
        {
            ((ub1 *) value->handle)[0] = (ub1) sval.oranumlen_jznScalarVal;
            memcpy(((ub1 *) value->handle) + 1, sval.oranumval_jznScalarVal,
                   (OCI_Size) sval.oranumlen_jznScalarVal);
        }
    }
    else if (sval.type_jznScalarVal == JZNVAL_SINT)
    {
        OCI_Int32 num = (OCI_Int32) sval.sb4val_jznScalarVal;

        CHECK(OcilibNumberTranslateValue(node->json->env, &num, OCI_NUM_INT32,
                                         value->handle, OCI_NUM_NUMBER));
    }
    else if (sval.type_jznScalarVal == JZNVAL_SLONG)
    {
        OCI_Int64 num = (OCI_Int64) sval.sb8val_jznScalarVal;

        CHECK(OcilibNumberTranslateValue(node->json->env, &num, OCI_NUM_INT64,
                                         value->handle, OCI_NUM_NUMBER));
    }
    else if (sval.type_jznScalarVal == JZNVAL_UINT)
    {
        OCI_UInt32 num = (OCI_UInt32) sval.ub4val_jznScalarVal;

        CHECK(OcilibNumberTranslateValue(node->json->env, &num, OCI_NUM_UINT32,
                                         value->handle, OCI_NUM_NUMBER));
    }
    else if (sval.type_jznScalarVal == JZNVAL_ULONG)
    {
        OCI_UInt64 num = (OCI_UInt64) sval.ub8val_jznScalarVal;

        CHECK(OcilibNumberTranslateValue(node->json->env, &num, OCI_NUM_UINT64,
                                         value->handle, OCI_NUM_NUMBER));
    }
    else if (sval.type_jznScalarVal == JZNVAL_FLOAT)
    {
        OCI_Float num = (OCI_Float) sval.flt_jznScalarVal;

        CHECK(OcilibNumberTranslateValue(node->json->env, &num, OCI_NUM_FLOAT,
                                         value->handle, OCI_NUM_NUMBER));
    }
    else if (sval.type_jznScalarVal == JZNVAL_DOUBLE)
    {
        OCI_Double num = (OCI_Double) sval.db_jznScalarVal;

        CHECK(OcilibNumberTranslateValue(node->json->env, &num, OCI_NUM_DOUBLE,
                                         value->handle, OCI_NUM_NUMBER));
    }
    else if (sval.type_jznScalarVal == JZNVAL_CANONICAL_FLOAT)
    {
        CHECK(sval.oranumlen_jznScalarVal == 4);

        OCI_Float num = JsonNodeDecodeCanonicalFloat(sval.oranumval_jznScalarVal);

        CHECK(OcilibNumberTranslateValue(node->json->env, &num, OCI_NUM_FLOAT,
                                         value->handle, OCI_NUM_NUMBER));
    }
    else if (sval.type_jznScalarVal == JZNVAL_CANONICAL_DOUBLE)
    {
        CHECK(sval.oranumlen_jznScalarVal == 8);

        OCI_Double num = JsonNodeDecodeCanonicalDouble(sval.oranumval_jznScalarVal);

        CHECK(OcilibNumberTranslateValue(node->json->env, &num, OCI_NUM_DOUBLE,
                                         value->handle, OCI_NUM_NUMBER));
    }
    else if (sval.type_jznScalarVal == JZNVAL_NUMBER)
    {
        const OCI_Char *fmt     = OcilibEnvironmentGetFormat(node->json->env, OCI_FMT_NUMERIC);
        OCI_Int32       dbsize  = -1;
        OCI_Int32       fmtsize = -1;

        CHECK_NULL(fmt);

        /* DOM keeps scalar text as oratext; OCINumberFromText expects the environment charset */

        otstr = (OCI_Char *) OcilibMemoryAlloc(node->json->env, OCI_IPC_VOID,
                                               (OCI_Size) sval.len_jznScalarVal + 1, sizeof(OCI_Char), FALSE);
        CHECK_NULL(otstr);
        OcilibStringMbcsToNative((const char *) sval.val_jznScalarVal, otstr,
                                 (OCI_Size) sval.len_jznScalarVal);
        otstr[sval.len_jznScalarVal] = 0;

        dbstr   = (dbtext *) (otstr);
        dbsize  = OcilibStringDBSize(otstr);
        dbfmt   = (dbtext *) (fmt);
        fmtsize = OcilibStringDBSize(fmt);

        CHECK_NULL(dbstr);
        CHECK_NULL(dbfmt);

        CHECK_OCI
        (
            OCINumberFromText,
            CTX_ERR, (oratext *) dbstr, (ub4) dbsize,
            (oratext *) dbfmt, (ub4) fmtsize, (oratext *) NULL, (ub4) 0, value->handle
        );
    }
    else
    {
        CHECK(FALSE);
    }

    SET_RETVAL(value);

#else
    OCI_NOT_USED(node);
    CHECK(FALSE);
#endif

    CLEANUP_AND_EXIT_FUNC
    (
        FREE(otstr);

        if (FAILURE && NULL != value)
        {
            OcilibNumberFree(value);
            value = NULL;
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeGetBoolean
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonNodeGetBoolean
(
    OCI_JsonNode *node
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_JSON_NODE, node
    );

#if OCI_VERSION_COMPILE >= OCI_21_1

    OCI_Boolean  value = FALSE;
    jznScalarVal sval;
    sword        res = 0;

    CHECK_PTR(OCI_IPC_JSON_NODE, node);
    CHECK_PTR(OCI_IPC_JSON, node->json);
    CHECK_PTR(OCI_IPC_CONNECTION, node->json->con);
    CHECK_FEATURE(node->json->con, OCI_FEATURE_JSON, OCI_21_1);
    CHECK_JSON_DOC(node->json);
    if (node->type != OCI_JNT_BOOLEAN) { THROW_NO_ARGS(OcilibExceptionTypeNotCompatible); }

    res = JsonDomGetScalarInfo(node->json->jdoc, (jznDomScalar*)node->handle, &sval);

    CHECK_JSON(node->json->jdoc, res == 0);
    CHECK((sval.type_jznScalarVal == JZNVAL_TRUE) ||
          (sval.type_jznScalarVal == JZNVAL_FALSE) ||
          (sval.type_jznScalarVal == JZNVAL_ORA_BOOLEAN));

    if (sval.type_jznScalarVal == JZNVAL_TRUE)
    {
        value = TRUE;
    }
    else if (sval.type_jznScalarVal == JZNVAL_FALSE)
    {
        value = FALSE;
    }
    else if (sval.type_jznScalarVal == JZNVAL_ORA_BOOLEAN)
    {
        value = (*sval.oranumval_jznScalarVal) ? TRUE : FALSE;
    }

    SET_RETVAL(value);

#else
    OCI_NOT_USED(node);
    CHECK(FALSE);
#endif

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeGetBinary
 * --------------------------------------------------------------------------------------------- */

const void * OcilibJsonNodeGetBinary
(
    OCI_JsonNode *node,
    OCI_UInt32   *length
)
{
    ENTER_FUNC
    (
        /* returns */ const void*, NULL,
        /* context */ OCI_IPC_JSON_NODE, node
    );

#if OCI_VERSION_COMPILE >= OCI_21_1

    const void  *value = NULL;
    jznScalarVal sval;
    sword        res = 0;

    CHECK_PTR(OCI_IPC_JSON_NODE, node);
    CHECK_PTR(OCI_IPC_JSON, node->json);
    CHECK_PTR(OCI_IPC_CONNECTION, node->json->con);
    CHECK_FEATURE(node->json->con, OCI_FEATURE_JSON, OCI_21_1);
    CHECK_JSON_DOC(node->json);
    if (node->type != OCI_JNT_BINARY) { THROW_NO_ARGS(OcilibExceptionTypeNotCompatible); }

    res = JsonDomGetScalarInfo(node->json->jdoc, (jznDomScalar*)node->handle, &sval);

    CHECK_JSON(node->json->jdoc, res == 0);
    CHECK(sval.type_jznScalarVal == JZNVAL_BINARY);

    value = (const void *) sval.binval_jznScalarVal;

    if (NULL != length)
    {
        *length = (OCI_UInt32) sval.binlen_jznScalarVal;
    }

    SET_RETVAL(value);

#else
    OCI_NOT_USED(node);
    OCI_NOT_USED(length);
    CHECK(FALSE);
#endif

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeGetDate
 * --------------------------------------------------------------------------------------------- */

OCI_Date * OcilibJsonNodeGetDate
(
    OCI_JsonNode *node
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Date*, NULL,
        /* context */ OCI_IPC_JSON_NODE, node
    );

#if OCI_VERSION_COMPILE >= OCI_21_1

    OCI_Date    *value = NULL;
    jznScalarVal sval;
    JsonOCIVal   aux;
    sword        res = 0;

    CHECK_PTR(OCI_IPC_JSON_NODE, node);
    CHECK_PTR(OCI_IPC_JSON, node->json);
    CHECK_PTR(OCI_IPC_CONNECTION, node->json->con);
    CHECK_FEATURE(node->json->con, OCI_FEATURE_JSON, OCI_21_1);
    CHECK_JSON_DOC(node->json);
    if (node->type != OCI_JNT_DATE) { THROW_NO_ARGS(OcilibExceptionTypeNotCompatible); }

    memset(&sval, 0, sizeof(sval));
    memset(&aux,  0, sizeof(aux));

    res = JsonDomGetScalarInfoOci(node->json->jdoc, (jznDomScalar*)node->handle,
                                  &sval, &aux);

    CHECK_JSON(node->json->jdoc, res == 0);
    CHECK((sval.type_jznScalarVal == JZNVAL_ORA_DATE) ||
          (sval.type_jznScalarVal == JZNVAL_OCI_DATE));

    value = OcilibDateCreate(node->json->con->env);

    CHECK_NULL(value);

    value->handle->OCIDateYYYY           = (sb2) aux.dt_JsonOCIVal.year_JsonDateTime;
    value->handle->OCIDateMM             = (ub1) aux.dt_JsonOCIVal.month_JsonDateTime;
    value->handle->OCIDateDD             = (ub1) aux.dt_JsonOCIVal.day_JsonDateTime;
    value->handle->OCIDateTime.OCITimeHH = (ub1) aux.dt_JsonOCIVal.hour_JsonDateTime;
    value->handle->OCIDateTime.OCITimeMI = (ub1) aux.dt_JsonOCIVal.minute_JsonDateTime;
    value->handle->OCIDateTime.OCITimeSS = (ub1) aux.dt_JsonOCIVal.second_JsonDateTime;

    SET_RETVAL(value);

#else
    OCI_NOT_USED(node);
    CHECK(FALSE);
#endif

    CLEANUP_AND_EXIT_FUNC
    (
        if (FAILURE && NULL != value)
        {
            OcilibDateFree(value);
            value = NULL;
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeGetTimestamp
 * --------------------------------------------------------------------------------------------- */

OCI_Timestamp * OcilibJsonNodeGetTimestamp
(
    OCI_JsonNode *node
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Timestamp*, NULL,
        /* context */ OCI_IPC_JSON_NODE, node
    );

#if OCI_VERSION_COMPILE >= OCI_21_1

    OCI_Timestamp    *value = NULL;
    jznScalarVal      sval;
    JsonOCIVal        aux;
    sword             res   = 0;
    OCI_TimestampType ttype = OCI_TIMESTAMP;

    CHECK_PTR(OCI_IPC_JSON_NODE, node);
    CHECK_PTR(OCI_IPC_JSON, node->json);
    CHECK_PTR(OCI_IPC_CONNECTION, node->json->con);
    CHECK_FEATURE(node->json->con, OCI_FEATURE_JSON, OCI_21_1);
    CHECK_JSON_DOC(node->json);
    if (node->type != OCI_JNT_TIMESTAMP) { THROW_NO_ARGS(OcilibExceptionTypeNotCompatible); }

    memset(&sval, 0, sizeof(sval));
    memset(&aux,  0, sizeof(aux));

    res = JsonDomGetScalarInfoOci(node->json->jdoc, (jznDomScalar*)node->handle,
                                  &sval, &aux);

    CHECK_JSON(node->json->jdoc, res == 0);
    CHECK((sval.type_jznScalarVal == JZNVAL_ORA_TIMESTAMP) ||
          (sval.type_jznScalarVal == JZNVAL_ORA_TIMESTAMPTZ) ||
          (sval.type_jznScalarVal == JZNVAL_OCI_DATETIME));

    if ((sval.type_jznScalarVal == JZNVAL_ORA_TIMESTAMPTZ) ||
        ((sval.type_jznScalarVal == JZNVAL_OCI_DATETIME) &&
         ((aux.dt_JsonOCIVal.tzHourOffset_JsonDateTime != 0) ||
          (aux.dt_JsonOCIVal.tzMinuteOffset_JsonDateTime != 0))))
    {
        ttype = OCI_TIMESTAMP_TZ;
    }

    value = OcilibTimestampCreate(node->json->con->env, ttype);

    CHECK_NULL(value);

    signed char tz_hour   = (signed char) aux.dt_JsonOCIVal.tzHourOffset_JsonDateTime;
    signed char tz_minute = (signed char) aux.dt_JsonOCIVal.tzMinuteOffset_JsonDateTime;
    OCI_Char    tz[8]     = { 0 };
    OraText    *tzp       = (OraText *)NULL;
    OCI_Size    tz_len    = 0;

    if (OCI_TIMESTAMP_TZ == ttype)
    {
        /* timezone text must be in the OCI environment character set */

        OCI_Int32 hour   = (tz_hour   < 0) ? -tz_hour   : tz_hour;
        OCI_Int32 minute = (tz_minute < 0) ? -tz_minute : tz_minute;

        tz[0] = (tz_hour < 0) ? OCI_TEXT('-') : OCI_TEXT('+');
        tz[1] = (OCI_Char)(OCI_TEXT('0') + hour / 10);
        tz[2] = (OCI_Char)(OCI_TEXT('0') + hour % 10);
        tz[3] = OCI_TEXT(':');
        tz[4] = (OCI_Char)(OCI_TEXT('0') + minute / 10);
        tz[5] = (OCI_Char)(OCI_TEXT('0') + minute % 10);
        tz[6] = 0;

        tz_len = otextsize(tz);
        tzp    = (OraText *)tz;
    }

    CHECK_OCI
    (
        OCIDateTimeConstruct,
        node->json->con->env->handle,
        CTX_ERR,
        value->handle,
        (sb2) aux.dt_JsonOCIVal.year_JsonDateTime,
        (ub1) aux.dt_JsonOCIVal.month_JsonDateTime,
        (ub1) aux.dt_JsonOCIVal.day_JsonDateTime,
        (ub1) aux.dt_JsonOCIVal.hour_JsonDateTime,
        (ub1) aux.dt_JsonOCIVal.minute_JsonDateTime,
        (ub1) aux.dt_JsonOCIVal.second_JsonDateTime,
        (ub4) aux.dt_JsonOCIVal.fsecond_JsonDateTime,
        tzp,
        tz_len
    );

    SET_RETVAL(value);

#else
    OCI_NOT_USED(node);
    CHECK(FALSE);
#endif

    CLEANUP_AND_EXIT_FUNC
    (
        if (FAILURE && NULL != value)
        {
            OcilibTimestampFree(value);
            value = NULL;
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeGetInterval
 * --------------------------------------------------------------------------------------------- */

OCI_Interval * OcilibJsonNodeGetInterval
(
    OCI_JsonNode *node
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Interval*, NULL,
        /* context */ OCI_IPC_JSON_NODE, node
    );

#if OCI_VERSION_COMPILE >= OCI_21_1

    OCI_Interval    *value = NULL;
    jznScalarVal     sval;
    JsonOCIVal       aux;
    sword            res   = 0;
    OCI_IntervalType itype = OCI_INTERVAL_YM;

    CHECK_PTR(OCI_IPC_JSON_NODE, node);
    CHECK_PTR(OCI_IPC_JSON, node->json);
    CHECK_PTR(OCI_IPC_CONNECTION, node->json->con);
    CHECK_FEATURE(node->json->con, OCI_FEATURE_JSON, OCI_21_1);
    CHECK_JSON_DOC(node->json);
    if (node->type != OCI_JNT_INTERVAL) { THROW_NO_ARGS(OcilibExceptionTypeNotCompatible); }

    memset(&sval, 0, sizeof(sval));
    memset(&aux,  0, sizeof(aux));

    res = JsonDomGetScalarInfoOci(node->json->jdoc, (jznDomScalar*)node->handle,
                                  &sval, &aux);

    CHECK_JSON(node->json->jdoc, res == 0);
    CHECK((sval.type_jznScalarVal == JZNVAL_ORA_YEARMONTH_DUR) ||
          (sval.type_jznScalarVal == JZNVAL_ORA_DAYSECOND_DUR) ||
          (sval.type_jznScalarVal == JZNVAL_OCI_INTERVAL));

    if ((sval.type_jznScalarVal == JZNVAL_ORA_DAYSECOND_DUR) ||
        ((sval.type_jznScalarVal == JZNVAL_OCI_INTERVAL) &&
         (sval.oranumlen_jznScalarVal >= 11)))
    {
        itype = OCI_INTERVAL_DS;
    }

    value = OcilibIntervalCreate(node->json->con->env, itype);

    CHECK_NULL(value);

    if (OCI_INTERVAL_YM == itype)
    {
        CHECK_OCI
        (
            OCIIntervalSetYearMonth,
            node->json->con->env->handle,
            CTX_ERR,
            (sb4) aux.yrInv_JsonOCIVal.years_JsonYearInterval,
            (sb4) aux.yrInv_JsonOCIVal.months_JsonYearInterval,
            value->handle
        );
    }
    else
    {
        CHECK_OCI
        (
            OCIIntervalSetDaySecond,
            node->json->con->env->handle,
            CTX_ERR,
            (sb4) aux.dayInv_JsonOCIVal.days_JsonDayInterval,
            (sb4) aux.dayInv_JsonOCIVal.hours_JsonDayInterval,
            (sb4) aux.dayInv_JsonOCIVal.minutes_JsonDayInterval,
            (sb4) aux.dayInv_JsonOCIVal.seconds_JsonDayInterval,
            (sb4) aux.dayInv_JsonOCIVal.fseconds_JsonDayInterval,
            value->handle
        );
    }

    SET_RETVAL(value);

#else
    OCI_NOT_USED(node);
    CHECK(FALSE);
#endif

    CLEANUP_AND_EXIT_FUNC
    (
        if (FAILURE && NULL != value)
        {
            OcilibIntervalFree(value);
            value = NULL;
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeCreateObject
 * --------------------------------------------------------------------------------------------- */

OCI_JsonNode * OcilibJsonNodeCreateObject
(
    OCI_Json *json
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_JsonNode*, NULL,
        /* context */ OCI_IPC_JSON, json
    );

#if OCI_VERSION_COMPILE >= OCI_21_1

    OCI_JsonNode *node = NULL;
    jznDomNode   *hnd  = NULL;

    CHECK_PTR(OCI_IPC_JSON, json);
    CHECK_PTR(OCI_IPC_CONNECTION, json->con);
    CHECK_FEATURE(json->con, OCI_FEATURE_JSON, OCI_21_1);
    CHECK_JSON_DOC(json);

    hnd = (jznDomNode *) JsonDomNewObject(json->jdoc, 0);

    CHECK_JSON(json->jdoc, NULL != hnd);

    node = OcilibJsonNodeInitialize(json, hnd, OCI_JNT_OBJECT, TRUE);

    CHECK_NULL(node);

    SET_RETVAL(node);

#else
    OCI_NOT_USED(json);
    CHECK(FALSE);
#endif

    CLEANUP_AND_EXIT_FUNC
    (
        if (FAILURE && NULL != node)
        {
            OcilibJsonNodeFree(node);
            node = NULL;
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeCreateArray
 * --------------------------------------------------------------------------------------------- */

OCI_JsonNode * OcilibJsonNodeCreateArray
(
    OCI_Json *json
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_JsonNode*, NULL,
        /* context */ OCI_IPC_JSON, json
    );

#if OCI_VERSION_COMPILE >= OCI_21_1

    OCI_JsonNode *node = NULL;
    jznDomNode   *hnd  = NULL;

    CHECK_PTR(OCI_IPC_JSON, json);
    CHECK_PTR(OCI_IPC_CONNECTION, json->con);
    CHECK_FEATURE(json->con, OCI_FEATURE_JSON, OCI_21_1);
    CHECK_JSON_DOC(json);

    hnd = (jznDomNode *) JsonDomNewArray(json->jdoc, 0);

    CHECK_JSON(json->jdoc, NULL != hnd);

    node = OcilibJsonNodeInitialize(json, hnd, OCI_JNT_ARRAY, TRUE);

    CHECK_NULL(node);

    SET_RETVAL(node);

#else
    OCI_NOT_USED(json);
    CHECK(FALSE);
#endif

    CLEANUP_AND_EXIT_FUNC
    (
        if (FAILURE && NULL != node)
        {
            OcilibJsonNodeFree(node);
            node = NULL;
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeCreateNull
 * --------------------------------------------------------------------------------------------- */

OCI_JsonNode * OcilibJsonNodeCreateNull
(
    OCI_Json *json
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_JsonNode*, NULL,
        /* context */ OCI_IPC_JSON, json
    );

#if OCI_VERSION_COMPILE >= OCI_21_1

    OCI_JsonNode *node = NULL;
    jznDomNode   *hnd  = NULL;
    jznScalarVal  sval;

    CHECK_PTR(OCI_IPC_JSON, json);
    CHECK_PTR(OCI_IPC_CONNECTION, json->con);
    CHECK_FEATURE(json->con, OCI_FEATURE_JSON, OCI_21_1);
    CHECK_JSON_DOC(json);

    memset(&sval, 0, sizeof(sval));
    sval.type_jznScalarVal = JZNVAL_NULL;

    hnd = (jznDomNode *) JsonDomNewScalar(json->jdoc, &sval);

    CHECK_JSON(json->jdoc, NULL != hnd);

    node = OcilibJsonNodeInitialize(json, hnd, OCI_JNT_NULL, TRUE);

    CHECK_NULL(node);

    SET_RETVAL(node);

#else
    OCI_NOT_USED(json);
    CHECK(FALSE);
#endif

    CLEANUP_AND_EXIT_FUNC
    (
        if (FAILURE && NULL != node)
        {
            OcilibJsonNodeFree(node);
            node = NULL;
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeCreateString
 * --------------------------------------------------------------------------------------------- */

OCI_JsonNode * OcilibJsonNodeCreateString
(
    OCI_Json       *json,
    const OCI_Char *value,
    OCI_UInt32      length
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_JsonNode*, NULL,
        /* context */ OCI_IPC_JSON, json
    );

#if OCI_VERSION_COMPILE >= OCI_21_1

    OCI_JsonNode *node = NULL;
    jznDomNode   *hnd  = NULL;
    jznScalarVal  sval;
    oratext      *orastr  = NULL;
    OCI_Size      ora_len = 0;

    CHECK_PTR(OCI_IPC_JSON, json);
    CHECK_PTR(OCI_IPC_STRING, value);
    CHECK_PTR(OCI_IPC_CONNECTION, json->con);
    CHECK_FEATURE(json->con, OCI_FEATURE_JSON, OCI_21_1);
    CHECK_JSON_DOC(json);

    orastr = JsonNodeGetMbcsString(json->env, value, length, &ora_len);

    CHECK_NULL(orastr);

    memset(&sval, 0, sizeof(sval));
    sval.type_jznScalarVal = JZNVAL_STRING;
    sval.val_jznScalarVal  = orastr;
    sval.len_jznScalarVal  = (ub4) ora_len;

    hnd = (jznDomNode *) JsonDomNewScalar(json->jdoc, &sval);

    CHECK_JSON(json->jdoc, NULL != hnd);

    node = OcilibJsonNodeInitialize(json, hnd, OCI_JNT_STRING, TRUE);

    CHECK_NULL(node);

    SET_RETVAL(node);

#else
    OCI_NOT_USED(json);
    OCI_NOT_USED(value);
    OCI_NOT_USED(length);
    CHECK(FALSE);
#endif

    CLEANUP_AND_EXIT_FUNC
    (

        OcilibStringReleaseDBMbcsString(json->env, (char *) orastr);

        if (FAILURE && NULL != node)
        {
            OcilibJsonNodeFree(node);
            node = NULL;
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeCreateNumber
 * --------------------------------------------------------------------------------------------- */

OCI_JsonNode * OcilibJsonNodeCreateNumber
(
    OCI_Json   *json,
    OCI_Number *value
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_JsonNode*, NULL,
        /* context */ OCI_IPC_JSON, json
    );

#if OCI_VERSION_COMPILE >= OCI_21_1

    OCI_JsonNode *node = NULL;
    jznDomNode   *hnd  = NULL;

    CHECK_PTR(OCI_IPC_JSON, json);
    CHECK_PTR(OCI_IPC_NUMBER, value);
    CHECK_PTR(OCI_IPC_CONNECTION, json->con);
    CHECK_FEATURE(json->con, OCI_FEATURE_JSON, OCI_21_1);
    CHECK_JSON_DOC(json);

    hnd = (jznDomNode *) JsonDomNewScalarVal(json->jdoc, JZNVAL_OCI_NUMBER,
                                             value->handle);

    CHECK_JSON(json->jdoc, NULL != hnd);

    node = OcilibJsonNodeInitialize(json, hnd, OCI_JNT_NUMBER, TRUE);

    CHECK_NULL(node);

    SET_RETVAL(node);

#else
    OCI_NOT_USED(json);
    OCI_NOT_USED(value);
    CHECK(FALSE);
#endif

    CLEANUP_AND_EXIT_FUNC
    (
        if (FAILURE && NULL != node)
        {
            OcilibJsonNodeFree(node);
            node = NULL;
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeCreateBoolean
 * --------------------------------------------------------------------------------------------- */

OCI_JsonNode * OcilibJsonNodeCreateBoolean
(
    OCI_Json   *json,
    OCI_Boolean value
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_JsonNode*, NULL,
        /* context */ OCI_IPC_JSON, json
    );

#if OCI_VERSION_COMPILE >= OCI_21_1

    OCI_JsonNode *node = NULL;
    jznDomNode   *hnd  = NULL;
    jznScalarVal  sval;

    CHECK_PTR(OCI_IPC_JSON, json);
    CHECK_PTR(OCI_IPC_CONNECTION, json->con);
    CHECK_FEATURE(json->con, OCI_FEATURE_JSON, OCI_21_1);
    CHECK_JSON_DOC(json);

    memset(&sval, 0, sizeof(sval));
    sval.type_jznScalarVal = (0 != value) ? JZNVAL_TRUE : JZNVAL_FALSE;

    hnd = (jznDomNode *) JsonDomNewScalar(json->jdoc, &sval);

    CHECK_JSON(json->jdoc, NULL != hnd);

    node = OcilibJsonNodeInitialize(json, hnd, OCI_JNT_BOOLEAN, TRUE);

    CHECK_NULL(node);

    SET_RETVAL(node);

#else
    OCI_NOT_USED(json);
    OCI_NOT_USED(value);
    CHECK(FALSE);
#endif

    CLEANUP_AND_EXIT_FUNC
    (
        if (FAILURE && NULL != node)
        {
            OcilibJsonNodeFree(node);
            node = NULL;
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeCreateBinary
 * --------------------------------------------------------------------------------------------- */

OCI_JsonNode * OcilibJsonNodeCreateBinary
(
    OCI_Json   *json,
    const void *value,
    OCI_UInt32  length
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_JsonNode*, NULL,
        /* context */ OCI_IPC_JSON, json
    );

#if OCI_VERSION_COMPILE >= OCI_21_1

    OCI_JsonNode *node = NULL;
    jznDomNode   *hnd  = NULL;
    jznScalarVal  sval;

    CHECK_PTR(OCI_IPC_JSON, json);
    CHECK(0 == length || NULL != value);
    CHECK_PTR(OCI_IPC_CONNECTION, json->con);
    CHECK_FEATURE(json->con, OCI_FEATURE_JSON, OCI_21_1);
    CHECK_JSON_DOC(json);

    memset(&sval, 0, sizeof(sval));
    sval.type_jznScalarVal   = JZNVAL_BINARY;
    sval.binval_jznScalarVal = (ub1 *) value;
    sval.binlen_jznScalarVal = (ub4) length;

    hnd = (jznDomNode *) JsonDomNewScalar(json->jdoc, &sval);

    CHECK_JSON(json->jdoc, NULL != hnd);

    node = OcilibJsonNodeInitialize(json, hnd, OCI_JNT_BINARY, TRUE);

    CHECK_NULL(node);

    SET_RETVAL(node);

#else
    OCI_NOT_USED(json);
    OCI_NOT_USED(value);
    OCI_NOT_USED(length);
    CHECK(FALSE);
#endif

    CLEANUP_AND_EXIT_FUNC
    (
        if (FAILURE && NULL != node)
        {
            OcilibJsonNodeFree(node);
            node = NULL;
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeSetString
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonNodeSetString
(
    OCI_JsonNode   *node,
    const OCI_Char *value,
    OCI_UInt32      length
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_JSON_NODE, node
    );

#if OCI_VERSION_COMPILE >= OCI_21_1

    jznScalarVal sval;
    jznDomNode  *hnd     = NULL;
    oratext     *orastr  = NULL;
    OCI_Size     ora_len = 0;

    CHECK_PTR(OCI_IPC_JSON_NODE, node);
    CHECK_PTR(OCI_IPC_STRING, value);
    CHECK_PTR(OCI_IPC_JSON, node->json);
    CHECK_PTR(OCI_IPC_CONNECTION, node->json->con);
    CHECK_FEATURE(node->json->con, OCI_FEATURE_JSON, OCI_21_1);
    CHECK_JSON_DOC(node->json);
    if (node->type != OCI_JNT_STRING) { THROW_NO_ARGS(OcilibExceptionTypeNotCompatible); }

    orastr = JsonNodeGetMbcsString(node->json->env, value, length, &ora_len);

    CHECK_NULL(orastr);

    memset(&sval, 0, sizeof(sval));
    sval.type_jznScalarVal = JZNVAL_STRING;
    sval.val_jznScalarVal  = orastr;
    sval.len_jznScalarVal  = (ub4) ora_len;

    hnd = (jznDomNode *) JsonDomNewScalar(node->json->jdoc, &sval);
    CHECK_JSON(node->json->jdoc, NULL != hnd);

    CHECK_SPLICE(node->json->jdoc, OcilibJsonNodeSplice(node, hnd));

    node->handle = hnd;

    SET_SUCCESS();

#else
    OCI_NOT_USED(node);
    OCI_NOT_USED(value);
    OCI_NOT_USED(length);
    CHECK(FALSE);
#endif

    CLEANUP_AND_EXIT_FUNC
    (

        OcilibStringReleaseDBMbcsString(node->json->env, (char *) orastr);
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeSetNumber
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonNodeSetNumber
(
    OCI_JsonNode *node,
    OCI_Number   *value
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_JSON_NODE, node
    );

#if OCI_VERSION_COMPILE >= OCI_21_1

    jznDomNode *hnd = NULL;

    CHECK_PTR(OCI_IPC_JSON_NODE, node);
    CHECK_PTR(OCI_IPC_NUMBER, value);
    CHECK_PTR(OCI_IPC_JSON, node->json);
    CHECK_PTR(OCI_IPC_CONNECTION, node->json->con);
    CHECK_FEATURE(node->json->con, OCI_FEATURE_JSON, OCI_21_1);
    CHECK_JSON_DOC(node->json);
    if (node->type != OCI_JNT_NUMBER) { THROW_NO_ARGS(OcilibExceptionTypeNotCompatible); }

    hnd = (jznDomNode *) JsonDomNewScalarVal(node->json->jdoc, JZNVAL_OCI_NUMBER,
                                             value->handle);
    CHECK_JSON(node->json->jdoc, NULL != hnd);

    CHECK_SPLICE(node->json->jdoc, OcilibJsonNodeSplice(node, hnd));

    node->handle = hnd;

    SET_SUCCESS();

#else
    OCI_NOT_USED(node);
    OCI_NOT_USED(value);
    CHECK(FALSE);
#endif

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeSetBoolean
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonNodeSetBoolean
(
    OCI_JsonNode *node,
    OCI_Boolean   value
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_JSON_NODE, node
    );

#if OCI_VERSION_COMPILE >= OCI_21_1

    jznScalarVal sval;
    jznDomNode  *hnd = NULL;

    CHECK_PTR(OCI_IPC_JSON_NODE, node);
    CHECK_PTR(OCI_IPC_JSON, node->json);
    CHECK_PTR(OCI_IPC_CONNECTION, node->json->con);
    CHECK_FEATURE(node->json->con, OCI_FEATURE_JSON, OCI_21_1);
    CHECK_JSON_DOC(node->json);
    if (node->type != OCI_JNT_BOOLEAN) { THROW_NO_ARGS(OcilibExceptionTypeNotCompatible); }

    memset(&sval, 0, sizeof(sval));
    sval.type_jznScalarVal = (0 != value) ? JZNVAL_TRUE : JZNVAL_FALSE;

    hnd = (jznDomNode *) JsonDomNewScalar(node->json->jdoc, &sval);
    CHECK_JSON(node->json->jdoc, NULL != hnd);

    CHECK_SPLICE(node->json->jdoc, OcilibJsonNodeSplice(node, hnd));

    node->handle = hnd;

    SET_SUCCESS();

#else
    OCI_NOT_USED(node);
    OCI_NOT_USED(value);
    CHECK(FALSE);
#endif

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeSetBinary
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonNodeSetBinary
(
    OCI_JsonNode *node,
    const void   *value,
    OCI_UInt32    length
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_JSON_NODE, node
    );

#if OCI_VERSION_COMPILE >= OCI_21_1

    jznScalarVal sval;
    jznDomNode  *hnd = NULL;

    CHECK_PTR(OCI_IPC_JSON_NODE, node);
    CHECK_PTR(OCI_IPC_VOID, value);
    CHECK_PTR(OCI_IPC_JSON, node->json);
    CHECK_PTR(OCI_IPC_CONNECTION, node->json->con);
    CHECK_FEATURE(node->json->con, OCI_FEATURE_JSON, OCI_21_1);
    CHECK_JSON_DOC(node->json);
    if (node->type != OCI_JNT_BINARY) { THROW_NO_ARGS(OcilibExceptionTypeNotCompatible); }

    memset(&sval, 0, sizeof(sval));
    sval.type_jznScalarVal   = JZNVAL_BINARY;
    sval.binval_jznScalarVal = (ub1 *) value;
    sval.binlen_jznScalarVal = (ub4) length;

    hnd = (jznDomNode *) JsonDomNewScalar(node->json->jdoc, &sval);
    CHECK_JSON(node->json->jdoc, NULL != hnd);

    CHECK_SPLICE(node->json->jdoc, OcilibJsonNodeSplice(node, hnd));

    node->handle = hnd;

    SET_SUCCESS();

#else
    OCI_NOT_USED(node);
    OCI_NOT_USED(value);
    OCI_NOT_USED(length);
    CHECK(FALSE);
#endif

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeSetNull
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonNodeSetNull
(
    OCI_JsonNode *node
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_JSON_NODE, node
    );

#if OCI_VERSION_COMPILE >= OCI_21_1

    jznScalarVal sval;
    jznDomNode  *hnd = NULL;

    CHECK_PTR(OCI_IPC_JSON_NODE, node);
    CHECK_PTR(OCI_IPC_JSON, node->json);
    CHECK_PTR(OCI_IPC_CONNECTION, node->json->con);
    CHECK_FEATURE(node->json->con, OCI_FEATURE_JSON, OCI_21_1);
    CHECK_JSON_DOC(node->json);

    memset(&sval, 0, sizeof(sval));
    sval.type_jznScalarVal = JZNVAL_NULL;

    hnd = (jznDomNode *) JsonDomNewScalar(node->json->jdoc, &sval);
    CHECK_JSON(node->json->jdoc, NULL != hnd);

    CHECK_SPLICE(node->json->jdoc, OcilibJsonNodeSplice(node, hnd));

    node->handle = hnd;
    node->type   = OCI_JNT_NULL;

    SET_SUCCESS();

#else
    OCI_NOT_USED(node);
    CHECK(FALSE);
#endif

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeSetField
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonNodeSetField
(
    OCI_JsonNode   *obj,
    const OCI_Char *name,
    OCI_JsonNode   *value
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_JSON_NODE, obj
    );

#if OCI_VERSION_COMPILE >= OCI_21_1
    oratext *orakey  = NULL;
    OCI_Size ora_len = 0;

    CHECK_PTR(OCI_IPC_JSON_NODE, obj);
    CHECK_PTR(OCI_IPC_STRING, name);
    CHECK_PTR(OCI_IPC_JSON_NODE, value);
    CHECK_PTR(OCI_IPC_JSON, obj->json);
    CHECK_PTR(OCI_IPC_CONNECTION, obj->json->con);
    CHECK_FEATURE(obj->json->con, OCI_FEATURE_JSON, OCI_21_1);
    CHECK_JSON_DOC(obj->json);
    if (obj->type != OCI_JNT_OBJECT) { THROW_NO_ARGS(OcilibExceptionTypeNotCompatible); }
    CHECK_COMPAT(value->json == obj->json);
    if (!value->owned) { THROW_NO_ARGS(OcilibExceptionJsonNodeNotOwned); }
    if (JsonNodeReachesNode(obj->json->jdoc, (jznDomNode *) obj->handle, (jznDomNode *) value->handle)) { THROW_NO_ARGS(OcilibExceptionJsonNodeCycle); }

    orakey = JsonNodeGetMbcsString(obj->json->env, name, 0, &ora_len);

    CHECK_NULL(orakey);

    CHECK_JSON(obj->json->jdoc,
               JsonDomPutFieldValue(obj->json->jdoc, (jznDomObject *)obj->handle,
                                    orakey, (ub2) ora_len, value->handle) == 0);

    value->owned = FALSE;

    SET_SUCCESS();

#else
    OCI_NOT_USED(obj);
    OCI_NOT_USED(name);
    OCI_NOT_USED(value);
    CHECK(FALSE);
#endif

    CLEANUP_AND_EXIT_FUNC
    (

        OcilibStringReleaseDBMbcsString(obj->json->env, (char *) orakey);
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeSetItem
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonNodeSetItem
(
    OCI_JsonNode *arr,
    OCI_UInt32    index,
    OCI_JsonNode *value
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_JSON_NODE, arr
    );

#if OCI_VERSION_COMPILE >= OCI_21_1

    CHECK_PTR(OCI_IPC_JSON_NODE, arr);
    CHECK_PTR(OCI_IPC_JSON_NODE, value);
    CHECK_PTR(OCI_IPC_JSON, arr->json);
    CHECK_PTR(OCI_IPC_CONNECTION, arr->json->con);
    CHECK_FEATURE(arr->json->con, OCI_FEATURE_JSON, OCI_21_1);
    CHECK_JSON_DOC(arr->json);
    if (arr->type != OCI_JNT_ARRAY) { THROW_NO_ARGS(OcilibExceptionTypeNotCompatible); }
    CHECK_COMPAT(value->json == arr->json);
    if (index >= JsonDomGetArraySize(arr->json->jdoc, (jznDomArray *)arr->handle)) { THROW(OcilibExceptionOutOfBounds, (OCI_Int32) index); }
    if (!value->owned) { THROW_NO_ARGS(OcilibExceptionJsonNodeNotOwned); }
    if (JsonNodeReachesNode(arr->json->jdoc, (jznDomNode *) arr->handle, (jznDomNode *) value->handle)) { THROW_NO_ARGS(OcilibExceptionJsonNodeCycle); }

    CHECK_JSON(arr->json->jdoc,
               JsonDomReplaceItem(arr->json->jdoc, (jznDomArray *)arr->handle,
                                  value->handle, (ub4)index) != 0);

    value->owned = FALSE;

    SET_SUCCESS();

#else
    OCI_NOT_USED(arr);
    OCI_NOT_USED(index);
    OCI_NOT_USED(value);
    CHECK(FALSE);
#endif

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeAppendItem
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonNodeAppendItem
(
    OCI_JsonNode *arr,
    OCI_JsonNode *value
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_JSON_NODE, arr
    );

#if OCI_VERSION_COMPILE >= OCI_21_1

    CHECK_PTR(OCI_IPC_JSON_NODE, arr);
    CHECK_PTR(OCI_IPC_JSON_NODE, value);
    CHECK_PTR(OCI_IPC_JSON, arr->json);
    CHECK_PTR(OCI_IPC_CONNECTION, arr->json->con);
    CHECK_FEATURE(arr->json->con, OCI_FEATURE_JSON, OCI_21_1);
    CHECK_JSON_DOC(arr->json);
    if (arr->type != OCI_JNT_ARRAY) { THROW_NO_ARGS(OcilibExceptionTypeNotCompatible); }
    CHECK_COMPAT(value->json == arr->json);

    if (!value->owned) { THROW_NO_ARGS(OcilibExceptionJsonNodeNotOwned); }
    if (JsonNodeReachesNode(arr->json->jdoc, (jznDomNode *) arr->handle, (jznDomNode *) value->handle)) { THROW_NO_ARGS(OcilibExceptionJsonNodeCycle); }

    CHECK_JSON(arr->json->jdoc,
               JsonDomAppendItem(arr->json->jdoc, (jznDomArray *)arr->handle, value->handle) != 0);

    value->owned = FALSE;

    SET_SUCCESS();

#else
    OCI_NOT_USED(arr);
    OCI_NOT_USED(value);
    CHECK(FALSE);
#endif

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeCreateDate
 * --------------------------------------------------------------------------------------------- */

OCI_JsonNode * OcilibJsonNodeCreateDate
(
    OCI_Json *json,
    OCI_Date *value
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_JsonNode*, NULL,
        /* context */ OCI_IPC_JSON, json
    );

#if OCI_VERSION_COMPILE >= OCI_21_1

    OCI_JsonNode *node = NULL;
    jznDomNode   *hnd  = NULL;

    CHECK_PTR(OCI_IPC_JSON, json);
    CHECK_PTR(OCI_IPC_DATE, value);
    CHECK_PTR(OCI_IPC_CONNECTION, json->con);
    CHECK_FEATURE(json->con, OCI_FEATURE_JSON, OCI_21_1);
    CHECK_JSON_DOC(json);

    hnd = (jznDomNode *) JsonDomNewScalarVal(json->jdoc, JZNVAL_OCI_DATE, value->handle);

    CHECK_JSON(json->jdoc, NULL != hnd);

    node = OcilibJsonNodeInitialize(json, hnd, OCI_JNT_DATE, TRUE);

    CHECK_NULL(node);

    SET_RETVAL(node);

#else
    OCI_NOT_USED(json);
    OCI_NOT_USED(value);
    CHECK(FALSE);
#endif

    CLEANUP_AND_EXIT_FUNC
    (
        if (FAILURE && NULL != node)
        {
            OcilibJsonNodeFree(node);
            node = NULL;
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeCreateTimestamp
 * --------------------------------------------------------------------------------------------- */

OCI_JsonNode * OcilibJsonNodeCreateTimestamp
(
    OCI_Json      *json,
    OCI_Timestamp *value
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_JsonNode*, NULL,
        /* context */ OCI_IPC_JSON, json
    );

#if OCI_VERSION_COMPILE >= OCI_21_1

    OCI_JsonNode *node = NULL;
    jznDomNode   *hnd  = NULL;

    CHECK_PTR(OCI_IPC_JSON, json);
    CHECK_PTR(OCI_IPC_TIMESTAMP, value);
    CHECK_PTR(OCI_IPC_CONNECTION, json->con);
    CHECK_FEATURE(json->con, OCI_FEATURE_JSON, OCI_21_1);
    CHECK_JSON_DOC(json);

    hnd = (jznDomNode *) JsonDomNewScalarVal(json->jdoc, JZNVAL_OCI_DATETIME, value->handle);

    CHECK_JSON(json->jdoc, NULL != hnd);

    node = OcilibJsonNodeInitialize(json, hnd, OCI_JNT_TIMESTAMP, TRUE);

    CHECK_NULL(node);

    SET_RETVAL(node);

#else
    OCI_NOT_USED(json);
    OCI_NOT_USED(value);
    CHECK(FALSE);
#endif

    CLEANUP_AND_EXIT_FUNC
    (
        if (FAILURE && NULL != node)
        {
            OcilibJsonNodeFree(node);
            node = NULL;
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeCreateInterval
 * --------------------------------------------------------------------------------------------- */

OCI_JsonNode * OcilibJsonNodeCreateInterval
(
    OCI_Json     *json,
    OCI_Interval *value
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_JsonNode*, NULL,
        /* context */ OCI_IPC_JSON, json
    );

#if OCI_VERSION_COMPILE >= OCI_21_1

    OCI_JsonNode *node = NULL;
    jznDomNode   *hnd  = NULL;

    CHECK_PTR(OCI_IPC_JSON, json);
    CHECK_PTR(OCI_IPC_INTERVAL, value);
    CHECK_PTR(OCI_IPC_CONNECTION, json->con);
    CHECK_FEATURE(json->con, OCI_FEATURE_JSON, OCI_21_1);
    CHECK_JSON_DOC(json);

    hnd = (jznDomNode *) JsonDomNewScalarVal(json->jdoc, JZNVAL_OCI_INTERVAL, value->handle);

    CHECK_JSON(json->jdoc, NULL != hnd);

    node = OcilibJsonNodeInitialize(json, hnd, OCI_JNT_INTERVAL, TRUE);

    CHECK_NULL(node);

    SET_RETVAL(node);

#else
    OCI_NOT_USED(json);
    OCI_NOT_USED(value);
    CHECK(FALSE);
#endif

    CLEANUP_AND_EXIT_FUNC
    (
        if (FAILURE && NULL != node)
        {
            OcilibJsonNodeFree(node);
            node = NULL;
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeSetDate
 * --------------------------------------------------------------------------------------------- */
OCI_Boolean OcilibJsonNodeSetDate
(
    OCI_JsonNode *node,
    OCI_Date     *value
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_JSON_NODE, node
    );

#if OCI_VERSION_COMPILE >= OCI_21_1

    CHECK_PTR(OCI_IPC_JSON_NODE, node);
    CHECK_PTR(OCI_IPC_DATE, value);
    CHECK_PTR(OCI_IPC_JSON, node->json);
    CHECK_PTR(OCI_IPC_CONNECTION, node->json->con);
    CHECK_FEATURE(node->json->con, OCI_FEATURE_JSON, OCI_21_1);
    CHECK_JSON_DOC(node->json);
    if (node->type != OCI_JNT_DATE) { THROW_NO_ARGS(OcilibExceptionTypeNotCompatible); }

    CHECK_SPLICE(node->json->jdoc,
               OcilibJsonNodeSetTemporal(node, JZNVAL_OCI_DATE, value->handle));

    SET_SUCCESS();

#else
    OCI_NOT_USED(node);
    OCI_NOT_USED(value);
    CHECK(FALSE);
#endif

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeSetTimestamp
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonNodeSetTimestamp
(
    OCI_JsonNode  *node,
    OCI_Timestamp *value
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_JSON_NODE, node
    );

#if OCI_VERSION_COMPILE >= OCI_21_1

    CHECK_PTR(OCI_IPC_JSON_NODE, node);
    CHECK_PTR(OCI_IPC_TIMESTAMP, value);
    CHECK_PTR(OCI_IPC_JSON, node->json);
    CHECK_PTR(OCI_IPC_CONNECTION, node->json->con);
    CHECK_FEATURE(node->json->con, OCI_FEATURE_JSON, OCI_21_1);
    CHECK_JSON_DOC(node->json);
    if (node->type != OCI_JNT_TIMESTAMP) { THROW_NO_ARGS(OcilibExceptionTypeNotCompatible); }

    CHECK_SPLICE(node->json->jdoc,
               OcilibJsonNodeSetTemporal(node, JZNVAL_OCI_DATETIME, value->handle));

    SET_SUCCESS();

#else
    OCI_NOT_USED(node);
    OCI_NOT_USED(value);
    CHECK(FALSE);
#endif

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeSetInterval
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonNodeSetInterval
(
    OCI_JsonNode *node,
    OCI_Interval *value
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_JSON_NODE, node
    );

#if OCI_VERSION_COMPILE >= OCI_21_1

    CHECK_PTR(OCI_IPC_JSON_NODE, node);
    CHECK_PTR(OCI_IPC_INTERVAL, value);
    CHECK_PTR(OCI_IPC_JSON, node->json);
    CHECK_PTR(OCI_IPC_CONNECTION, node->json->con);
    CHECK_FEATURE(node->json->con, OCI_FEATURE_JSON, OCI_21_1);
    CHECK_JSON_DOC(node->json);
    if (node->type != OCI_JNT_INTERVAL) { THROW_NO_ARGS(OcilibExceptionTypeNotCompatible); }

    CHECK_SPLICE(node->json->jdoc,
               OcilibJsonNodeSetTemporal(node, JZNVAL_OCI_INTERVAL, value->handle));

    SET_SUCCESS();

#else
    OCI_NOT_USED(node);
    OCI_NOT_USED(value);
    CHECK(FALSE);
#endif

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeInsertItem
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonNodeInsertItem
(
    OCI_JsonNode *arr,
    OCI_UInt32    index,
    OCI_JsonNode *value
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_JSON_NODE, arr
    );

    jznDomNode *hnd = NULL;

#if OCI_VERSION_COMPILE >= OCI_21_1

    CHECK_PTR(OCI_IPC_JSON_NODE, arr);
    CHECK_PTR(OCI_IPC_JSON_NODE, value);
    CHECK_PTR(OCI_IPC_JSON, arr->json);
    CHECK_PTR(OCI_IPC_CONNECTION, arr->json->con);
    CHECK_FEATURE(arr->json->con, OCI_FEATURE_JSON, OCI_21_1);
    CHECK_JSON_DOC(arr->json);
    if (arr->type != OCI_JNT_ARRAY) { THROW_NO_ARGS(OcilibExceptionTypeNotCompatible); }
    CHECK_COMPAT(value->json == arr->json);
    if (index > JsonDomGetArraySize(arr->json->jdoc, (jznDomArray *)arr->handle)) { THROW(OcilibExceptionOutOfBounds, (OCI_Int32) index); }

    if (!value->owned) { THROW_NO_ARGS(OcilibExceptionJsonNodeNotOwned); }
    if (JsonNodeReachesNode(arr->json->jdoc, (jznDomNode *) arr->handle, (jznDomNode *) value->handle)) { THROW_NO_ARGS(OcilibExceptionJsonNodeCycle); }

    hnd = value->handle;

    CHECK_JSON(arr->json->jdoc,
               JsonDomInsertElements(arr->json->jdoc, (jznDomArray *)arr->handle,
                                     (ub4) index, hnd) != 0);

    value->owned = FALSE;

    SET_SUCCESS();
#else
    OCI_NOT_USED(arr);
    OCI_NOT_USED(index);
    OCI_NOT_USED(value);
    CHECK(FALSE);
#endif

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeRemoveItem
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonNodeRemoveItem
(
    OCI_JsonNode *arr,
    OCI_UInt32    index
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_JSON_NODE, arr
    );

#if OCI_VERSION_COMPILE >= OCI_21_1

    CHECK_PTR(OCI_IPC_JSON_NODE, arr);
    CHECK_PTR(OCI_IPC_JSON, arr->json);
    CHECK_PTR(OCI_IPC_CONNECTION, arr->json->con);
    CHECK_FEATURE(arr->json->con, OCI_FEATURE_JSON, OCI_21_1);
    CHECK_JSON_DOC(arr->json);
    if (arr->type != OCI_JNT_ARRAY) { THROW_NO_ARGS(OcilibExceptionTypeNotCompatible); }
    if (index >= JsonDomGetArraySize(arr->json->jdoc, (jznDomArray *)arr->handle)) { THROW(OcilibExceptionOutOfBounds, (OCI_Int32) index); }

    CHECK_JSON(arr->json->jdoc,
               JsonDomDeleteItem(arr->json->jdoc, (jznDomArray *)arr->handle, (ub4) index) != 0);

    SET_SUCCESS();
#else
    OCI_NOT_USED(arr);
    OCI_NOT_USED(index);
    CHECK(FALSE);
#endif

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeHasField
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonNodeHasField
(
    OCI_JsonNode   *node,
    const OCI_Char *name
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_JSON_NODE, node
    );
    oratext *orakey  = NULL;
    OCI_Size ora_len = 0;

#if OCI_VERSION_COMPILE >= OCI_21_1

    CHECK_PTR(OCI_IPC_JSON_NODE, node);
    CHECK_PTR(OCI_IPC_STRING, name);
    CHECK_PTR(OCI_IPC_JSON, node->json);
    CHECK_PTR(OCI_IPC_CONNECTION, node->json->con);
    CHECK_FEATURE(node->json->con, OCI_FEATURE_JSON, OCI_21_1);
    CHECK_JSON_DOC(node->json);
    if (node->type != OCI_JNT_OBJECT) { THROW_NO_ARGS(OcilibExceptionTypeNotCompatible); }

    orakey = JsonNodeGetMbcsString(node->json->env, name, 0, &ora_len);

    CHECK_NULL(orakey);

    if (NULL != JsonDomGetFieldPos(node->json->jdoc, (jznDomObject *)node->handle,
                                   orakey, (ub2) ora_len))
    {
        SET_SUCCESS();
    }
    else
    {
        JsonNodeDrainDomError(node->json->jdoc);
    }
#else
    OCI_NOT_USED(node);
    OCI_NOT_USED(name);
    CHECK(FALSE);
#endif

    CLEANUP_AND_EXIT_FUNC
    (

        OcilibStringReleaseDBMbcsString(node->json->env, (char *) orakey);
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeRemoveField
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonNodeRemoveField
(
    OCI_JsonNode   *node,
    const OCI_Char *name
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_JSON_NODE, node
    );
    oratext *orakey  = NULL;
    OCI_Size ora_len = 0;

#if OCI_VERSION_COMPILE >= OCI_21_1

    CHECK_PTR(OCI_IPC_JSON_NODE, node);
    CHECK_PTR(OCI_IPC_STRING, name);
    CHECK_PTR(OCI_IPC_JSON, node->json);
    CHECK_PTR(OCI_IPC_CONNECTION, node->json->con);
    CHECK_FEATURE(node->json->con, OCI_FEATURE_JSON, OCI_21_1);
    CHECK_JSON_DOC(node->json);
    if (node->type != OCI_JNT_OBJECT) { THROW_NO_ARGS(OcilibExceptionTypeNotCompatible); }

    orakey = JsonNodeGetMbcsString(node->json->env, name, 0, &ora_len);

    CHECK_NULL(orakey);

    CHECK_JSON(node->json->jdoc,
               JsonDomDeleteFieldByName(node->json->jdoc, (jznDomObject *)node->handle,
                                        orakey, (ub2) ora_len) != 0);

    SET_SUCCESS();
#else
    OCI_NOT_USED(node);
    OCI_NOT_USED(name);
    CHECK(FALSE);
#endif

    CLEANUP_AND_EXIT_FUNC
    (

        OcilibStringReleaseDBMbcsString(node->json->env, (char *) orakey);
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeClear
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonNodeClear
(
    OCI_JsonNode *node
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_JSON_NODE, node
    );

    jznDomNameValuePair *nvps  = NULL;
    ub4                  count = 0;
    ub4                  i     = 0;

#if OCI_VERSION_COMPILE >= OCI_21_1

    CHECK_PTR(OCI_IPC_JSON_NODE, node);
    CHECK_PTR(OCI_IPC_JSON, node->json);
    CHECK_PTR(OCI_IPC_CONNECTION, node->json->con);
    CHECK_FEATURE(node->json->con, OCI_FEATURE_JSON, OCI_21_1);
    CHECK_JSON_DOC(node->json);

    if (node->type == OCI_JNT_ARRAY)
    {
        count = JsonDomGetArraySize(node->json->jdoc, (jznDomArray *)node->handle);

        CHECK_JSON(node->json->jdoc,
                   JsonDomDeleteItems(node->json->jdoc, (jznDomArray *)node->handle,
                                      0, count) == count);
    }
    else if (node->type == OCI_JNT_OBJECT)
    {
        count = JsonDomGetNumFields(node->json->jdoc, (jznDomObject *)node->handle);

        if (count > 0)
        {
            nvps = OcilibMemoryAlloc(node->json->env, OCI_IPC_VOID, sizeof(*nvps), count, TRUE);

            CHECK_NULL(nvps);

            CHECK_JSON(node->json->jdoc,
                       count == JsonDomGetFields(node->json->jdoc, (jznDomObject *)node->handle,
                                                 0, count, nvps));

            for (i = 0; i < count; i++)
            {
                CHECK_JSON(node->json->jdoc,
                           JsonDomDeleteField(node->json->jdoc, (jznDomObject *)node->handle,
                                              &nvps[i].name_jznDomNameValuePair) != 0);
            }
        }
    }
    else
    {
        THROW_NO_ARGS(OcilibExceptionTypeNotCompatible);
    }

    SET_SUCCESS();
#else
    OCI_NOT_USED(node);
    CHECK(FALSE);
#endif

    CLEANUP_AND_EXIT_FUNC
    (
        if (NULL != nvps)
        {
            OcilibMemoryFree(node->json->env, nvps);
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeGetParent
 * --------------------------------------------------------------------------------------------- */

OCI_JsonNode * OcilibJsonNodeGetParent
(
    OCI_JsonNode *node
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_JsonNode *, NULL,
        /* context */ OCI_IPC_JSON_NODE, node
    );

    OCI_JsonNode *parent = NULL;

#if OCI_VERSION_COMPILE >= OCI_21_1

    jznDomNode *hnd = NULL;

    CHECK_PTR(OCI_IPC_JSON_NODE, node);
    CHECK_PTR(OCI_IPC_JSON, node->json);
    CHECK_PTR(OCI_IPC_CONNECTION, node->json->con);
    CHECK_FEATURE(node->json->con, OCI_FEATURE_JSON, OCI_21_1);
    CHECK_JSON_DOC(node->json);

    hnd = JsonDomGetParent(node->json->jdoc, (jznDomNode *)node->handle);

    if (NULL != hnd)
    {
        parent = OcilibJsonNodeInitialize(node->json, hnd, OCI_JNT_NULL, FALSE);

        CHECK_NULL(parent);
    }
    else
    {
        JsonNodeDrainDomError(node->json->jdoc);
    }

    SET_RETVAL(parent);
#else
    OCI_NOT_USED(node);
    CHECK(FALSE);
#endif

    CLEANUP_AND_EXIT_FUNC
    (
        if (FAILURE && NULL != parent)
        {
            OcilibJsonNodeFree(parent);
            parent = NULL;
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeGetValue
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonNodeGetValue
(
    OCI_JsonNode   *node,
    OCI_NumericType type,
    void           *value
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_JSON_NODE, node
    );

    OCI_Number *num = NULL;

#if OCI_VERSION_COMPILE >= OCI_21_1

    CHECK_PTR(OCI_IPC_JSON_NODE, node);
    CHECK_PTR(OCI_IPC_VOID, value);

    num = OcilibJsonNodeGetNumber(node);

    CHECK_NULL(num);

    CHECK(OcilibNumberGetValue(num, type, value));

    SET_SUCCESS();
#else
    OCI_NOT_USED(node);
    OCI_NOT_USED(type);
    OCI_NOT_USED(value);
    CHECK(FALSE);
#endif

    CLEANUP_AND_EXIT_FUNC
    (
        if (NULL != num)
        {
            OcilibNumberFree(num);
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeSetValue
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonNodeSetValue
(
    OCI_JsonNode   *node,
    OCI_NumericType type,
    void           *value
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_JSON_NODE, node
    );

    OCI_Number *num = NULL;

#if OCI_VERSION_COMPILE >= OCI_21_1

    CHECK_PTR(OCI_IPC_JSON_NODE, node);
    CHECK_PTR(OCI_IPC_VOID, value);
    CHECK_PTR(OCI_IPC_JSON, node->json);
    CHECK_PTR(OCI_IPC_CONNECTION, node->json->con);
    CHECK_FEATURE(node->json->con, OCI_FEATURE_JSON, OCI_21_1);
    CHECK_JSON_DOC(node->json);

    num = OcilibNumberCreate(node->json->env);

    CHECK_NULL(num);

    CHECK(OcilibNumberSetValue(num, type, value));

    CHECK(OcilibJsonNodeSetNumber(node, num));

    SET_SUCCESS();
#else
    OCI_NOT_USED(node);
    OCI_NOT_USED(type);
    OCI_NOT_USED(value);
    CHECK(FALSE);
#endif

    CLEANUP_AND_EXIT_FUNC
    (
        if (NULL != num)
        {
            OcilibNumberFree(num);
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeGetByPath
 * --------------------------------------------------------------------------------------------- */

OCI_JsonNode * OcilibJsonNodeGetByPath
(
    OCI_JsonNode   *node,
    const OCI_Char *path
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_JsonNode *, NULL,
        /* context */ OCI_IPC_JSON_NODE, node
    );

    OCI_JsonNode *cur  = NULL;
    OCI_JsonNode *next = NULL;
    OCI_Char     *seg  = NULL;

#if OCI_VERSION_COMPILE >= OCI_21_1

    const OCI_Char *p = path;

    CHECK_PTR(OCI_IPC_JSON_NODE, node);
    CHECK_PTR(OCI_IPC_STRING, path);
    CHECK_PTR(OCI_IPC_JSON, node->json);
    CHECK_PTR(OCI_IPC_CONNECTION, node->json->con);
    CHECK_FEATURE(node->json->con, OCI_FEATURE_JSON, OCI_21_1);
    CHECK_JSON_DOC(node->json);

    if (OCI_TEXT('$') == *p)
    {
        p++;
    }

    cur = node;

    while (0 != *p)
    {
        OCI_Size seglen = 0;

        if (OCI_TEXT('.') == *p)
        {
            p++;
        }

        if (OCI_TEXT('[') == *p)
        {
            OCI_UInt32  idx      = 0;
            OCI_Boolean overflow = FALSE;

            p++;

            while (*p >= OCI_TEXT('0') && *p <= OCI_TEXT('9'))
            {
                const OCI_UInt32 digit = (OCI_UInt32)(*p - OCI_TEXT('0'));

                if (!overflow)
                {
                    if (idx > ((((OCI_UInt32) -1) - digit) / 10))
                    {
                        overflow = TRUE;
                    }
                    else
                    {
                        idx = idx * 10 + digit;
                    }
                }

                p++;
            }

            if (OCI_TEXT(']') != *p) { THROW(OcilibExceptionParsingToken, *p); }
            p++;

            /* an overflowing index can never be within array bounds */

            if (overflow ||
                cur->type != OCI_JNT_ARRAY ||
                idx >= OcilibJsonNodeGetItemCount(cur))
            {
                goto not_found;
            }

            next = OcilibJsonNodeGetItem(cur, idx);

            CHECK_NULL(next);
        }
        else
        {
            const OCI_Char *start = p;

            while (0 != *p && OCI_TEXT('.') != *p && OCI_TEXT('[') != *p)
            {
                p++;
            }

            seglen = (OCI_Size)(p - start);

            if (0 == seglen) { THROW(OcilibExceptionParsingToken, *p); }

            seg = OcilibMemoryAlloc(node->json->env, OCI_IPC_VOID, sizeof(OCI_Char), seglen + 1, TRUE);

            CHECK_NULL(seg);

            memcpy(seg, start, sizeof(OCI_Char) * seglen);
            seg[seglen] = 0;

            if (cur->type != OCI_JNT_OBJECT ||
                FALSE == OcilibJsonNodeHasField(cur, seg))
            {
                goto not_found;
            }

            next = OcilibJsonNodeGetFieldByName(cur, seg);

            CHECK_NULL(next);

            FREE(seg);
        }

        if (cur != node)
        {
            OcilibJsonNodeFree(cur);
        }

        cur  = next;
        next = NULL;
    }

    if (cur != node)
    {
        SET_RETVAL(cur);
        cur = NULL;
    }
    else if (0 == *p)
    {
        /* path resolved to the node itself ("$" or empty path) */
        cur = OcilibJsonNodeInitialize(node->json, (JsonDomNode *) node->handle, node->type, FALSE);

        CHECK_NULL(cur);

        SET_RETVAL(cur);
        cur = NULL;
    }

not_found:

    /* do NOT SET_RETVAL here: the success path falls through and must keep cur */
    ;

#else
    OCI_NOT_USED(node);
    OCI_NOT_USED(path);
    CHECK(FALSE);
#endif

    CLEANUP_AND_EXIT_FUNC
    (
        if (NULL != seg)
        {
            FREE(seg);
        }
        if (NULL != cur && cur != node)
        {
            OcilibJsonNodeFree(cur);
            cur = NULL;
        }
        if (NULL != next)
        {
            OcilibJsonNodeFree(next);
            next = NULL;
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeGetInt16
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonNodeGetInt16
(
    OCI_JsonNode *node,
    OCI_Int16    *value
)
{
    OCL_JSON_NODE_NUMBER_GETTER(OCI_NUM_INT16);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeGetUInt16
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonNodeGetUInt16
(
    OCI_JsonNode *node,
    OCI_UInt16   *value
)
{
    OCL_JSON_NODE_NUMBER_GETTER(OCI_NUM_UINT16);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeGetInt32
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonNodeGetInt32
(
    OCI_JsonNode *node,
    OCI_Int32    *value
)
{
    OCL_JSON_NODE_NUMBER_GETTER(OCI_NUM_INT32);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeGetUInt32
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonNodeGetUInt32
(
    OCI_JsonNode *node,
    OCI_UInt32   *value
)
{
    OCL_JSON_NODE_NUMBER_GETTER(OCI_NUM_UINT32);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeGetInt64
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonNodeGetInt64
(
    OCI_JsonNode *node,
    OCI_Int64    *value
)
{
    OCL_JSON_NODE_NUMBER_GETTER(OCI_NUM_INT64);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeGetUInt64
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonNodeGetUInt64
(
    OCI_JsonNode *node,
    OCI_UInt64   *value
)
{
    OCL_JSON_NODE_NUMBER_GETTER(OCI_NUM_UINT64);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeGetFloat
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonNodeGetFloat
(
    OCI_JsonNode *node,
    OCI_Float    *value
)
{
    OCL_JSON_NODE_NUMBER_GETTER(OCI_NUM_FLOAT);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeGetDouble
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonNodeGetDouble
(
    OCI_JsonNode *node,
    OCI_Double   *value
)
{
    OCL_JSON_NODE_NUMBER_GETTER(OCI_NUM_DOUBLE);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeSetInt16
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonNodeSetInt16
(
    OCI_JsonNode *node,
    OCI_Int16     value
)
{
    OCL_JSON_NODE_NUMBER_SETTER(OCI_NUM_INT16);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeSetUInt16
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonNodeSetUInt16
(
    OCI_JsonNode *node,
    OCI_UInt16    value
)
{
    OCL_JSON_NODE_NUMBER_SETTER(OCI_NUM_UINT16);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeSetInt32
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonNodeSetInt32
(
    OCI_JsonNode *node,
    OCI_Int32     value
)
{
    OCL_JSON_NODE_NUMBER_SETTER(OCI_NUM_INT32);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeSetUInt32
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonNodeSetUInt32
(
    OCI_JsonNode *node,
    OCI_UInt32    value
)
{
    OCL_JSON_NODE_NUMBER_SETTER(OCI_NUM_UINT32);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeSetInt64
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonNodeSetInt64
(
    OCI_JsonNode *node,
    OCI_Int64     value
)
{
    OCL_JSON_NODE_NUMBER_SETTER(OCI_NUM_INT64);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeSetUInt64
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonNodeSetUInt64
(
    OCI_JsonNode *node,
    OCI_UInt64    value
)
{
    OCL_JSON_NODE_NUMBER_SETTER(OCI_NUM_UINT64);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeSetFloat
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonNodeSetFloat
(
    OCI_JsonNode *node,
    OCI_Float     value
)
{
    OCL_JSON_NODE_NUMBER_SETTER(OCI_NUM_FLOAT);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeSetDouble
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonNodeSetDouble
(
    OCI_JsonNode *node,
    OCI_Double    value
)
{
    OCL_JSON_NODE_NUMBER_SETTER(OCI_NUM_DOUBLE);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeCreate
 * --------------------------------------------------------------------------------------------- */

OCI_JsonNode * OcilibJsonNodeCreate
(
    OCI_Json    *json,
    OCI_JsonType type
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_JsonNode*, NULL,
        /* context */ OCI_IPC_JSON, json
    );

#if OCI_VERSION_COMPILE >= OCI_21_1

    OCI_JsonNode *node = NULL;

    CHECK_PTR(OCI_IPC_JSON, json);
    CHECK_PTR(OCI_IPC_CONNECTION, json->con);
    CHECK_FEATURE(json->con, OCI_FEATURE_JSON, OCI_21_1);
    CHECK_JSON_DOC(json);

    switch (type)
    {
        case OCI_JNT_NULL:
            node = OcilibJsonNodeCreateNull(json);
            break;
        case OCI_JNT_OBJECT:
            node = OcilibJsonNodeCreateObject(json);
            break;
        case OCI_JNT_ARRAY:
            node = OcilibJsonNodeCreateArray(json);
            break;
        case OCI_JNT_STRING:
            node = OcilibJsonNodeCreateString(json, OCI_TEXT(""), 0);
            break;
        case OCI_JNT_NUMBER:
        {
            OCI_Number *num = OcilibNumberCreate(json->env);
            if (NULL != num)
            {
                node = OcilibJsonNodeCreateNumber(json, num);
                OcilibNumberFree(num);
            }
            break;
        }
        case OCI_JNT_BOOLEAN:
            node = OcilibJsonNodeCreateBoolean(json, FALSE);
            break;
        case OCI_JNT_BINARY:
            node = OcilibJsonNodeCreateBinary(json, NULL, 0);
            break;
        case OCI_JNT_DATE:
        {
            OCI_Date *date = OcilibDateCreate(json->env);
            if (NULL != date)
            {
                node = OcilibJsonNodeCreateDate(json, date);
                OcilibDateFree(date);
            }
            break;
        }
        case OCI_JNT_TIMESTAMP:
        {
            OCI_Timestamp *tsp = OcilibTimestampCreate(json->env, OCI_TIMESTAMP);
            if (NULL != tsp)
            {
                node = OcilibJsonNodeCreateTimestamp(json, tsp);
                OcilibTimestampFree(tsp);
            }
            break;
        }
        case OCI_JNT_INTERVAL:
        {
            OCI_Interval *itv = OcilibIntervalCreate(json->env, OCI_INTERVAL_YM);
            if (NULL != itv)
            {
                node = OcilibJsonNodeCreateInterval(json, itv);
                OcilibIntervalFree(itv);
            }
            break;
        }
        default:
            THROW_NO_ARGS(OcilibExceptionTypeNotCompatible);
            break;
    }

    CHECK_NULL(node);

    SET_RETVAL(node);

#else
    OCI_NOT_USED(json);
    OCI_NOT_USED(type);
    CHECK(FALSE);
#endif

    CLEANUP_AND_EXIT_FUNC
    (
        if (FAILURE && NULL != node)
        {
            OcilibJsonNodeFree(node);
            node = NULL;
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeRemoveItems
 * --------------------------------------------------------------------------------------------- */

OCI_UInt32 OcilibJsonNodeRemoveItems
(
    OCI_JsonNode *arr,
    OCI_UInt32    start,
    OCI_UInt32    count
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_UInt32, 0,
        /* context */ OCI_IPC_JSON_NODE, arr
    );

#if OCI_VERSION_COMPILE >= OCI_21_1

    ub4 deleted = 0;

    CHECK_PTR(OCI_IPC_JSON_NODE, arr);
    CHECK_PTR(OCI_IPC_JSON, arr->json);
    CHECK_PTR(OCI_IPC_CONNECTION, arr->json->con);
    CHECK_FEATURE(arr->json->con, OCI_FEATURE_JSON, OCI_21_1);
    CHECK_JSON_DOC(arr->json);
    if (arr->type != OCI_JNT_ARRAY) { THROW_NO_ARGS(OcilibExceptionTypeNotCompatible); }

    {
        const ub4 size = JsonDomGetArraySize(arr->json->jdoc, (jznDomArray *)arr->handle);

        CHECK_MIN(count, 1);

        if (start >= size || count > size - start)
        {
            THROW(OcilibExceptionOutOfBounds, (OCI_Int32) start);
        }

        deleted = JsonDomDeleteItems(arr->json->jdoc, (jznDomArray *)arr->handle,
                                     (ub4) start, (ub4) count);

        CHECK_JSON(arr->json->jdoc, deleted == count);
    }

    SET_RETVAL((OCI_UInt32) deleted);
#else
    OCI_NOT_USED(arr);
    OCI_NOT_USED(start);
    OCI_NOT_USED(count);
    CHECK(FALSE);
#endif

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeRenameField
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonNodeRenameField
(
    OCI_JsonNode   *node,
    const OCI_Char *old_name,
    const OCI_Char *new_name
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_JSON_NODE, node
    );

#if OCI_VERSION_COMPILE >= OCI_21_1

    char     *dbold      = NULL;
    char     *dbnew      = NULL;
    OCI_Int32 dbold_size = -1;
    OCI_Int32 dbnew_size = -1;

    CHECK_PTR(OCI_IPC_JSON_NODE, node);
    CHECK_PTR(OCI_IPC_STRING, old_name);
    CHECK_PTR(OCI_IPC_STRING, new_name);
    CHECK_PTR(OCI_IPC_JSON, node->json);
    CHECK_PTR(OCI_IPC_CONNECTION, node->json->con);
    CHECK_FEATURE(node->json->con, OCI_FEATURE_JSON, OCI_21_1);
    CHECK_JSON_DOC(node->json);
    if (node->type != OCI_JNT_OBJECT) { THROW_NO_ARGS(OcilibExceptionTypeNotCompatible); }

    dbold = OcilibStringGetDBMbcsString(node->json->env, old_name, &dbold_size);
    CHECK_NULL(dbold);

    dbnew = OcilibStringGetDBMbcsString(node->json->env, new_name, &dbnew_size);
    CHECK_NULL(dbnew);

    CHECK_JSON(node->json->jdoc,
               0 == JsonDomRenameField(node->json->jdoc, (jznDomObject *)node->handle,
                                       (oratext *) dbold, (ub2) dbold_size,
                                       (oratext *) dbnew, (ub2) dbnew_size));

    SET_SUCCESS();
#else
    OCI_NOT_USED(node);
    OCI_NOT_USED(old_name);
    OCI_NOT_USED(new_name);
    CHECK(FALSE);
#endif

    CLEANUP_AND_EXIT_FUNC
    (
        OcilibStringReleaseDBMbcsString(node->json->env, dbold);
        OcilibStringReleaseDBMbcsString(node->json->env, dbnew);
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeEquals
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonNodeEquals
(
    OCI_JsonNode *node1,
    OCI_JsonNode *node2
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_JSON_NODE, node1
    );

#if OCI_VERSION_COMPILE >= OCI_21_1

    CHECK_PTR(OCI_IPC_JSON_NODE, node1);
    CHECK_PTR(OCI_IPC_JSON_NODE, node2);
    CHECK_PTR(OCI_IPC_JSON, node1->json);
    CHECK_PTR(OCI_IPC_JSON, node2->json);
    CHECK_PTR(OCI_IPC_CONNECTION, node1->json->con);
    CHECK_FEATURE(node1->json->con, OCI_FEATURE_JSON, OCI_21_1);
    CHECK_JSON_DOC(node1->json);
    CHECK_JSON_DOC(node2->json);

    if (node1 == node2)
    {
        SET_RETVAL(TRUE);
    }
    else
    {
        SET_RETVAL((OCI_Boolean) JsonDomEquals(node1->json->jdoc, (jznDomNode *)node1->handle,
                                               node2->json->jdoc, (jznDomNode *)node2->handle));
        JsonNodeDrainDomError(node1->json->jdoc);
    }
#else
    OCI_NOT_USED(node1);
    OCI_NOT_USED(node2);
    CHECK(FALSE);
#endif

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeClone
 * --------------------------------------------------------------------------------------------- */

OCI_JsonNode * OcilibJsonNodeClone
(
    OCI_Json     *json,
    OCI_JsonNode *src
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_JsonNode*, NULL,
        /* context */ OCI_IPC_JSON, json
    );

#if OCI_VERSION_COMPILE >= OCI_21_1

    OCI_JsonNode *node   = NULL;
    jznDomNode   *copied = NULL;

    CHECK_PTR(OCI_IPC_JSON, json);
    CHECK_PTR(OCI_IPC_JSON_NODE, src);
    CHECK_PTR(OCI_IPC_JSON, src->json);
    CHECK_PTR(OCI_IPC_CONNECTION, json->con);
    CHECK_FEATURE(json->con, OCI_FEATURE_JSON, OCI_21_1);
    CHECK_JSON_DOC(json);
    CHECK_JSON_DOC(src->json);

    /* the copy is born detached; its wrapper owns it */

    copied = JsonDomCopy(src->json->jdoc, (jznDomNode *) src->handle, json->jdoc);

    CHECK_JSON(json->jdoc, NULL != copied);

    node = OcilibJsonNodeInitialize(json, copied, OCI_JNT_NULL, TRUE);

    if (NULL == node)
    {
        /* ownership never established: reclaim the copy */

        JsonDomFreeNode(json->jdoc, copied);
    }

    CHECK_NULL(node);

    SET_RETVAL(node);

#else
    OCI_NOT_USED(json);
    OCI_NOT_USED(src);
    CHECK(FALSE);
#endif

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeCopy
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonNodeCopy
(
    OCI_JsonNode *node,
    OCI_JsonNode *src
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_JSON_NODE, node
    );

#if OCI_VERSION_COMPILE >= OCI_21_1

    jznDomNode *copied = NULL;

    CHECK_PTR(OCI_IPC_JSON_NODE, node);
    CHECK_PTR(OCI_IPC_JSON_NODE, src);
    CHECK_PTR(OCI_IPC_JSON, node->json);
    CHECK_PTR(OCI_IPC_JSON, src->json);
    CHECK_PTR(OCI_IPC_CONNECTION, node->json->con);
    CHECK_FEATURE(node->json->con, OCI_FEATURE_JSON, OCI_21_1);
    CHECK_JSON_DOC(node->json);
    CHECK_JSON_DOC(src->json);

    /* deep-copy then repoint: the DOM frees the previous node when the splice replaces it */

    copied = JsonDomCopy(src->json->jdoc, (jznDomNode *)src->handle, node->json->jdoc);

    CHECK_JSON(node->json->jdoc, NULL != copied);

    CHECK_SPLICE(node->json->jdoc, OcilibJsonNodeSplice(node, (jznDomNode *) copied));

    node->handle = (void *) copied;
    node->type   = src->type;

    JsonNodeDropCachedStr(node);

    SET_SUCCESS();
#else
    OCI_NOT_USED(node);
    OCI_NOT_USED(src);
    CHECK(FALSE);
#endif

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonNodeGetJson
 * --------------------------------------------------------------------------------------------- */

OCI_Json * OcilibJsonNodeGetJson
(
    OCI_JsonNode *node
)
{
    GET_PROP
    (
        /* result */ OCI_Json *, NULL,
        /* handle */ OCI_IPC_JSON_NODE, node,
        /* member */ json
    );
}
