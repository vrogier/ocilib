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

#include "json.h"
#include "jsonnode.h"

#include "array.h"
#include "macros.h"
#include "memory.h"
#include "stringutils.h"
#include "stringwriter.h"

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonInitialize
 * --------------------------------------------------------------------------------------------- */

OCI_Json * OcilibJsonInitialize
(
    OCI_Connection *con,
    OCI_Json       *json,
    OCIJson        *handle
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Json*, NULL,
        /* context */ OCI_IPC_CONNECTION, con
    );

#if OCI_VERSION_COMPILE >= OCI_21_1

    CHECK_PTR(OCI_IPC_CONNECTION, con);
    CHECK_FEATURE(con, OCI_FEATURE_JSON, OCI_21_1);

    if (NULL == json)
    {
        ALLOC_HANDLE(OCI_IPC_JSON, json);
    }

    json->env    = con->env;
    json->con    = con;
    json->jdoc   = NULL;
    json->handle = handle;

    if (NULL == json->handle)
    {
        json->hstate = OCI_OBJECT_ALLOCATED;

        CHECK
        (
            OcilibMemoryAllocDescriptor
            (
                con->env,
                (dvoid  *) con->env->handle,
                (dvoid **) (void *) &json->handle,
                OCI_DTYPE_JSON
            )
        );
    }
    else if (OCI_OBJECT_ALLOCATED_ARRAY != json->hstate)
    {
        json->hstate = OCI_OBJECT_FETCHED_CLEAN;
    }

#else

    OCI_NOT_USED(con);
    OCI_NOT_USED(json);
    OCI_NOT_USED(handle);

    THROW(OcilibExceptionNotAvailable, OCI_FEATURE_JSON);

