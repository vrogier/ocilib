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

#include "stringutils.h"

#include "collection.h"
#include "date.h"
#include "environment.h"
#include "error.h"
#include "exception.h"
#include "json.h"
#include "file.h"
#include "interval.h"
#include "lob.h"
#include "long.h"
#include "macros.h"
#include "memory.h"
#include "number.h"
#include "object.h"
#include "reference.h"
#include "timestamp.h"
#include "vector.h"
#include "xmltype.h"

#include <limits.h>

/* --------------------------------------------------------------------------------------------- *
 * OcilibStringBinaryToString
 * --------------------------------------------------------------------------------------------- */

OCI_UInt32 OcilibStringBinaryToString
(
    const unsigned char* binary,
    OCI_UInt32           binary_size,
    OCI_Char           * buffer
)
{
    char hex_str[] = "0123456789ABCDEF";

    /* Each input byte produces two hex characters, so anything above
       UINT_MAX / 2 would wrap and make `buffer[len] = 0' write out of bounds. */

    if (binary_size > (UINT_MAX - 1) / 2)
    {
        binary_size = (UINT_MAX - 1) / 2;
    }

    const OCI_UInt32 len = binary_size * 2;

    if (buffer)
    {
        for (OCI_UInt32 i = 0; i < binary_size; i++)
        {
            buffer[i * 2 + 0] = hex_str[binary[i] >> 4];
            buffer[i * 2 + 1] = hex_str[binary[i] & 0x0F];
        }

        buffer[len] = 0;
    }

    return len;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibStringCharsToBytes
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibStringCharsToBytes
(
    OCI_Environment * env,
    OCI_UInt32        chars,
    OCI_UInt32      * bytes
)
{
    /* converts a character count (excluding NUL terminator) into the buffer
       size in bytes needed to hold it, applying the UTF-8 worst-case factor
       for MBCS/UTF-8 environments */

    if (NULL == bytes || NULL == env)
    {
        return FALSE;
    }

    const OCI_Size char_size = (TRUE == env->nls_utf8)
        ? (OCI_Size)OCI_UTF8_BYTES_PER_CHAR
        : sizeof(OCI_Char);

    /* Computed in OCI_Size: doing this in OCI_UInt32 wrapped for large requests
       and produced a buffer far smaller than *buffer_size claimed, which the
       callers then overran. */

    const OCI_Size needed = ((OCI_Size)chars + 1) * char_size;

    if (needed > (OCI_Size)UINT_MAX)
    {
        return FALSE;
    }

    *bytes = (OCI_UInt32)needed;

    return TRUE;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibStringRequestBuffer
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibStringRequestBuffer
(
    OCI_Environment* env,
    OCI_Char      ** buffer,
    OCI_UInt32     * buffer_size,
    OCI_UInt32       request_size
)
{
    /* request_size is a BYTE count; *buffer_size tracks the allocated
       capacity in bytes. Callers compute the byte size (see
       OcilibStringCharsToBytes for char-based requests). */

    OCI_Boolean res = FALSE;

    if (!buffer || !buffer_size || !env)
    {
        return FALSE;
    }

    if (!*buffer)
    {
        *buffer = (OCI_Char*)OcilibMemoryAlloc(env, OCI_IPC_STRING, (OCI_Size)request_size,
                                               (OCI_Size)1, TRUE);
    }
    else if (*buffer_size < request_size)
    {
        *buffer = (OCI_Char*)OcilibMemoryRealloc(env, *buffer, OCI_IPC_STRING, (OCI_Size)request_size,
                                                 (OCI_Size)1, TRUE);
    }

    if (*buffer)
    {
        *buffer_size = request_size;

        res = TRUE;
    }

    return res;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibStringCopyOracleToNative
 * --------------------------------------------------------------------------------------------- */

void OcilibStringCopyOracleToNative
(
    const dbtext * src,
    OCI_Char     * dst,
    OCI_Int32      count
)
{
    if (!src || !dst)
    {
        return;
    }

    if ((const void*) src != (const void*) dst)
    {
        memcpy(dst, src, (OCI_Size) count * sizeof(OCI_Char));
    }

    memset((char*) dst + ((OCI_Size) count * sizeof(OCI_Char)), 0, sizeof(OCI_Char));
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibStringMbcsToNative
 * --------------------------------------------------------------------------------------------- */

OCI_Size OcilibStringMbcsToNative
(
    const char* src,
    OCI_Char  * dst,
    OCI_Size    count
)
{
    /* Copies up to 'count' bytes of the MBCS source into 'dst', stopping at
       the source NUL. Widens bytes one-to-one (session charset / ASCII
       semantics — this is NOT a UTF-8 decoder, see OcilibStringUTF8ToNative).
       'dst' must have room for count + 1 elements and is always
       NUL-terminated. */

    OCI_Size len = 0;

    if (NULL == src || NULL == dst)
    {
        return 0;
    }

    const OCI_Size src_len = strlen(src);

    len = (src_len < count) ? src_len : count;

#ifdef OCI_CHARSET_WIDE

    /* expand backwards so that an in-place widening (src == dst) does not
       clobber bytes still to be read */

    for (OCI_Size i = len; i > 0; i--)
    {
        dst[i - 1] = (OCI_Char) (unsigned char) src[i - 1];
    }

#else

    memcpy(dst, src, len);

#endif

    dst[len] = 0;

    return len;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibStringNativeToMbcs
 * --------------------------------------------------------------------------------------------- */

OCI_Size OcilibStringNativeToMbcs
(
    const OCI_Char* src,
    char          * dst,
    OCI_Size        count
)
{
    /* Mirrors OcilibStringMbcsToNative: narrows up to 'count' OCI_Char elements
       to single bytes (values above 0xFF are truncated). 'dst' must have room
       for count + 1 bytes and is always NUL-terminated. */

    OCI_Size i = 0;

    if (NULL == src || NULL == dst)
    {
        return 0;
    }

#ifdef OCI_CHARSET_WIDE

    while (i < count && src[i])
    {
        dst[i] = (char) src[i];
        i++;
    }

#else

    {
        OCI_Size len = strlen(src);

        if (len > count)
        {
            len = count;
        }

        memcpy(dst, src, len);
        i = len;
    }

#endif

    dst[i] = 0;

    return i;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibStringCodepointToUTF8
 * --------------------------------------------------------------------------------------------- */

#ifdef OCI_CHARSET_WIDE

static OCI_Int32 OcilibStringCodepointToUTF8
(
    OCI_UInt32 code,
    char      *dst,
    OCI_Int32  dst_size
)
{
    if (code < 0x80)
    {
        if (dst_size < 1) return 0;
        dst[0] = (char) code;
        return 1;
    }

    if (code < 0x800)
    {
        if (dst_size < 2) return 0;
        dst[0] = (char) (0xC0 | (code >> 6));
        dst[1] = (char) (0x80 | (code & 0x3F));
        return 2;
    }

    if (code < 0x10000)
    {
        if (dst_size < 3) return 0;
        dst[0] = (char) (0xE0 | (code >> 12));
        dst[1] = (char) (0x80 | ((code >> 6) & 0x3F));
        dst[2] = (char) (0x80 | (code & 0x3F));
        return 3;
    }

    if (code < 0x110000)
    {
        if (dst_size < 4) return 0;
        dst[0] = (char) (0xF0 | (code >> 18));
        dst[1] = (char) (0x80 | ((code >> 12) & 0x3F));
        dst[2] = (char) (0x80 | ((code >> 6) & 0x3F));
        dst[3] = (char) (0x80 | (code & 0x3F));
        return 4;
    }

    return 0;
}

#endif

/* --------------------------------------------------------------------------------------------- *
 * OcilibStringUTF8ToNative
 * --------------------------------------------------------------------------------------------- */

OCI_Size OcilibStringUTF8ToNative
(
    const char* src,
    OCI_Size    src_len,
    OCI_Char  * dst,
    OCI_Size    dst_cap
)
{
    /* Decodes src_len bytes of UTF-8 input into 'dst' (capacity dst_cap
       elements including the NUL). Returns the number of OCI_Char elements
       produced or required; pass dst == NULL for a sizing query. */

    if (NULL == src)
    {
        return 0;
    }

#ifndef OCI_CHARSET_WIDE

    {
        OCI_Size len = src_len;

        if (NULL != dst && dst_cap > 0)
        {
            if (len >= dst_cap)
            {
                len = dst_cap - 1;
            }

            memcpy(dst, src, len);
            dst[len] = 0;
        }

        return src_len;
    }

#else

    OCI_Size in  = 0;
    OCI_Size out = 0;

    while (in < src_len)
    {
        const unsigned char c = (unsigned char) src[in];
        OCI_UInt32          code;
        OCI_Size            seq;

        if (c < 0x80)
        {
            code = c;
            seq  = 1;
        }
        else if ((c & 0xE0) == 0xC0 && in + 1 < src_len)
        {
            code = ((OCI_UInt32)(c & 0x1F) << 6)
                   |  (OCI_UInt32)(src[in + 1] & 0x3F);
            seq = 2;
        }
        else if ((c & 0xF0) == 0xE0 && in + 2 < src_len)
        {
            code = ((OCI_UInt32)(c & 0x0F) << 12)
                   | ((OCI_UInt32)(src[in + 1] & 0x3F) << 6)
                   |  (OCI_UInt32)(src[in + 2] & 0x3F);
            seq = 3;
        }
        else if ((c & 0xF8) == 0xF0 && in + 3 < src_len)
        {
            code = ((OCI_UInt32)(c & 0x07) << 18)
                   | ((OCI_UInt32)(src[in + 1] & 0x3F) << 12)
                   | ((OCI_UInt32)(src[in + 2] & 0x3F) << 6)
                   |  (OCI_UInt32)(src[in + 3] & 0x3F);
            seq = 4;
        }
        else
        {
            /* malformed byte: emit U+FFFD and skip one byte */

            code = 0xFFFD;
            seq  = 1;
        }

        if (code >= 0x10000)
        {
            /* surrogate pair: needs two UTF-16 units */

            if (dst && out + 1 < dst_cap)
            {
                code        -= 0x10000;
                dst[out]     = (OCI_Char) (0xD800 + (code >> 10));
                dst[out + 1] = (OCI_Char) (0xDC00 + (code & 0x3FF));
            }

            out += 2;
        }
        else
        {
            if (dst && out < dst_cap)
            {
                dst[out] = (OCI_Char) code;
            }

            out += 1;
        }

        in += seq;
    }

    if (dst && dst_cap > 0)
    {
        dst[out < dst_cap ? out : dst_cap - 1] = 0;
    }

    return out;

#endif
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibStringNativeToUTF8
 * --------------------------------------------------------------------------------------------- */

OCI_Size OcilibStringNativeToUTF8
(
    const OCI_Char* src,
    OCI_Size        src_len,
    char          * dst,
    OCI_Size        dst_cap
)
{
    /* Converts src_len OCI_Char elements (src_len == (OCI_Size)-1 for
       NUL-terminated input) to UTF-8 in 'dst' (capacity dst_cap bytes
       including the NUL). Returns bytes produced or required; pass
       dst == NULL for a sizing query. */

    if (NULL == src)
    {
        return 0;
    }

    if ((OCI_Size) -1 == src_len)
    {
        src_len = ostrlen(src);
    }

#ifndef OCI_CHARSET_WIDE

    {
        OCI_Size len = src_len;

        if (NULL != dst && dst_cap > 0)
        {
            if (len >= dst_cap)
            {
                len = dst_cap - 1;
            }

            memcpy(dst, src, len);
            dst[len] = 0;
        }

        return src_len;
    }

#else

    OCI_Size in  = 0;
    OCI_Size out = 0;

    while (in < src_len)
    {
        OCI_UInt32 code = (OCI_UInt32) src[in];

        if (code >= 0xD800 && code <= 0xDBFF && in + 1 < src_len)
        {
            const OCI_UInt32 low = (OCI_UInt32) src[in + 1];

            if (low >= 0xDC00 && low <= 0xDFFF)
            {
                code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
                in++;
            }
        }

        OCI_Int32 n = 0;

        if (dst && out < dst_cap)
        {
            n = OcilibStringCodepointToUTF8(code, dst + out, (OCI_Int32) (dst_cap - out));
        }

        if (0 == n)
        {
            /* sizing pass or output full: count worst case */

            n = (OCI_Int32)(code < 0x80 ? 1 : code < 0x800 ? 2 : code < 0x10000 ? 3 : 4);
        }

        out += (OCI_Size) n;

        in++;
    }

    if (dst && dst_cap > 0)
    {
        dst[out < dst_cap ? out : dst_cap - 1] = 0;
    }

    return out;

#endif
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibStringDBSize
 * --------------------------------------------------------------------------------------------- */

OCI_Int32 OcilibStringDBSize
(
    const OCI_Char * src
)
{
    /* Byte size of a NUL-terminated OCI_Char string passed to an OCI call
       taking a dbtext argument — OCI_Char and dbtext are the same type on
       every supported build. */

    return NULL == src ? 0 : (OCI_Int32) (ostrlen(src) * sizeof(dbtext));
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibStringGetDBMbcsString
 * --------------------------------------------------------------------------------------------- */

char* OcilibStringGetDBMbcsString
(
    OCI_Environment* env,
    const OCI_Char * src,
    OCI_Int32      * size
)
{
    /* Returns a byte string for OCI entry points that take oratext data in a
       byte-oriented encoding regardless of the environment charset (e.g.
       JZN/JSON, which exchanges UTF-8). On MBCS builds this is a borrowed
       pointer to the input; on wide builds the input is transcoded to UTF-8
       in a freshly allocated buffer that must be released with
       OcilibStringReleaseDBMbcsString(). '*size' receives the byte count. */

    char   * dst = NULL;
    OCI_Size len = 0;

    if (!src)
    {
        *size = 0;
        return dst;
    }

    if (*size == -1)
    {
        len = ostrlen(src);
    }
    else
    {
        len = (OCI_Size)(*size) / sizeof(OCI_Char);
    }

    if (env && env->charset == OCI_CHAR_WIDE)
    {
        const OCI_Size bytes = OcilibStringNativeToUTF8(src, len, NULL, 0);

        dst = (char*)OcilibMemoryAlloc(env, OCI_IPC_STRING, sizeof(char),
                                       bytes + 1, FALSE);

        if (NULL != dst)
        {
            OcilibStringNativeToUTF8(src, len, dst, bytes + 1);
        }

        *size = (OCI_Int32) bytes;
    }
    else
    {
        dst   = (char*)src;
        *size = (OCI_Int32)(len * sizeof(char));
    }

    return dst;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibStringReleaseDBMbcsString
 * --------------------------------------------------------------------------------------------- */

void OcilibStringReleaseDBMbcsString
(
    OCI_Environment* env,
    char           * str
)
{
    if (env && env->charset == OCI_CHAR_WIDE && NULL != str)
    {
        OcilibMemoryFree(env, str);
    }
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibStringDuplicateFromDBString
 * --------------------------------------------------------------------------------------------- */

OCI_Char* OcilibStringDuplicateFromDBString
(
    OCI_Environment* env,
    const dbtext   * src,
    OCI_Int32        len
)
{
    OCI_Char* dst = (OCI_Char*)OcilibMemoryAlloc(env, OCI_IPC_STRING, sizeof(OCI_Char), (OCI_Size)(len + 1), FALSE);

    if (NULL != dst)
    {
        OcilibStringCopyOracleToNative(src, dst, len);
        dst[len] = 0;
    }

    return dst;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibStringFromStringPtr
 * --------------------------------------------------------------------------------------------- */

OCI_Char* OcilibStringFromStringPtr
(
    OCI_Environment* libenv,
    OCIEnv         * envh,
    OCIString      * str,
    OCI_Char      ** buffer,
    OCI_UInt32     * buffer_size
)
{
    dbtext* tmp = NULL;

    if (NULL == buffer) return (NULL);

    tmp = (dbtext*)libenv->api->OCIStringPtr(envh, str);

    if (tmp)
    {
        const OCI_Size length = libenv->api->OCIStringSize(envh, str) / sizeof(dbtext);

        if (NULL == *buffer)
        {
            *buffer = OcilibMemoryAlloc(libenv, OCI_IPC_STRING, sizeof(OCI_Char),
                                        length + 1, FALSE);
        }
        else if ((*buffer_size) < ((length + 1) * sizeof(OCI_Char)))
        {
            *buffer = OcilibMemoryRealloc(libenv, (void*)*buffer, OCI_IPC_STRING, sizeof(OCI_Char),
                                          length + 1, FALSE);
        }

        if (NULL != *buffer)
        {
            *buffer_size = (OCI_UInt32)((length + 1) * sizeof(OCI_Char));

            OcilibStringCopyOracleToNative(tmp, *buffer, (OCI_Int32)length);
        }
    }

    return *buffer;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibStringToStringPtr
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibStringToStringPtr
(
    OCI_Environment* libenv,
    OCIEnv         * envh,
    OCIString     ** str,
    OCIError       * err,
    const OCI_Char * value
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_ENVIRONMENT, libenv
    );

    CHECK_PTR(OCI_IPC_STRING, value);

    CHECK_OCI
    (
        err,
        OCIStringAssignText,
        envh, err, (oratext*)(value), (ub4)OcilibStringDBSize(value), str
    );

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
* OcilibStringFreeStringPtr
* --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibStringFreeStringPtr
(
    OCI_Environment* libenv,
    OCIEnv         * envh,
    OCIString     ** str,
    OCIError       * err
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_ENVIRONMENT, libenv
    );

    CHECK_PTR(OCI_IPC_STRING, str);

    CHECK_OCI
    (
        err,
        OCIStringResize,
        envh, err, (ub4)0, str
    );

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibStringGetAttribute
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibStringGetAttribute
(
    OCI_Connection* con,
    void          * handle,
    OCI_UInt32      type,
    OCI_UInt32      attr,
    OCI_Char     ** str,
    OCI_UInt32    * size
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_CONNECTION, con
    );

    CHECK_PTR(OCI_IPC_CONNECTION, con);
    CHECK_PTR(OCI_IPC_STRING, str);
    CHECK_PTR(OCI_IPC_INT, size);

    dbtext  * dbstr  = NULL;
    OCI_Int32 dbsize = -1;
    OCI_Int32 len    = 0;

    CHECK_ATTRIB_GET
    (
        type, attr, handle, &dbstr, &dbsize, con->err
    );

    if (NULL != dbstr)
    {
        OCI_Boolean is_ansi = FALSE;

        /*  Oracle BUG using OCI in Unicode mode (once again...)
            Some attributes are returned as MBCS buffer even when OCI is initialized in UTF16 mode
            Some we check if the first character slot has any zero bytes set
            to detect this defect ! */

        if (IS_WIDE_ENV() && dbsize > 1)
        {
            char* ptr = (char*)dbstr;

            if (ptr[0] != 0 && ptr[1] != 0)
            {
                /* MBCS buffer returned instead of an UTF16 one ! */
                is_ansi = TRUE;
                len     = dbsize;
            }
        }

        /* if the input buffer was not MBCS while using an UTF16 environment, compute string length
         * from returned buffer size */
        if (len == 0)
        {
            len = (OCI_Int32) dbcharcount(dbsize);
        }

        OCI_UInt32 bufsize = 0;

        CHECK(OcilibStringCharsToBytes(con->env, (OCI_UInt32) len, &bufsize));

        if (OcilibStringRequestBuffer(con->env, str, size, bufsize))
        {
            if (is_ansi)
            {
                OcilibStringMbcsToNative((const char*)dbstr, *str, (OCI_Size) len);
            }
            else
            {
                OcilibStringCopyOracleToNative(dbstr, *str, (OCI_Int32) len);
            }
        }

        CHECK_NULL(*str);

        /* Ensure that the string value will be NULL terminated */

        (*str)[len] = 0;
    }

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibStringSetAttribute
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibStringSetAttribute
(
    OCI_Connection * con,
    void           * handle,
    OCI_UInt32       type,
    OCI_UInt32       attr,
    OCI_Char      ** str,
    const OCI_Char * value
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_CONNECTION, con
    );

    dbtext  * dbstr  = NULL;
    OCI_Int32 dbsize = -1;

    CHECK_PTR(OCI_IPC_CONNECTION, con);

    dbstr  = (dbtext *) (value);
    dbsize = OcilibStringDBSize(value);

    if (dbsize == -1)
    {
        dbsize = 0;
    }

    CHECK_ATTRIB_SET
    (
        type, attr, handle, dbstr, dbsize, con->err
    );

    if (NULL != str)
    {
        FREE(*str);

        if (NULL != value)
        {
            *str = OcilibStringDuplicate(con->env, value, 0);
        }
    }

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibStringGetFromType
 * --------------------------------------------------------------------------------------------- */

OCI_UInt32 OcilibStringGetFromType
(
    OCI_Connection* con,
    OCI_Column    * col,
    void          * data,
    OCI_UInt32      data_size,
    OCI_Char      * buffer,
    OCI_UInt32      buffer_size,
    OCI_Boolean     quote
)
{
    OCI_Boolean res   = TRUE;
    OCI_Boolean check = FALSE;
    OCI_UInt32  len   = 0;

    /* if buffer is not null, then buffer_size must the > 0 */

    OCI_Char* ptr = buffer;

    if (quote && NULL != data)
    {
        len = OcilibStringAddToBuffer(ptr, len, OCI_TEXT("'"), 1, FALSE);
        if (ptr)
        {
            ptr++;
            buffer_size--;
        }
    }

    switch (col->datatype)
    {
        case OCI_CDT_TEXT:
        {
            len += OcilibStringAddToBuffer(buffer, len, (OCI_Char*)data, (OCI_UInt32) dbcharcount(data_size), quote);
            break;
        }
        case OCI_CDT_BOOLEAN:
        {
            if (NULL != ptr)
            {
                if (data)
                {
                    const OCI_Char* str_value = *(OCI_Boolean*)data ? OCI_STRING_TRUE : OCI_STRING_FALSE;

                    const OCI_UInt32 str_length = (OCI_UInt32)((*(OCI_Boolean*)data) ? OCI_STRING_TRUE_SIZE : OCI_STRING_FALSE_SIZE);

                    len += (OCI_UInt32) OcilibStringAddToBuffer(buffer, len, str_value, str_length, quote);
                }
                else
                {
                    res = FALSE;
                }
            }
            else
            {
                len = OCI_STRING_FALSE_SIZE;
            }

            break;
        }
        case OCI_CDT_NUMERIC:
        {
            check = TRUE;

            if (NULL != ptr)
            {
                res = OcilibNumberToStringInternal(con->env, data, col->subtype, ptr, (OCI_Int32)buffer_size, NULL);
            }
            else
            {
                len = OCI_SIZE_TMP_CVT;
            }
            break;
        }
        case OCI_CDT_DATETIME:
        {
            check = TRUE;

            if (ptr)
            {
                OCI_Date      * date = (OCI_Date*)data;
                const OCI_Char* fmt  = date ? OcilibEnvironmentGetFormat(date->env, OCI_FMT_DATE) : NULL;

                res = date ? OcilibDateToString(date, fmt, (OCI_Int32)buffer_size, ptr) : FALSE;
            }
            else
            {
                len = OCI_SIZE_TMP_CVT;
            }
            break;
        }
        case OCI_CDT_TIMESTAMP:
        {
            check = TRUE;

            if (ptr)
            {
                OCI_Timestamp * tmsp     = (OCI_Timestamp*)data;
                const OCI_Int32 fmt_type = tmsp && tmsp->type == OCI_TIMESTAMP_TZ ? OCI_FMT_TIMESTAMP_TZ : OCI_FMT_TIMESTAMP;

                const OCI_Char* fmt = tmsp ? OcilibEnvironmentGetFormat(tmsp->env, (OCI_FormatType) fmt_type) : NULL;

                res = tmsp ? OcilibTimestampToString(tmsp, fmt, (OCI_Int32)buffer_size, ptr, 0) : FALSE;
            }
            else
            {
                len = OCI_SIZE_TMP_CVT;
            }
            break;
        }
        case OCI_CDT_INTERVAL:
        {
            check = TRUE;

            if (NULL != ptr)
            {
                OCI_Interval* itv = (OCI_Interval*)data;

                res = itv ? OcilibIntervalToString(itv, OCI_STRING_DEFAULT_PREC,
                                                   OCI_STRING_DEFAULT_PREC,
                                                   (OCI_Int32)buffer_size, ptr) : FALSE;
            }
            else
            {
                len = OCI_SIZE_TMP_CVT;
            }
            break;
        }
        case OCI_CDT_LONG:
        {
            OCI_Long* lg = (OCI_Long*)data;

            if (NULL != lg)
            {
                if (OCI_CLONG == col->subtype)
                {
                    len = OcilibStringAddToBuffer(buffer, len,
                                                  (OCI_Char*)OcilibLongGetBuffer(lg),
                                                  OcilibLongGetSize(lg), quote);
                }
                else
                {
                    /* must hex-encode the LONG payload, not the OCI_Long handle
                       itself, and must be bounded by the payload size */

                    len = OcilibStringBinaryToString((unsigned char*)OcilibLongGetBuffer(lg),
                                                     OcilibLongGetSize(lg), ptr);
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
                len = OcilibStringBinaryToString((unsigned char*)data, data_size, ptr);
            }
            break;
        }
        case OCI_CDT_LOB:
        {
            OCI_Lob* lob = (OCI_Lob*)data;

            if (NULL != lob)
            {
                if (NULL != ptr)
                {
                    if (0 == OcilibLobGetLength(lob))
                    {
                        /* empty lobs (e.g. EMPTY_CLOB() collection elements) report
                           ORA-1403 in OcilibLobGetLength() - render them as empty */

                        OcilibErrorReset(OcilibErrorGet(con->env, FALSE, FALSE));
                    }
                    else
                    {
                        unsigned char lob_buf[OCI_SIZE_LARGE_BUFFER];

                        while (res)
                        {
                            const OCI_UInt32 bytes_requested = sizeof(lob_buf) - sizeof(OCI_Char);

                            OCI_UInt32 bytes_count = bytes_requested;
                            OCI_UInt32 char_count  = (OCI_UInt32) (bytes_requested / sizeof(dbtext));

                            res = OcilibLobRead(lob, lob_buf, &char_count, &bytes_count);

                            if (!res || bytes_count == 0)
                            {
                                break;
                            }

                            if (OCI_BLOB == lob->type)
                            {
                                len += OcilibStringBinaryToString(lob_buf, bytes_count, ptr + len);
                            }
                            else
                            {
                                len += OcilibStringAddToBuffer(buffer, len, (OCI_Char*)lob_buf,
                                                               (OCI_UInt32) ocharcount(bytes_count), quote);
                            }
                        }

                        OcilibLobSeek(lob, 0, OCI_SEEK_SET);
                    }
                }
                else
                {
                    len = (OCI_UInt32)OcilibLobGetLength(lob);

                    if (0 == len)
                    {
                        OcilibErrorReset(OcilibErrorGet(con->env, FALSE, FALSE));
                    }

                    if (OCI_BLOB == lob->type)
                    {
                        /* here we have binary blob, it will be output in hexadecimal */
                        len *= 2;
                    }
                }
            }
            else
            {
                res = FALSE;
            }

            break;

        }
        case OCI_CDT_FILE:
        {
            OCI_File* file = (OCI_File*)data;

            if (NULL != file)
            {
                const OCI_Char* dir  = OcilibFileGetDirectory(file);
                const OCI_Char* name = OcilibFileGetName(file);

                len += OcilibStringAddToBuffer(buffer, len, dir, (OCI_UInt32)ostrlen(dir), TRUE);
                len += OcilibStringAddToBuffer(buffer, len, OCI_TEXT("/"), 1, TRUE);
                len += OcilibStringAddToBuffer(buffer, len, name, (OCI_UInt32)ostrlen(name), TRUE);
            }
            else
            {
                res = FALSE;
            }

            break;

        }
        case OCI_CDT_REF:
        {
            check = TRUE;

            if (NULL != ptr)
            {
                OCI_Reference* ref = (OCI_Reference*)data;
                res = ref ? OcilibReferenceToString(ref, buffer_size, ptr) : FALSE;
            }
            else
            {
                len = OCI_SIZE_TMP_CVT;
            }
            break;
        }
        case OCI_CDT_OBJECT:
        {
            OCI_Object* obj = (OCI_Object*)data;

            OCI_UInt32 real_size = buffer_size;

            quote = FALSE;
            res   = obj ? OcilibObjectToString(obj, &real_size, ptr) : FALSE;
            len   = real_size;
            break;
        }
        case OCI_CDT_VECTOR:
        {
            OCI_Vector* vect = (OCI_Vector*)data;

            OCI_UInt32 real_size = buffer_size;

            quote = FALSE;
            res   = vect ? OcilibVectorToString(vect, &real_size, ptr) : FALSE;
            len   = real_size;
            break;
        }
        case OCI_CDT_COLLECTION:
        {
            OCI_Collection* coll = (OCI_Collection*)data;

            OCI_UInt32 real_size = buffer_size;

            quote = FALSE;
            res   = coll ? OcilibCollectionToString(coll, &real_size, ptr) : FALSE;
            len   = real_size;
            break;
        }
        case OCI_CDT_CURSOR:
        {
            OCI_Statement* stmt = (OCI_Statement*)data;

            quote = TRUE;

            if (NULL != stmt)
            {
                len = OcilibStringAddToBuffer(buffer, len, stmt->sql,
                                              (OCI_UInt32)ostrlen(stmt->sql), quote);
            }
            else
            {
                res = FALSE;
            }
            break;
        }
        case OCI_CDT_JSON:
        {
            OCI_Json* json = (OCI_Json*)data;

            OCI_UInt32 real_size = (OCI_UInt32)(buffer_size / sizeof(OCI_Char));

            quote = FALSE;
            res   = json ? OcilibJsonToString(json, ptr, &real_size, 0) : FALSE;
            len   = real_size;
            break;
        }
        default:
        {
            res   = FALSE;
            quote = FALSE;
        }
    }

    if (res)
    {
        if (NULL != buffer && check && buffer_size > len)
        {
            /* the resulting string shall be computed as it was not known in advance */
            len = (OCI_UInt32)ostrlen(buffer);
        }

        if (quote && NULL != data)
        {
            len += OcilibStringAddToBuffer(buffer, len, OCI_TEXT("'"), 1, FALSE);
        }
    }
    else
    {
        len = 0;
    }

    /* make sure it is null terminated */
    if (NULL != buffer)
    {
        /* if computed length > buffer_size, something went wrong, consider this as failure */
        if (len > buffer_size)
        {
            len = 0;
        }

        buffer[len] = 0;
    }

    return len;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibStringAddToBuffer
 * --------------------------------------------------------------------------------------------- */

OCI_UInt32 OcilibStringAddToBuffer
(
    OCI_Char      * buffer,
    OCI_UInt32      offset,
    const OCI_Char* str,
    OCI_UInt32      length,
    OCI_Boolean     check_quote
)
{
    const OCI_UInt32 len_in = length;

    OCI_UInt32 len_out = 0;

    if (NULL == str)
    {
        return 0;
    }

    if (check_quote)
    {
        if (NULL != buffer)
        {
            const OCI_Char* src = str;

            OCI_Char* dst = buffer + offset;

            OCI_UInt32 src_len = len_in;

            while (NULL != src && *src && src_len)
            {
                *dst = *src;

                if (*src == OCI_TEXT('\''))
                {
                    *(++dst) = OCI_TEXT('\'');
                    len_out++;
                }

                dst++;
                src++;
                src_len--;
            }

            len_out += len_in;

            *dst = 0;
        }
        else
        {
            const OCI_Char* s = str;
            len_out = len_in;

            while (NULL != s && *s)
            {
                if (*s++ == OCI_TEXT('\''))
                {
                    len_out++;
                }
            }
        }
    }
    else
    {
        len_out = len_in;

        if (NULL != buffer)
        {
            ostrcpy(buffer + offset, str);
        }
    }

    return len_out;
}

/* --------------------------------------------------------------------------------------------- *
* OcilibStringAppendChecked
* --------------------------------------------------------------------------------------------- */

/* Appends at most 'count' characters of 'src' to 'dest' at 'offset'.
 *
 * 'limit' is the maximum number of characters that may be written to 'dest',
 * excluding the terminating NUL: 'dest' must therefore have room for
 * 'limit' + 1 elements, which is the convention used by every caller of
 * OcilibStringGetTypeName() / OcilibStringGetFullTypeName().
 *
 * The result is always NUL terminated, the write is always clamped to 'limit',
 * and the returned offset is always <= 'limit'. Used instead of ostrncpy()
 * because ostrncpy() is strncpy()/wcsncpy(), which does not terminate when the
 * source is longer than the bound.
 */

static OCI_UInt32 OcilibStringAppendChecked
(
    OCI_Char      * dest,
    OCI_UInt32      limit,
    OCI_UInt32      offset,
    const OCI_Char* src,
    OCI_Size        count
)
{
    if (NULL == dest)
    {
        return offset;
    }

    if (offset > limit)
    {
        offset = limit;
    }

    const OCI_Size avail = (OCI_Size)(limit - offset);

    if (count > avail)
    {
        count = avail;
    }

    if (NULL != src && count > 0)
    {
        memcpy(dest + offset, src, count * sizeof(OCI_Char));
        offset += (OCI_UInt32)count;
    }

    dest[offset] = 0;

    return offset;
}

/* --------------------------------------------------------------------------------------------- *
* OcilibStringGetTypeName
* --------------------------------------------------------------------------------------------- */

OCI_UInt32 OcilibStringGetTypeName
(
    const OCI_Char* source,
    OCI_Char      * dest,
    OCI_UInt32      length
)
{
    OCI_Boolean quote  = FALSE;
    OCI_UInt32  offset = 0;

    if (!IS_STRING_VALID(source) || NULL == dest)
    {
        return 0;
    }

    /* For types created WITH case sensitivity, OCI may not return quoted names... */

    if (source[0] != OCI_TEXT('"'))
    {
        const OCI_Char* str = NULL;

        for (str = source; *str; str++)
        {
            if ((*str) != (OCI_Char)otoupper(*str))
            {
                quote = TRUE;
                break;
            }
        }
    }

    /* Fill destination string, clamped to 'length' characters */

    if (quote)
    {
        offset = OcilibStringAppendChecked(dest, length, offset, OCI_TEXT("\""), 1);
    }

    offset = OcilibStringAppendChecked(dest, length, offset, source, ostrlen(source));

    if (quote)
    {
        offset = OcilibStringAppendChecked(dest, length, offset, OCI_TEXT("\""), 1);
    }

    return offset;
}

/* --------------------------------------------------------------------------------------------- *
* OcilibStringGetFullTypeName
* --------------------------------------------------------------------------------------------- */

OCI_UInt32 OcilibStringGetFullTypeName
(
    const OCI_Char* schema,
    const OCI_Char* package,
    const OCI_Char* type,
    const OCI_Char* link,
    OCI_Char      * name,
    OCI_UInt32      length
)
{
    OCI_UInt32 offset = 0;

    if (NULL == name)
    {
        return 0;
    }

    name[0] = 0;

    /* Every step is guarded on 'offset < length' so that the sub-calls never
       receive an underflowed (length - offset) as their own capacity. */

    if (IS_STRING_VALID(schema) && offset < length)
    {
        offset += OcilibStringGetTypeName(schema, name + offset, length - offset);

        if (offset)
        {
            offset = OcilibStringAppendChecked(name, length, offset, OCI_TEXT("."), 1);
        }
    }

    if (IS_STRING_VALID(package) && offset < length)
    {
        offset += OcilibStringGetTypeName(package, name + offset, length - offset);

        if (offset)
        {
            offset = OcilibStringAppendChecked(name, length, offset, OCI_TEXT("."), 1);
        }
    }

    if (IS_STRING_VALID(type) && offset < length)
    {
        offset += OcilibStringGetTypeName(type, name + offset, length - offset);
    }

    if (IS_STRING_VALID(link) && offset < length)
    {
        offset = OcilibStringAppendChecked(name, length, offset, OCI_TEXT("@"), 1);

        if (offset < length)
        {
            offset += OcilibStringGetTypeName(link, name + offset, length - offset);
        }
    }

    return offset;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibStringDuplicate
 * --------------------------------------------------------------------------------------------- */

OCI_Char* OcilibStringDuplicate
(
    OCI_Environment* env,
    const OCI_Char * src,
    OCI_UInt32       size
)
{
    if (NULL == src) return (NULL);

    if (0 == size)
    {
        size = (OCI_UInt32) ostrlen(src);
    }

    OCI_Char* dst = (OCI_Char*)OcilibMemoryAlloc
                    (
                        env,
                        OCI_IPC_STRING,
                        sizeof(OCI_Char),
                        size + 1,
                        0);

    if (NULL != dst)
    {
        memcpy(dst, src, size * sizeof(OCI_Char));
        dst[size] = 0;
    }

    return dst;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibStringSecureFree
 * --------------------------------------------------------------------------------------------- */

void OcilibStringSecureFree
(
    OCI_Environment* env,
    OCI_Char       * str
)
{
    /* scrub secret material (passwords, tokens, private keys) before
       releasing the memory: freed blocks can otherwise be reallocated and
       their content inspected while the secret is still needed nowhere */

    if (NULL != str)
    {
        /* volatile byte loop: a plain memset() before free() is a dead store
           the optimizer is allowed to elide */

        volatile unsigned char *scrub = (volatile unsigned char *) str;
        size_t                  size  = (ostrlen(str) + 1) * sizeof(OCI_Char);

        while (size-- > 0)
        {
            *scrub++ = 0;
        }

        OcilibMemoryFree(env, str);
    }
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibStringMbcsDuplicate
 * --------------------------------------------------------------------------------------------- */

char* OcilibStringMbcsDuplicate
(
    OCI_Environment* env,
    const char     * src
)
{
    if (NULL == src) return (NULL);

    char* dst = (char*)OcilibMemoryAlloc
                (
                    env,
                    OCI_IPC_STRING,
                    sizeof(char),
                    strlen(src) + 1,
                    0);

    if (NULL != dst)
    {
        strcpy(dst, src);
    }

    return dst;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibStringCaseCompare
 * --------------------------------------------------------------------------------------------- */

OCI_Int32 OcilibStringCaseCompare
(
    const OCI_Char* str1,
    const OCI_Char* str2
)
{
    if (NULL == str1 && NULL == str2)
    {
        return 0;
    }

    if (NULL == str1)
    {
        return 1;
    }

    if (NULL == str2)
    {
        return -1;
    }

    while (((*str1) != 0) && ((*str2) != 0) && (otoupper(*str1) == otoupper(*str2)))
    {
        str1++;
        str2++;
    }

    return (otoupper(*str1) - otoupper(*str2));
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibStringMbcsCaseCompare
 * --------------------------------------------------------------------------------------------- */

OCI_Int32 OcilibStringMbcsCaseCompare
(
    const char* str1,
    const char* str2
)
{
    if (NULL == str1 && NULL == str2)
    {
        return 0;
    }

    if (NULL == str1)
    {
        return 1;
    }

    if (NULL == str2)
    {
        return -1;
    }

    while (((*str1) != 0) && ((*str2) != 0) && (toupper(*str1) == toupper(*str2)))
    {
        str1++;
        str2++;
    }

    return (toupper(*str1) - toupper(*str2));
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibStringFormat
 * --------------------------------------------------------------------------------------------- */

OCI_Int32 OcilibStringFormat
(
    OCI_Char      * str,
    OCI_Int32       size,
    const OCI_Char* format,
    ...
)
{
    /* size is the number of character that can fit in str variable without including last null char
    */

    va_list args;

    va_start(args, format);

    const OCI_Int32 n = (OCI_Int32)ovsprintf(str, (OCI_Size)(size + 1), format, args);

    va_end(args);

    return n;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibStringCheckTextBuffer
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibStringCheckTextBuffer
(
    OCI_Context *ctx,
    OCI_Size     required,
    OCI_Char    *buffer,
    OCI_Size    *length
)
{
    if (NULL == buffer)
    {
        *length = required;

        return TRUE;
    }

    if (*length <= required)
    {
        if (*length > 0)
        {
            buffer[0] = 0;
        }

        *length = required;

        OcilibExceptionBufferTooSmall(ctx, (OCI_Int32) required);

        return FALSE;
    }

    return TRUE;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibStringCopyToTextBuffer
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibStringCopyToTextBuffer
(
    OCI_Context    *ctx,
    const OCI_Char *src,
    OCI_Size        src_len,
    OCI_Char       *buffer,
    OCI_Size       *length
)
{
    if (!OcilibStringCheckTextBuffer(ctx, src_len, buffer, length))
    {
        return FALSE;
    }

    if (NULL != buffer)
    {
        memcpy(buffer, src, src_len * sizeof(OCI_Char));

        buffer[src_len] = 0;

        *length = src_len;
    }

    return TRUE;
}
