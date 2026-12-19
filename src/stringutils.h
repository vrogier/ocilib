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

#ifndef OCILIB_STRING_UTILS_H_INCLUDED
#define OCILIB_STRING_UTILS_H_INCLUDED

#include "types.h"

OCI_SYM_LOCAL OCI_UInt32 OcilibStringBinaryToString
(
    const unsigned char* binary,
    OCI_UInt32           binary_size,
    OCI_Char           * buffer
);

OCI_SYM_LOCAL OCI_Boolean OcilibStringRequestBuffer
(
    OCI_Environment *env,
    OCI_Char       **buffer,
    OCI_UInt32      *buffer_size,
    OCI_UInt32       request_size
);

/* Copies 'count' dbtext characters from an Oracle string into a native
   OCI_Char buffer and NUL-terminates it. dbtext and OCI_Char are the same
   size on every supported build (MBCS: both char; wide: Windows-only, both
   2 bytes), so this is a straight element copy - no charset conversion is
   involved (MBCS/UTF-8 transcoding happens in the dedicated functions). */

OCI_SYM_LOCAL void OcilibStringCopyOracleToNative
(
    const dbtext * src,
    OCI_Char     * dst,
    OCI_Int32      count
);

/* OcilibStringMbcsToNative / OcilibStringNativeToMbcs
 *
 * Byte-level MBCS <-> native OCI_Char conversion: on MBCS builds a bounded
 * copy, on wide builds per-element widen/narrow (session charset / ASCII
 * semantics — NOT a UTF-8 codec). 'count' bounds the number of source
 * elements read; the destination must hold count + 1 elements and is always
 * NUL-terminated. Returns the number of elements written. */

OCI_SYM_LOCAL OCI_Size OcilibStringMbcsToNative
(
    const char* src,
    OCI_Char  * dst,
    OCI_Size    count
);

OCI_SYM_LOCAL OCI_Size OcilibStringNativeToMbcs
(
    const OCI_Char* src,
    char          * dst,
    OCI_Size        count
);

/* OcilibStringUTF8ToNative / OcilibStringNativeToUTF8
 *
 * Shared UTF-8 <-> OCI_Char codec pair for OCI data streams that are byte
 * oriented whatever the environment charset (JZN/JSON). On MBCS builds
 * these are bounded copies; on (Windows) wide builds they perform real
 * UTF-8 <-> UTF-16 transcoding, including surrogate pairs.
 *
 * 'src_len' is the input length in elements (bytes for UTF-8 input, OCI_Char
 * for native input; (OCI_Size)-1 means NUL-terminated). 'dst_cap' is the
 * output capacity in elements including the terminating NUL; the result is
 * always NUL-terminated when dst_cap > 0. Both return the number of output
 * elements produced or required — pass dst == NULL for a sizing query. */

OCI_SYM_LOCAL OCI_Size OcilibStringUTF8ToNative
(
    const char* src,
    OCI_Size    src_len,
    OCI_Char  * dst,
    OCI_Size    dst_cap
);

OCI_SYM_LOCAL OCI_Size OcilibStringNativeToUTF8
(
    const OCI_Char* src,
    OCI_Size        src_len,
    char          * dst,
    OCI_Size        dst_cap
);

OCI_SYM_LOCAL OCI_Int32 OcilibStringDBSize
(
    const OCI_Char * src
);

OCI_SYM_LOCAL char* OcilibStringGetDBMbcsString
(
    OCI_Environment* env,
    const OCI_Char * src,
    OCI_Int32      * size
);

OCI_SYM_LOCAL void OcilibStringReleaseDBMbcsString
(
    OCI_Environment* env,
    char           * str
);

OCI_SYM_LOCAL OCI_Char * OcilibStringDuplicateFromDBString
(
    OCI_Environment *env,
    const dbtext    *src,
    OCI_Int32        len
);

OCI_SYM_LOCAL OCI_Boolean OcilibStringCharsToBytes
(
    OCI_Environment *env,
    OCI_UInt32       chars,
    OCI_UInt32      *bytes
);

OCI_SYM_LOCAL OCI_Char * OcilibStringFromStringPtr
(
    OCI_Environment *libenv,
    OCIEnv          *envh,
    OCIString       *str,
    OCI_Char       **buffer,
    OCI_UInt32      *buffer_size
);

OCI_SYM_LOCAL OCI_Boolean OcilibStringToStringPtr
(
    OCI_Environment *libenv,
    OCIEnv          *envh,
    OCIString      **str,
    OCIError        *err,
    const OCI_Char  *value
);

