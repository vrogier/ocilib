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

#include "stringwriter.h"

#include "stringutils.h"
#include "collection.h"
#include "date.h"
#include "environment.h"
#include "error.h"
#include "json.h"
#include "file.h"
#include "interval.h"
#include "lob.h"
#include "long.h"
#include "memory.h"
#include "number.h"
#include "object.h"
#include "reference.h"
#include "timestamp.h"
#include "vector.h"

/* --------------------------------------------------------------------------------------------- *
 * OcilibStringWriterInit
 * --------------------------------------------------------------------------------------------- */

void OcilibStringWriterInit
(
    OCI_TextWriter *writer,
    OCI_Char       *buffer,
    OCI_Size        capacity
)
{
    if (NULL == writer)
    {
        return;
    }

    writer->buffer   = buffer;
    writer->capacity = buffer ? capacity : 0;
    writer->length   = 0;

    if (buffer)
    {
        buffer[0] = 0;
    }
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibStringWriterAppendChar
 * --------------------------------------------------------------------------------------------- */

void OcilibStringWriterAppendChar
(
    OCI_TextWriter *writer,
    OCI_Char        value
)
{
    if (NULL == writer)
    {
        return;
    }

    if (writer->buffer && writer->length < writer->capacity)
    {
        writer->buffer[writer->length]     = value;
        writer->buffer[writer->length + 1] = 0;
    }

    if (writer->length < SIZE_MAX)
    {
        writer->length++;
    }
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibStringWriterCommit
 * --------------------------------------------------------------------------------------------- */

void OcilibStringWriterCommit
(
    OCI_TextWriter *writer,
    OCI_Size        text_size
)
{
    if (text_size > SIZE_MAX - writer->length)
    {
        writer->length = SIZE_MAX;
    }
    else
    {
        writer->length += text_size;
    }

    if (writer->buffer)
    {
        const OCI_Size end = writer->length < writer->capacity ? writer->length : writer->capacity;

        writer->buffer[end] = 0;
    }
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibStringWriterWrite
 * --------------------------------------------------------------------------------------------- */

/* copies at most what fits in the remaining capacity, without advancing length.
   Length advancement and NUL termination are performed by OcilibStringWriterCommit() */

static void OcilibStringWriterWrite
(
    OCI_TextWriter *writer,
    const OCI_Char *text,
    OCI_Size        text_size
)
{
    if (writer->buffer && writer->length < writer->capacity)
    {
        const OCI_Size remaining = writer->capacity - writer->length;
        const OCI_Size count     = text_size < remaining ? text_size : remaining;

        memcpy(writer->buffer + writer->length, text, count * sizeof(OCI_Char));
    }
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibStringWriterAppendText
 * --------------------------------------------------------------------------------------------- */

void OcilibStringWriterAppendText
(
    OCI_TextWriter *writer,
    const OCI_Char *text,
    OCI_Size        text_size,
    OCI_Boolean     escape_quotes
)
{
    if (NULL == text)
    {
        return;
    }

    if (!escape_quotes)
    {
        OcilibStringWriterWrite(writer, text, text_size);
        OcilibStringWriterCommit(writer, text_size);

        return;
    }

    OCI_Size run_start = 0;

    for (OCI_Size i = 0; i < text_size; i++)
    {
        if (OCI_TEXT('\'') == text[i])
        {
            if (i > run_start)
            {
                OcilibStringWriterWrite(writer, text + run_start, i - run_start);
                OcilibStringWriterCommit(writer, i - run_start);
            }

            OcilibStringWriterAppendChar(writer, OCI_TEXT('\''));
            OcilibStringWriterAppendChar(writer, OCI_TEXT('\''));

            run_start = i + 1;
        }
    }

    if (text_size > run_start)
    {
        OcilibStringWriterWrite(writer, text + run_start, text_size - run_start);
        OcilibStringWriterCommit(writer, text_size - run_start);
    }
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibStringWriterAppendBinary
 * --------------------------------------------------------------------------------------------- */

void OcilibStringWriterAppendBinary
(
    OCI_TextWriter      *writer,
    const unsigned char *binary,
    OCI_Size             binary_size
)
{
    char hex_str[] = "0123456789ABCDEF";

    if (NULL == binary)
    {
        return;
    }

    if (writer->buffer && writer->length < writer->capacity)
    {
        OCI_Size pos = writer->length;

        for (OCI_Size i = 0; i < binary_size && pos < writer->capacity; i++)
        {
            writer->buffer[pos++] = (OCI_Char) hex_str[binary[i] >> 4];

            if (pos < writer->capacity)
            {
                writer->buffer[pos++] = (OCI_Char) hex_str[binary[i] & 0x0F];
            }
        }
    }

    OcilibStringWriterCommit(writer, binary_size > SIZE_MAX / 2 ? SIZE_MAX : binary_size * 2);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibStringWriterWriteNestedText
 * --------------------------------------------------------------------------------------------- */

static OCI_Boolean OcilibStringWriterWriteNestedText
(
    OCI_TextWriter *writer,
    OCI_Connection *con,
    void           *data,
    OCI_UInt32      datatype
)
{
    OCI_NOT_USED(con);

    if (NULL == data)
    {
        return FALSE;
    }

    switch (datatype)
    {
        case OCI_CDT_OBJECT:
        {
            return OcilibObjectWriteText((OCI_Object*)data, writer);
        }
        case OCI_CDT_COLLECTION:
        {
            return OcilibCollectionWriteText((OCI_Collection*)data, writer);
        }
        case OCI_CDT_VECTOR:
        {
            return OcilibVectorWriteText((OCI_Vector*) data, writer);
        }
        case OCI_CDT_JSON:
        {
            return OcilibJsonWriteText((OCI_Json*) data, 0, writer);
        }
        case OCI_CDT_REF:
        {
            return OcilibReferenceWriteText((OCI_Reference*) data, writer);
        }
        default:
        {
            return FALSE;
        }
    }
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibStringWriterGetLobTextUpperBound
 * --------------------------------------------------------------------------------------------- */

static OCI_Size OcilibStringWriterGetLobTextUpperBound
(
    OCI_Environment *env,
    OCI_UInt64       lob_length,
    OCI_LobType      lob_type,
    OCI_Boolean      quote
)
{
    OCI_Size multiplier = 1;

    if (OCI_BLOB == lob_type)
    {
        multiplier = OCI_TEXT_HEXADECIMAL_FACTOR;
    }
    else if (OCI_CHAR_WIDE == env->charset)
    {
        multiplier = OCI_TEXT_UTF16_UNITS_PER_CHAR;
    }
    else
    {
        multiplier = env->nls_char_max_bytes;

        if (0 == multiplier)
        {
            multiplier = OCI_UTF8_BYTES_PER_CHAR;
        }

        if (quote && multiplier < OCI_TEXT_QUOTE_ESCAPED_FACTOR)
        {
            multiplier = OCI_TEXT_QUOTE_ESCAPED_FACTOR;
        }
    }

    if (lob_length > (OCI_UInt64) (SIZE_MAX / multiplier))
    {
        return SIZE_MAX;
    }

    return (OCI_Size) (lob_length * multiplier);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibStringWriterWriteLob
 * --------------------------------------------------------------------------------------------- */

static OCI_Boolean OcilibStringWriterWriteLob
(
    OCI_TextWriter *writer,
    OCI_Connection *con,
    OCI_Lob        *lob,
    OCI_Boolean     quote
)
{
    OCI_Boolean res = TRUE;

    if (NULL == lob)
    {
        return FALSE;
    }

    const OCI_UInt64 lob_length = OcilibLobGetLength(lob);

    if (0 == lob_length)
    {
        /* Empty temporary collection lobs can report ORA-1403 instead of a
           zero length. A successfully queried zero length is valid too. Any
           other failure must remain visible to the caller. */

        OCI_Error *err = OcilibErrorGet(con->env, FALSE, FALSE);

        const OCI_Boolean has_error = (NULL != err && OCI_UNKNOWN != err->category && 0 != err->code);

        if (has_error)
        {
            if (OCI_ERR_CAT_OCI != err->category || OCI_ORA_NO_DATA_FOUND != err->code)
            {
                return FALSE;
            }

            OcilibErrorReset(err);
        }

        return TRUE;
    }

    if (NULL == writer->buffer)
    {
        OcilibStringWriterCommit(writer, OcilibStringWriterGetLobTextUpperBound(con->env, lob_length, lob->type, quote));
        return TRUE;
    }

    const OCI_UInt64 saved_offset = lob->offset;
    lob->offset = 1;

    unsigned char lob_buf[OCI_SIZE_LARGE_BUFFER];

    OCI_UInt64 position = 0;

    while (res && position < lob_length)
    {
        const OCI_UInt32 bytes_requested = sizeof(lob_buf) - sizeof(OCI_Char);

        OCI_UInt32 bytes_count = bytes_requested;
        OCI_UInt32 char_count  = (OCI_UInt32) (bytes_requested / sizeof(dbtext));

        if (OCI_BLOB == lob->type)
        {
            const OCI_UInt64 remaining = lob_length - position;

            if (remaining < bytes_count)
            {
                bytes_count = (OCI_UInt32) remaining;
            }
        }
        else
        {
            const OCI_UInt64 remaining = lob_length - position;

            if (remaining < char_count)
            {
                char_count = (OCI_UInt32) remaining;
            }
        }

        res = OcilibLobRead(lob, lob_buf, &char_count, &bytes_count);

        if (!res || 0 == bytes_count)
        {
            break;
        }

        if (OCI_BLOB == lob->type)
        {
            OcilibStringWriterAppendBinary(writer, lob_buf, bytes_count);
            position += bytes_count;
        }
        else
        {
            OcilibStringWriterAppendText(writer, (OCI_Char*)lob_buf,
                                         ocharcount(bytes_count), quote);
            position += char_count;
        }
    }

    lob->offset = saved_offset;

    return res && position == lob_length;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibStringWriterWriteType
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibStringWriterWriteType
(
    OCI_TextWriter *writer,
    OCI_Connection *con,
    OCI_Column     *col,
    void           *data,
    OCI_UInt32      data_size,
    OCI_Boolean     quote
)
{
    OCI_Boolean res = TRUE;

    if (NULL == writer || NULL == con || NULL == col)
    {
        return FALSE;
    }

    switch (col->datatype)
    {
        case OCI_CDT_OBJECT:
        case OCI_CDT_VECTOR:
        case OCI_CDT_COLLECTION:
        case OCI_CDT_JSON:
        {
            quote = FALSE;
            break;
        }
        default:
        {
            break;
        }
    }

    if (quote && NULL != data)
    {
        OcilibStringWriterAppendChar(writer, OCI_TEXT('\''));
    }

    switch (col->datatype)
    {
        case OCI_CDT_TEXT:
        {
            if (NULL != data)
            {
                OcilibStringWriterAppendText(writer, (OCI_Char*)data,
                                             dbcharcount(data_size), quote);
            }
            else
            {
                res = FALSE;
            }
            break;
        }
        case OCI_CDT_BOOLEAN:
        {
            if (NULL != data)
            {
                const OCI_Boolean value = *(OCI_Boolean*)data;

                OcilibStringWriterAppendText(writer,
                                             value ? OCI_STRING_TRUE : OCI_STRING_FALSE,
                                             (OCI_UInt32) (value ? OCI_STRING_TRUE_SIZE : OCI_STRING_FALSE_SIZE),
                                             FALSE);
            }
            else
            {
                res = FALSE;
            }
            break;
        }
        case OCI_CDT_NUMERIC:
        {
            if (NULL != data)
            {
                OCI_Char value_text[OCI_SIZE_BUFFER + 1];

                res = OcilibNumberToStringInternal(con->env, data, col->subtype,
                                                   value_text, OCI_SIZE_BUFFER, NULL);

                if (res)
                {
                    OcilibStringWriterAppendText(writer, value_text,
                                                 (OCI_UInt32) ostrlen(value_text), quote);
                }
            }
            else
            {
                res = FALSE;
            }
            break;
        }
        case OCI_CDT_DATETIME:
        {
            if (NULL != data)
            {
                OCI_Date       *date = (OCI_Date*)data;
                const OCI_Char *fmt  = OcilibEnvironmentGetFormat(date->env, OCI_FMT_DATE);

                OCI_Char value_text[OCI_SIZE_BUFFER + 1];
                OCI_Size text_length = (OCI_Size) OCI_SIZE_BUFFER + 1;

                res = OcilibDateToString(date, fmt, value_text, &text_length);

                if (res)
                {
                    OcilibStringWriterAppendText(writer, value_text,
                                                 (OCI_UInt32) text_length, quote);
                }
            }
            else
            {
                res = FALSE;
            }
            break;
        }
        case OCI_CDT_TIMESTAMP:
        {
            if (NULL != data)
            {
                OCI_Timestamp *tmsp = (OCI_Timestamp*)data;

                const OCI_Int32 fmt_type = tmsp->type == OCI_TIMESTAMP_TZ ? OCI_FMT_TIMESTAMP_TZ : OCI_FMT_TIMESTAMP;
                const OCI_Char *fmt      = OcilibEnvironmentGetFormat(tmsp->env, (OCI_FormatType) fmt_type);

                OCI_Char value_text[OCI_SIZE_BUFFER + 1];
                OCI_Size text_length = (OCI_Size) OCI_SIZE_BUFFER + 1;

                res = OcilibTimestampToString(tmsp, fmt, 0, value_text, &text_length);

                if (res)
                {
                    OcilibStringWriterAppendText(writer, value_text,
                                                 (OCI_UInt32) text_length, quote);
                }
            }
            else
            {
                res = FALSE;
            }
            break;
        }
        case OCI_CDT_INTERVAL:
        {
            if (NULL != data)
            {
                OCI_Char value_text[OCI_SIZE_BUFFER + 1];
                OCI_Size text_length = (OCI_Size) OCI_SIZE_BUFFER + 1;

                res = OcilibIntervalToString((OCI_Interval*)data,
                                             OCI_STRING_DEFAULT_PREC,
                                             OCI_STRING_DEFAULT_PREC,
                                             value_text, &text_length);

                if (res)
                {
                    OcilibStringWriterAppendText(writer, value_text,
                                                 (OCI_UInt32) text_length, quote);
                }
            }
            else
            {
                res = FALSE;
            }
            break;
        }
        case OCI_CDT_LONG:
        {
            OCI_Long *lg = (OCI_Long*)data;

            if (NULL != lg)
            {
                if (OCI_CLONG == col->subtype)
                {
                    OcilibStringWriterAppendText(writer, (OCI_Char*)OcilibLongGetBuffer(lg),
                                                 OcilibLongGetSize(lg), quote);
                }
                else
                {
                    OcilibStringWriterAppendBinary(writer, (unsigned char*)OcilibLongGetBuffer(lg),
                                                   OcilibLongGetSize(lg));
                }
            }
            else
            {
                res = FALSE;
            }
            break;
        }
        case OCI_CDT_RAW:
        {
            if (NULL != data)
            {
                OcilibStringWriterAppendBinary(writer, (unsigned char*)data, data_size);
            }
            else
            {
                res = FALSE;
            }
            break;
        }
        case OCI_CDT_LOB:
        {
            res = OcilibStringWriterWriteLob(writer, con, (OCI_Lob*)data, quote);
            break;
        }
        case OCI_CDT_FILE:
        {
            OCI_File *file = (OCI_File*)data;

            if (NULL != file)
            {
                const OCI_Char *dir  = OcilibFileGetDirectory(file);
                const OCI_Char *name = OcilibFileGetName(file);

                OcilibStringWriterAppendText(writer, dir,  (OCI_UInt32) ostrlen(dir),  TRUE);
                OcilibStringWriterAppendText(writer, OCI_TEXT("/"), 1, TRUE);
                OcilibStringWriterAppendText(writer, name, (OCI_UInt32) ostrlen(name), TRUE);
            }
            else
            {
                res = FALSE;
            }
            break;
        }
        case OCI_CDT_REF:
        case OCI_CDT_OBJECT:
        case OCI_CDT_VECTOR:
        case OCI_CDT_COLLECTION:
        case OCI_CDT_JSON:
        {
            res = OcilibStringWriterWriteNestedText(writer, con, data, col->datatype);
            break;
        }
        case OCI_CDT_CURSOR:
        {
            OCI_Statement *stmt = (OCI_Statement*)data;

            if (NULL != stmt)
            {
                OcilibStringWriterAppendText(writer, stmt->sql,
                                             (OCI_UInt32) ostrlen(stmt->sql), quote);
            }
            else
            {
                res = FALSE;
            }
            break;
        }
        default:
        {
            res = FALSE;
            break;
        }
    }

    if (res && quote && NULL != data)
    {
        OcilibStringWriterAppendChar(writer, OCI_TEXT('\''));
    }

    return res;
}