#endif

    CLEANUP_AND_EXIT_FUNC
    (
        if (FAILURE && NULL != json)
        {
            OcilibJsonFree(json);
            json = NULL;
        }

        SET_RETVAL(json);
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonCreate
 * --------------------------------------------------------------------------------------------- */

OCI_Json * OcilibJsonCreate
(
    OCI_Connection *con
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Json*, NULL,
        /* context */ OCI_IPC_CONNECTION, con
    );

    CHECK_PTR(OCI_IPC_CONNECTION, con);
    CHECK_FEATURE(con, OCI_FEATURE_JSON, OCI_21_1);

#if OCI_VERSION_COMPILE >= OCI_21_1

    SET_RETVAL(OcilibJsonInitialize(con, NULL, NULL));

#else

    OCI_NOT_USED(con);

    THROW(OcilibExceptionNotAvailable, OCI_FEATURE_JSON);

#endif

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonFree
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonFree
(
    OCI_Json *json
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_JSON, json
    );

    CHECK_PTR(OCI_IPC_JSON, json);

    CHECK_FEATURE(json->con, OCI_FEATURE_JSON, OCI_21_1);

#if OCI_VERSION_COMPILE >= OCI_21_1

    if (OCI_OBJECT_ALLOCATED == json->hstate && NULL != json->handle)
    {
        /* json->jdoc is owned by the OCIJson descriptor */

        OcilibMemoryFreeDescriptor(json->con->env, (dvoid *) json->handle, OCI_DTYPE_JSON);
        json->handle = NULL;
        json->jdoc   = NULL;
    }

    if (OCI_OBJECT_ALLOCATED_ARRAY != json->hstate)
    {
        OcilibErrorResetSource(NULL, json);

        FREE(json);
    }

#endif

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonArrayCreate
 * --------------------------------------------------------------------------------------------- */

OCI_Json ** OcilibJsonArrayCreate
(
    OCI_Connection *con,
    OCI_UInt32      nbelem
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Json**, NULL,
        /* context */ OCI_IPC_CONNECTION, con
    );

    OCI_Array *arr = NULL;

    CHECK_PTR(OCI_IPC_CONNECTION, con);
    CHECK_MIN(nbelem, 1);
    CHECK_FEATURE(con, OCI_FEATURE_JSON, OCI_21_1);

#if OCI_VERSION_COMPILE >= OCI_21_1

    arr = OcilibArrayCreate
          (
              con->env, con, nbelem, OCI_CDT_JSON, 0,
              sizeof(OCIJson*), sizeof(OCI_Json),
              OCI_DTYPE_JSON, NULL
          );

    CHECK_NULL(arr);

    SET_RETVAL((OCI_Json**)arr->tab_obj);

#else

    OCI_NOT_USED(con);
    OCI_NOT_USED(nbelem);

    THROW(OcilibExceptionNotAvailable, OCI_FEATURE_JSON);

#endif

    CLEANUP_AND_EXIT_FUNC
    (
        if (FAILURE && NULL != arr)
        {
            OcilibArrayDispose(arr);
            FREE(arr);
            arr = NULL;
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonArrayFree
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonArrayFree
(
    OCI_Json **jsons
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_VOID, jsons
    );

    CHECK_PTR(OCI_IPC_VOID, jsons);

    SET_RETVAL(OcilibArrayFreeFromHandles(jsons[0] ? jsons[0]->env : NULL, (void**)jsons));

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonGetConnection
 * --------------------------------------------------------------------------------------------- */

OCI_Connection * OcilibJsonGetConnection
(
    OCI_Json *json
)
{
    GET_PROP
    (
        /* result */ OCI_Connection*, NULL,
        /* handle */ OCI_IPC_JSON, json,
        /* member */ con
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonLoadText
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonLoadText
(
    OCI_Json          *json,
    const OCI_Char    *json_text,
    OCI_UInt32         length,
    OCI_JsonValidation validation,
    OCI_JsonEncoding   encoding
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_JSON, json
    );

    OCI_Int32 dbsize = (length == 0 ? -1 : (OCI_Int32)(length * sizeof(OCI_Char)));
    char     *mbstr  = NULL;

    CHECK_PTR(OCI_IPC_JSON, json);
    CHECK_PTR(OCI_IPC_VOID, json_text);
    CHECK_PTR(OCI_IPC_CONNECTION, json->con);
    CHECK_FEATURE(json->con, OCI_FEATURE_JSON, OCI_21_1);

#if OCI_VERSION_COMPILE >= OCI_21_1

    /* JZN text exchange is byte-oriented UTF-8 whatever the environment
       charset: the helper borrows the buffer on MBCS builds and transcodes
       OCI_Char to UTF-8 on wide builds (same convention as OcilibJsonNode
       setters). Feeding raw UTF-16 relies on JZN_INPUT_DETECT sniffing a
       BOM-less UTF-16 buffer — older clients (e.g. instant client 21.15)
       silently parse it to an empty document. */

    mbstr = OcilibStringGetDBMbcsString(json->con->env, json_text, &dbsize);
    CHECK_NULL(mbstr);

    CHECK_OCI
    (
        json->con->env->err,
        OCIJsonTextBufferParse,
        json->con->env->handle,
        json->handle,
        mbstr,
        (oraub8) dbsize,
        (ub4) validation,
        (ub2) (OCI_CHAR_WIDE == json->con->env->charset ? OCI_JTE_UTF8 : encoding),
        json->con->env->err,
        OCI_DEFAULT
    );

    json->jdoc = NULL;

    SET_SUCCESS();

#else

    OCI_NOT_USED(json_text);
    OCI_NOT_USED(length);
    OCI_NOT_USED(validation);
    OCI_NOT_USED(encoding);
    OCI_NOT_USED(dbsize);
    OCI_NOT_USED(mbstr);

#endif

    CLEANUP_AND_EXIT_FUNC
    (
        if (NULL != mbstr)
        {
            OcilibStringReleaseDBMbcsString(json->con->env, mbstr);
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonLoadBinary
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonLoadBinary
(
    OCI_Json   *json,
    const void *data,
    OCI_UInt32  length
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_JSON, json
    );

    CHECK_PTR(OCI_IPC_JSON, json);
    CHECK_PTR(OCI_IPC_VOID, data);
    CHECK_PTR(OCI_IPC_CONNECTION, json->con);
    CHECK_FEATURE(json->con, OCI_FEATURE_JSON, OCI_21_1);

#if OCI_VERSION_COMPILE >= OCI_21_1

    CHECK_OCI
    (
        json->con->env->err,
        OCIJsonBinaryBufferLoad,
        json->con->env->handle,
        json->handle,
        (ub1 *) data,
        (oraub8) length,
        json->con->env->err,
        OCI_DEFAULT
    );

    json->jdoc = NULL;

    SET_SUCCESS();

#else

    OCI_NOT_USED(data);
    OCI_NOT_USED(length);

#endif

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonWriteText
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonWriteText
(
    OCI_Json       *json,
    OCI_JsonPrint   print,
    OCI_TextWriter *writer
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_JSON, json
    );

    /* first serialization attempt uses a stack buffer: small documents
       (the common case) need no heap allocation at all. Larger ones fall
       into the doubling retry loop since OCIJsonToTextBuffer has no
       size-query mode. */

    char stack_buf[2048];

    char    *heapstr       = NULL;
    char    *dbstr         = stack_buf;
    oraub8   capacity      = (oraub8) sizeof(stack_buf);
    oraub8   bytes         = 0;
    OCI_Size required_size = 0;

    sword res = OCI_ERROR;

    CHECK_PTR(OCI_IPC_JSON, json);
    CHECK_PTR(OCI_IPC_VOID, writer);
    CHECK_PTR(OCI_IPC_CONNECTION, json->con);
    CHECK_FEATURE(json->con, OCI_FEATURE_JSON, OCI_21_1);

#if OCI_VERSION_COMPILE >= OCI_21_1

    /* request AL32UTF8 output: JZN text exchange is byte-oriented UTF-8
       whatever the environment charset. OCI_JSON_TEXT_ENV_NLS asks for the
       environment csid — UTF-16 on wide builds — which older clients (e.g.
       instant client 21.15) silently fail to produce. */

    const OCI_Int32 max_attempts = 16;
    OCI_Int32       attempt      = 0;

    do
    {
        attempt++;
        bytes = capacity;

        res = json->con->env->api->OCIJsonToTextBuffer
              (
                  json->con->handle,
                  json->handle,
                  (OraText *) dbstr,
                  &bytes,
                  (ub4) print,
                  json->con->env->err,
                  OCI_DEFAULT
              );

        if (res < 0)
        {
            sb4 err_code = 0;

            OCI_ERROR_GET(json->con->env->err, &err_code, NULL, 0);

            if ((OCI_ORA_JSON_BUFFER_UNDERFLOW == err_code) && (attempt < max_attempts))
            {
                capacity *= 2;

                if (NULL != heapstr)
                {
                    FREE(heapstr);
                }

                heapstr = (char *) OcilibMemoryAlloc(json->con->env, OCI_IPC_STRING,
                                                     sizeof(char), (OCI_Size) capacity, FALSE);
                CHECK_NULL(heapstr);

                dbstr = heapstr;

                continue;
            }

            OcilibExceptionOCI(&ocilib_call_context, json->con->env->err, res);
            CHECK(res >= 0);
        }
    }
    while (res < 0);

    /* dbstr holds AL32UTF8 — OcilibStringUTF8ToNative is a bounded copy on
       MBCS builds and a real UTF-8 -> UTF-16 transcode on wide builds */

    required_size = OcilibStringUTF8ToNative(dbstr, (OCI_Size) bytes, NULL, 0);

    if (NULL != writer->buffer && writer->length < writer->capacity)
    {
        const OCI_Size remaining_size = writer->capacity - writer->length;

        if (remaining_size >= required_size)
        {
            OcilibStringUTF8ToNative(dbstr, (OCI_Size) bytes,
                                     writer->buffer + writer->length,
                                     remaining_size + 1);
        }
    }

    OcilibStringWriterCommit(writer, required_size);

#else

    OCI_NOT_USED(print);
    OCI_NOT_USED(writer);

    CHECK(FALSE);

#endif

    SET_SUCCESS();

    CLEANUP_AND_EXIT_FUNC
    (
        if (NULL != heapstr)
        {
            FREE(heapstr);
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonToText
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonToText
(
    OCI_Json     *json,
    OCI_JsonPrint print,
    OCI_Char     *buffer,
    OCI_Size     *length
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_JSON, json
    );

    OCI_Size  size        = 0;
    OCI_Char *work_buffer = NULL;

    CHECK_PTR(OCI_IPC_JSON, json);
    CHECK_PTR(OCI_IPC_VOID, length);

    if (NULL != buffer && *length > 0)
    {
        const OCI_Size capacity = *length - 1;

        size        = capacity;
        work_buffer = buffer;
    }

    OCI_TextWriter writer;

    OcilibStringWriterInit(&writer, work_buffer, size);
    CHECK(OcilibJsonWriteText(json, print, &writer));

    size = writer.length;

    CHECK(OcilibStringCheckTextBuffer(&ocilib_call_context, size, buffer, length));

    if (NULL != buffer)
    {
        *length = size;
    }

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonToBinary
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonToBinary
(
    OCI_Json   *json,
    void       *buffer,
    OCI_UInt32 *length
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_JSON, json
    );

    oraub8 bytes = 0;

    CHECK_PTR(OCI_IPC_JSON, json);
    CHECK_PTR(OCI_IPC_VOID, length);
    CHECK_PTR(OCI_IPC_CONNECTION, json->con);
    CHECK_FEATURE(json->con, OCI_FEATURE_JSON, OCI_21_1);

#if OCI_VERSION_COMPILE >= OCI_21_1

    if (NULL == buffer)
    {
        CHECK_OCI
        (
            json->con->env->err,
            OCIJsonBinaryLengthGet,
            json->con->handle,
            json->handle,
            &bytes,
            json->con->env->err,
            OCI_DEFAULT
        );

        *length = (OCI_UInt32) bytes;

        SET_SUCCESS();
    }
    else
    {
        bytes = (oraub8) *length;

        CHECK_OCI
        (
            json->con->env->err,
            OCIJsonToBinaryBuffer,
            json->con->handle,
            json->handle,
            (ub1 *) buffer,
            &bytes,
            json->con->env->err,
            OCI_DEFAULT
        );

        *length = (OCI_UInt32) bytes;

        SET_SUCCESS();
    }

#else

    OCI_NOT_USED(buffer);

#endif

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonClone
 * --------------------------------------------------------------------------------------------- */

OCI_Json * OcilibJsonClone
(
    OCI_Json *json
)
{
    CLONE_IMPL
    (
        /* type   */ Json,
        /* handle */ OCI_IPC_JSON, json,
        /* create */ OcilibJsonCreate(OcilibJsonGetConnection(json))
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonCopy
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonCopy
(
    OCI_Json *dest,
    OCI_Json *src
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_JSON, src
    );

    ub1 *bin = NULL;

    CHECK_PTR(OCI_IPC_JSON, src);
    CHECK_PTR(OCI_IPC_JSON, dest);
    CHECK_PTR(OCI_IPC_CONNECTION, src->con);
    CHECK_FEATURE(src->con, OCI_FEATURE_JSON, OCI_21_1);

#if OCI_VERSION_COMPILE >= OCI_21_1

    OCI_UInt32 bin_len = 0;

    CHECK(OcilibJsonToBinary(src, NULL, &bin_len));

    if (0 == bin_len)
    {
        /* empty source document (created, never populated): there is no content
           to serialize. Copying it must yield an empty destination */
        if (OCI_OBJECT_ALLOCATED == dest->hstate)
        {
            /* reset the destination descriptor to its virgin state rather than
               leaving any previous content behind */
            if (NULL != dest->handle)
            {
                CHECK(OcilibMemoryFreeDescriptor(dest->con->env, (dvoid *) dest->handle, OCI_DTYPE_JSON));
                dest->handle = NULL;
                dest->jdoc   = NULL;
            }

            CHECK
            (
                OcilibMemoryAllocDescriptor
                (
                    dest->con->env,
                    (dvoid *) dest->con->env->handle,
                    (dvoid **) (void *) &dest->handle,
                    OCI_DTYPE_JSON
                )
            );

            SET_SUCCESS();
            JUMP_CLEANUP();
        }
        else
        {
            /* a destination not owning its descriptor cannot be reseated. If it
               already is empty the correct end state is reached; otherwise fall
               through to the regular transfer, which fails honestly since empty
               content cannot be serialized */
            OCI_UInt32 dest_len = 0;

            CHECK(OcilibJsonToBinary(dest, NULL, &dest_len));

            if (0 == dest_len)
            {
                SET_SUCCESS();
                JUMP_CLEANUP();
            }
        }
    }

    bin = (ub1 *) OcilibMemoryAlloc(src->con->env, OCI_IPC_VOID, (OCI_Size) bin_len, 1, FALSE);
    CHECK_PTR(OCI_IPC_VOID, bin);

    OCI_UInt32 bin_len2 = bin_len;
    CHECK(OcilibJsonToBinary(src, bin, &bin_len2));

    CHECK(OcilibJsonLoadBinary(dest, bin, bin_len));

    OcilibMemoryFree(src->con->env, bin);
    bin = NULL;

    SET_SUCCESS();

#else

    OCI_NOT_USED(dest);

#endif

    CLEANUP_AND_EXIT_FUNC
    (
        if (NULL != bin)
        {
            OcilibMemoryFree(src->con->env, bin);
            bin = NULL;
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonSetMutable
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonSetMutable
(
    OCI_Json   *json,
    OCI_Boolean value
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_JSON, json
    );

    CHECK_PTR(OCI_IPC_JSON, json);
    CHECK_PTR(OCI_IPC_CONNECTION, json->con);
    CHECK_FEATURE(json->con, OCI_FEATURE_JSON, OCI_21_1);

#if OCI_VERSION_COMPILE >= OCI_21_1

    {
        ub1 flag = (ub1) value;

        CHECK_ATTRIB_SET
        (
            OCI_DTYPE_JSON, OCI_ATTR_JSON_DOM_MUTABLE,
            json->handle, &flag, sizeof(flag),
            json->con->env->err
        );
    }

    SET_SUCCESS();

#else

    OCI_NOT_USED(value);

#endif

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonIsMutable
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonIsMutable
(
    OCI_Json *json
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_JSON, json
    );

    CHECK_PTR(OCI_IPC_JSON, json);
    CHECK_PTR(OCI_IPC_CONNECTION, json->con);
    CHECK_FEATURE(json->con, OCI_FEATURE_JSON, OCI_21_1);

#if OCI_VERSION_COMPILE >= OCI_21_1

    {
        boolean flag = 0;
        ub4     size = sizeof(flag);

        CHECK_ATTRIB_GET
        (
            OCI_DTYPE_JSON, OCI_ATTR_JSON_DOM_MUTABLE,
            json->handle, &flag, &size,
            json->con->env->err
        );

        SET_RETVAL((OCI_Boolean) flag);
    }

#else

    OCI_NOT_USED(json);

#endif

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonEnsureDoc
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonEnsureDoc
(
    OCI_Json *json
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_JSON, json
    );

    CHECK_PTR(OCI_IPC_JSON, json);
    CHECK_PTR(OCI_IPC_CONNECTION, json->con);
    CHECK_FEATURE(json->con, OCI_FEATURE_JSON, OCI_21_1);

#if OCI_VERSION_COMPILE >= OCI_21_1

    if (NULL == json->jdoc)
    {
        CHECK_OCI
        (
            json->con->env->err,
            OCIJsonDomDocGet,
            json->con->handle,
            json->handle,
            (JsonDomDoc**) &json->jdoc,
            json->con->env->err,
            OCI_DEFAULT
        );
    }

    if (NULL == json->jdoc)
    {
        THROW(OcilibExceptionNullPointer, OCI_IPC_JSON);
    }

    SET_SUCCESS();

#else

    OCI_NOT_USED(json);

    CHECK(FALSE);

#endif

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonGetRoot
 * --------------------------------------------------------------------------------------------- */

OCI_JsonNode * OcilibJsonGetRoot
(
    OCI_Json *json
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_JsonNode*, NULL,
        /* context */ OCI_IPC_JSON, json
    );

    OCI_JsonNode *node = NULL;

    CHECK_PTR(OCI_IPC_JSON, json);
    CHECK_PTR(OCI_IPC_CONNECTION, json->con);
    CHECK_FEATURE(json->con, OCI_FEATURE_JSON, OCI_21_1);

#if OCI_VERSION_COMPILE >= OCI_21_1

    CHECK_JSON_DOC(json);

    jznDomNode *root = JsonDomGetRoot(json->jdoc);
    CHECK_JSON(json->jdoc, NULL != root);

    node = OcilibJsonNodeInitialize(json, root, OCI_JNT_NULL);
    CHECK_NULL(node);

    SET_RETVAL(node);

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
 * OcilibJsonSetRoot
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonSetRoot
(
    OCI_Json     *json,
    OCI_JsonNode *node
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_JSON, json
    );

    CHECK_PTR(OCI_IPC_JSON, json);
    CHECK_PTR(OCI_IPC_JSON_NODE, node);
    CHECK_PTR(OCI_IPC_CONNECTION, json->con);
    CHECK_FEATURE(json->con, OCI_FEATURE_JSON, OCI_21_1);
    CHECK_COMPAT(node->json == json);

#if OCI_VERSION_COMPILE >= OCI_21_1

    CHECK_JSON_DOC(json);

    /* Oracle 21 implements jznDomSetRootNode as void while later clients
       return jsonerr. Do not rely on the return value; verify the root. */

    JsonDomSetRoot(json->jdoc, node->handle);

    CHECK_JSON(json->jdoc, JsonDomGetRoot(json->jdoc) == node->handle);

    SET_SUCCESS();

#endif

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibJsonValidate
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibJsonValidate
(
    OCI_Json  * json,
    OCI_Json  * schema,
    OCI_Json ** errors
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_JSON, json
    );

    OCI_Json *errdoc = NULL;

    CHECK_PTR(OCI_IPC_JSON, json);
    CHECK_PTR(OCI_IPC_JSON, schema);
    CHECK_PTR(OCI_IPC_CONNECTION, json->con);
    CHECK_FEATURE(json->con, OCI_FEATURE_JSON, OCI_23_4);

#if OCI_VERSION_COMPILE >= OCI_21_1

    errdoc = OcilibJsonInitialize(json->con, NULL, NULL);
    CHECK_NULL(errdoc);

    CHECK_OCI
    (
        json->con->env->err,
        OCIJsonSchemaValidate,
        json->con->handle,
        json->handle,
        schema->handle,
        0,
        errdoc->handle,
        OCI_JSON_SCHEMA_ERROR_BASIC,
        json->con->err,
        OCI_DEFAULT
    );

    OCI_JsonNode *root  = OcilibJsonGetRoot(errdoc);
    OCI_JsonNode *vflag = (NULL == root)  ? NULL : OcilibJsonNodeGetFieldByName(root, OCI_TEXT("valid"));

    if (NULL != vflag)
    {
        SET_RETVAL(OcilibJsonNodeGetBoolean(vflag));
        OcilibJsonNodeFree(vflag);
    }

    if (NULL != root)
    {
        OcilibJsonNodeFree(root);
    }

    if (NULL != errors)
    {
        *errors = errdoc;
        errdoc  = NULL;
    }

#else

    OCI_NOT_USED(errors);

#endif

    CLEANUP_AND_EXIT_FUNC
    (
        if (NULL != errdoc)
        {
            OcilibJsonFree(errdoc);
        }
    );
}