OCI_SYM_LOCAL OCI_Boolean OcilibStringFreeStringPtr
(
    OCI_Environment *libenv,
    OCIEnv          *envh,
    OCIString      **str,
    OCIError        *err
);

OCI_SYM_LOCAL OCI_UInt32 OcilibStringGetFromType
(
    OCI_Connection* con,
    OCI_Column    * col,
    void          * data,
    OCI_UInt32      data_size,
    OCI_Char      * buffer,
    OCI_UInt32      buffer_size,
    OCI_Boolean     quote
);

OCI_SYM_LOCAL OCI_UInt32 OcilibStringAddToBuffer
(
    OCI_Char      * buffer,
    OCI_UInt32      offset,
    const OCI_Char* str,
    OCI_UInt32      length,
    OCI_Boolean     check_quote
);

OCI_SYM_LOCAL OCI_UInt32 OcilibStringGetTypeName
(
    const OCI_Char* source,
    OCI_Char      * dest,
    OCI_UInt32      length
);

OCI_SYM_LOCAL OCI_UInt32 OcilibStringGetFullTypeName
(
    const OCI_Char* schema,
    const OCI_Char* package,
    const OCI_Char* type,
    const OCI_Char* link,
    OCI_Char      * name,
    OCI_UInt32      length
);

OCI_SYM_LOCAL OCI_Boolean OcilibStringGetAttribute
(
    OCI_Connection* con,
    void          * handle,
    OCI_UInt32      type,
    OCI_UInt32      attr,
    OCI_Char     ** str,
    OCI_UInt32    * size
);

OCI_SYM_LOCAL OCI_Boolean OcilibStringSetAttribute
(
    OCI_Connection * con,
    void           * handle,
    OCI_UInt32       type,
    OCI_UInt32       attr,
    OCI_Char      ** str,
    const OCI_Char * value
);

OCI_SYM_LOCAL OCI_Char * OcilibStringDuplicate
(
    OCI_Environment *env,
    const OCI_Char * src,
    OCI_UInt32       size
);

OCI_SYM_LOCAL void OcilibStringSecureFree
(
    OCI_Environment *env,
    OCI_Char       * str
);

OCI_SYM_LOCAL OCI_Char ** OcilibStringArrayDuplicate
(
    OCI_Environment  *env,
    const OCI_Char  ** src,
    OCI_UInt32         count
);

OCI_SYM_LOCAL void OcilibStringArrayFree
(
    OCI_Environment  *env,
    const OCI_Char  ** values,
    OCI_UInt32         count
);

OCI_SYM_LOCAL OCI_StringList * OcilibStringListWrap
(
    OCI_Environment *env,
    OCI_Char       ** values,
    OCI_UInt32        count
);

OCI_SYM_LOCAL OCI_UInt32 OcilibStringListGetCount
(
    OCI_StringList *list
);

OCI_SYM_LOCAL const OCI_Char * OcilibStringListGetItem
(
    OCI_StringList *list,
    OCI_UInt32      index
);

OCI_SYM_LOCAL OCI_Boolean OcilibStringListFree
(
    OCI_StringList *list
);


OCI_SYM_LOCAL char * OcilibStringMbcsDuplicate
(
    OCI_Environment *env,
    const char     * src
);

OCI_SYM_LOCAL OCI_Int32 OcilibStringCaseCompare
(
    const OCI_Char* str1,
    const OCI_Char* str2
);

OCI_SYM_LOCAL OCI_Int32 OcilibStringMbcsCaseCompare
(
    const char* str1,
    const char* str2
);

OCI_SYM_LOCAL OCI_Int32 OcilibStringFormat
(
    OCI_Char       * str,
    OCI_Int32        size,
    const OCI_Char * format,
    ...
) OCI_ATTR_FORMAT(3, 4);

/* Unified *ToText output buffer convention:
 * - buffer == NULL : size query, *length receives the required length (NUL excluded)
 * - buffer != NULL : *length is the buffer capacity in characters (NUL included);
 *                    on success it receives the number of characters written (NUL excluded),
 *                    when too small it receives the required length and
 *                    OCI_ERR_BUFFER_TOO_SMALL is raised */

OCI_SYM_LOCAL OCI_Boolean OcilibStringCheckTextBuffer
(
    OCI_Context *ctx,
    OCI_Size     required,
    OCI_Char    *buffer,
    OCI_Size    *length
);

OCI_SYM_LOCAL OCI_Boolean OcilibStringCopyToTextBuffer
(
    OCI_Context    *ctx,
    const OCI_Char *src,
    OCI_Size        src_len,
    OCI_Char       *buffer,
    OCI_Size       *length
);

#endif /* OCILIB_STRING_UTILS_H_INCLUDED */
