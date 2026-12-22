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

#ifndef OCILIB_DEFS_H_INCLUDED
#define OCILIB_DEFS_H_INCLUDED

#include "ocilibc/defines.h"

#include "import.h"

/* ********************************************************************************************* *
                           ORACLE VERSION DETECTION
 * ********************************************************************************************* */

#ifdef OCI_IMPORT_RUNTIME

/* for runtime loading, set compile time version to the highest known OCI version */

#define OCI_VERSION_COMPILE OCI_23_7

/* set runtime version to unknown, it will be guessed from symbols loading */

#define OCI_VERSION_RUNTIME OCI_UNKNOWN

#else

  #if defined(OCI_MAJOR_VERSION)

#define OCI_VERSION_COMPILE OCI_VER_MAKE(OCI_MAJOR_VERSION, OCI_MINOR_VERSION, 0)

    #if OCI_VERSION_COMPILE == OCI_VER_MAKE(18, 0, 0)

/* Oracle headers not updated for Windows 18.3 release ! */

      #undef  OCI_VERSION_COMPILE

#define OCI_VERSION_COMPILE OCI_18_3

    #endif

  #elif defined(OCI_FNCODE_SODAOPERKEYSSET)     /* = OCI_18_3 */

#define OCI_VERSION_COMPILE OCI_18_3

  #elif defined(OCI_FNCODE_SERVERRELEASE2)      /* = OCI_18_1 */

#define OCI_VERSION_COMPILE OCI_18_1

  #elif defined(OCI_FNCODE_LOBGETCHUNKSIZE)     /* = OCI_12_2 */

#define OCI_VERSION_COMPILE OCI_12_2

  #elif defined(OCI_FNCODE_BINDBYPOS2)          /* = OCI_12_1 */

#define OCI_VERSION_COMPILE OCI_12_1

  #elif defined(OCI_FNCODE_LOBGETCONTENTTYPE)   /* = OCI_11_2 */

#define OCI_VERSION_COMPILE OCI_11_2

  #elif defined(OCI_FNCODE_LOBGETOPT)           /* = OCI_11_1 */

#define OCI_VERSION_COMPILE OCI_11_1

  #elif defined(OCI_FNCODE_DBSHUTDOWN)          /* = OCI_10_2 */

#define OCI_VERSION_COMPILE OCI_10_2

  #elif defined(OCI_FNCODE_LOBREAD2)            /* = OCI_10_1 */

#define OCI_VERSION_COMPILE OCI_10_1

  #elif defined(OCI_FNCODE_STMTPREPARE2)        /* = OCI_9_2 */

#define OCI_VERSION_COMPILE OCI_9_2

  #elif defined(OCI_FNCODE_CPOOLCREATE)         /* = OCI_9_0 */

#define OCI_VERSION_COMPILE OCI_9_0

  #elif defined(OCIThreadHandle)                /* = OCI_8_1 */

#define OCI_VERSION_COMPILE OCI_8_1

  #elif defined(OCIEnv)                         /* = OCI_8_0 */

#define OCI_VERSION_COMPILE OCI_8_0

  #else                                         /* OCI_UNKNOWN */

#define OCI_VERSION_COMPILE OCI_UNKNOWN

  #endif

#define OCI_VERSION_RUNTIME OCI_VERSION_COMPILE

#endif

/* tries to enable Oracle 10g support for lobs > 4Go */

#if defined(OCI_BIG_UINT_ENABLED) && defined(ORAXB8_DEFINED)

#define OCI_LOB2_API_ENABLED

#endif

/* ********************************************************************************************* *
                     CHARSET AND STRING TYPES DETECTION
 * ********************************************************************************************* */

/* OCI_Char is public character types for all string types
   We need to handle as well an internal oracle string type because :

   - wchar_t is not the same type on all platforms (that is such a pain !),
   - OCI, in Unicode mode, uses Fixed length UTF16 encoding (2 bytes)

   So, dbtext was added to represent internal oracle string type.

   The following checks find out the real types and size of dbtext
*/

#if  defined (OCI_CHARSET_MBCS)

typedef OCI_Char dbtext;

#else

typedef OCI_UInt16 dbtext;

#endif

/* ********************************************************************************************* *
                            CONCURRENCY AND THREADING
 * ********************************************************************************************* */


#if defined(_WIN32) || defined(_WIN64)

#  if defined(_MSC_VER)

/* C11 threads.h requires MSVC 17.8+: hard error rather than a shim */

#    if _MSC_VER < 1938
#      error "OCILIB requires MSVC 17.8+ (Visual Studio 2022) for C11 <threads.h> on Windows"
#    endif

#    include <threads.h>

#    define OCILIB_C11_THREADS 1

#  endif

/* non-MSVC Windows toolchains fall through to the feature detection below */

#endif

#if !defined(OCILIB_C11_THREADS)

#  if !defined(OCILIB_NO_C11_THREADS) && \
    defined(__has_include) && __has_include(<threads.h>)

#    include <threads.h>

#    define OCILIB_C11_THREADS 1

#  else

#    define OCILIB_POSIX_THREADS 1

#    include <pthread.h>

#  endif

#endif

/* once-init static initializer, mirroring ONCE_FLAG_INIT / PTHREAD_ONCE_INIT */

#if defined(OCILIB_C11_THREADS)
#  define OCI_ONCE_INIT ONCE_FLAG_INIT
#else
#  define OCI_ONCE_INIT PTHREAD_ONCE_INIT
#endif

/* fast-path TLS keyword in front of thread-key get(); undefined when no keyword is known */

#if !defined(OCILIB_THREAD_LOCAL) && !defined(OCILIB_NO_THREAD_LOCAL)
#  if defined(_MSC_VER)
#    define OCILIB_THREAD_LOCAL __declspec(thread)
#  elif defined(__STDC_VERSION__) && (__STDC_VERSION__ >= 201112L)
#    define OCILIB_THREAD_LOCAL _Thread_local
#  elif defined(__GNUC__) || defined(__clang__) || defined(__SUNPRO_C) || \
    defined(__IBMC__) || defined(__xlc__) || defined(__HP_cc)
#    define OCILIB_THREAD_LOCAL __thread
#  endif
#endif

/* platform threading primitives hidden behind OCILIB types */

#if defined(OCILIB_C11_THREADS)

typedef mtx_t           OCI_MutexHandle;
typedef tss_t           OCI_ThreadKeyHandle;
typedef once_flag       OCI_Once;

#else

typedef pthread_mutex_t OCI_MutexHandle;
typedef pthread_key_t   OCI_ThreadKeyHandle;
typedef pthread_once_t  OCI_Once;

#endif

/* ********************************************************************************************* *
                            INTERNAL  CONSTANTS
 * ********************************************************************************************* */

/* --------------------------------------------------------------------------------------------- *
 * Default environment mode
 * --------------------------------------------------------------------------------------------- */

#ifdef OCI_CHARSET_WIDE

#define OCI_ENV_MODE    OCI_UTF16

#else

#define OCI_ENV_MODE    OCI_DEFAULT

#endif

/* --------------------------------------------------------------------------------------------- *
 * Environment threading topology
 *
 * Computed once at environment creation. Integer typedef plus defines,
 * never a C enum. OCI_ETM_DEFAULT is 0 so zero-initialized memory reads
 * correctly.
 * --------------------------------------------------------------------------------------------- */

typedef OCI_UInt32 OCI_ThreadingMode;  /* OCI_ETM_* */

#define OCI_ETM_DEFAULT    ((OCI_ThreadingMode) 0)  /* not threaded : single thread at a time      */
#define OCI_ETM_SHARED     ((OCI_ThreadingMode) 1)  /* threaded : Oracle mutexes its handles       */
#define OCI_ETM_SERIALIZED ((OCI_ThreadingMode) 2)  /* threaded without Oracle mutexes, externally serialized */

/* --------------------------------------------------------------------------------------------- *
 * Oracle conditional features
 * --------------------------------------------------------------------------------------------- */

#define OCI_FEATURE_WIDE_USERDATA        1
#define OCI_FEATURE_TIMESTAMP            2
#define OCI_FEATURE_DIRPATH_DATE_CACHE   3
#define OCI_FEATURE_STATEMENT_CACHING    4
#define OCI_FEATURE_SCROLLABLE_CURSOR    5
#define OCI_FEATURE_DATABASE_NOTIFY      6
#define OCI_FEATURE_REMOTE_DBS_CONTROL   7
#define OCI_FEATURE_HIGH_AVAILABILITY    8
#define OCI_FEATURE_EXTENDED_PLSQLTYPES  9
#define OCI_FEATURE_MULTITHREADING      10
#define OCI_FEATURE_VECTOR              11
#define OCI_FEATURE_SODA                12
#define OCI_FEATURE_JSON                13
#define OCI_FEATURE_SECURE_NOTIFICATION 14
#define OCI_FEATURE_SHARDING            15
#define OCI_FEATURE_SPARSE_VECTOR       16
#define OCI_FEATURE_SQL_BOOLEAN         17
#define OCI_FEATURE_COLL_KEY            18
#define OCI_FEATURE_TOKEN_AUTH          19

#define OCI_FEATURE_COUNT               OCI_FEATURE_TOKEN_AUTH

/* --------------------------------------------------------------------------------------------- *
 * handle types
 * --------------------------------------------------------------------------------------------- */

#define OCI_HDLE_HANDLE                 1
#define OCI_HDLE_DESCRIPTOR             2
#define OCI_HDLE_OBJECT                 3

#define OCI_HDLE_COUNT                  OCI_HDLE_OBJECT

/* --------------------------------------------------------------------------------------------- *
 * statement status
 * --------------------------------------------------------------------------------------------- */

#define OCI_STMT_CLOSED                 1
#define OCI_STMT_PARSED                 2
#define OCI_STMT_PREPARED               4
#define OCI_STMT_DESCRIBED              8
#define OCI_STMT_EXECUTED               16

#define OCI_STMT_STATES_COUNT           5

/* --------------------------------------------------------------------------------------------- *
 * connection states
 * --------------------------------------------------------------------------------------------- */

#define OCI_CONN_ALLOCATED              1
#define OCI_CONN_ATTACHED               2
#define OCI_CONN_LOGGED                 3

/* --------------------------------------------------------------------------------------------- *
 * objects status
 * --------------------------------------------------------------------------------------------- */

#define OCI_OBJECT_ALLOCATED            1
#define OCI_OBJECT_FETCHED_CLEAN        2
#define OCI_OBJECT_FETCHED_DIRTY        3
#define OCI_OBJECT_FETCHED_INVALIDATED  4
#define OCI_OBJECT_ALLOCATED_ARRAY      5
#define OCI_OBJECT_ALLOCATED_BIND_STMT  6

/* --------------------------------------------------------------------------------------------- *
 * bind type
 * --------------------------------------------------------------------------------------------- */

#define OCI_BIND_INPUT                  1
#define OCI_BIND_OUTPUT                 2

/* --------------------------------------------------------------------------------------------- *
 * Type of schema describing
 * --------------------------------------------------------------------------------------------- */

#define OCI_DESC_RESULTSET              1
#define OCI_DESC_TABLE                  2
#define OCI_DESC_TYPE                   3
#define OCI_DESC_COLLECTION             4

/* --------------------------------------------------------------------------------------------- *
 * Direct path object status
 * --------------------------------------------------------------------------------------------- */

#define OCI_DPS_NOT_PREPARED            1
#define OCI_DPS_PREPARED                2
#define OCI_DPS_CONVERTED               3
#define OCI_DPS_TERMINATED              4

#define OCI_DPS_COUNT                   OCI_DPS_TERMINATED

/* --------------------------------------------------------------------------------------------- *
 * internal statement fetch direction
 * --------------------------------------------------------------------------------------------- */

#define OCI_SFD_NEXT                    0x02
#define OCI_SFD_FIRST                   0x04
#define OCI_SFD_LAST                    0x08

/* --------------------------------------------------------------------------------------------- *
 * internal direct path column types
 * --------------------------------------------------------------------------------------------- */

#define OCI_DDT_TEXT                    1
#define OCI_DDT_BINARY                  2
#define OCI_DDT_NUMBER                  3
#define OCI_DDT_OTHERS                  4

/* --------------------------------------------------------------------------------------------- *
 *  output buffer server line size
 * --------------------------------------------------------------------------------------------- */

#define OCI_OUPUT_LSIZE                 255
#define OCI_OUPUT_LSIZE_10G             32767

/* --------------------------------------------------------------------------------------------- *
*  Undocumented OCI SQL TYPES
* --------------------------------------------------------------------------------------------- */

#define SQLT_UNDOCUMENTED_REC           245
#define SQLT_UNDOCUMENTED_BIN_INTEGER   265

/* --------------------------------------------------------------------------------------------- *
 *  Unicode constants
 * --------------------------------------------------------------------------------------------- */

/* OCI unicode flag */

#ifndef OCI_UTF16ID

#define OCI_UTF16ID OCI_UCS2ID

#endif

#define OCI_UTF8_BYTES_PER_CHAR 4

/* text rendering sizing factors */

#define OCI_TEXT_HEXADECIMAL_FACTOR      2
#define OCI_TEXT_QUOTE_ESCAPED_FACTOR    2
#define OCI_TEXT_UTF16_UNITS_PER_CHAR    2

/* Oracle server error codes */

#define OCI_ORA_NO_DATA_FOUND            1403
#define OCI_ORA_VECTOR_DIMENSION_UNSET   51865
#define OCI_ORA_JSON_BUFFER_UNDERFLOW    40781

#define OCI_SIZE_TMP_CVT        128

#define OCI_SIZE_LIB_ERR_DETAILS  OCI_SIZE_BUFFER
#define OCI_SIZE_LIB_ERR_PREFIX   32
#define OCI_SIZE_LIB_ERR_MESSAGE  (OCI_SIZE_LIB_ERR_DETAILS + OCI_SIZE_LIB_ERR_PREFIX)

#ifdef _WINDOWS

#define OCI_CVT_CHAR                  1

#else

#define OCI_CVT_CHAR                  0

#endif

#define OCI_SQLCMD_COUNT                256

#define OCI_FMT_COUNT                   6

#define OCI_BIND_ARRAY_GROWTH_FACTOR    128

#define ROUNDUP(amount, align) \
                               \
        (((OCI_Size)(amount)+((align)-1))&~((align)-1))

#define osizeof(s) (sizeof(s) / sizeof(OCI_Char))

#define OCI_SIZE_ERR_FMT_MARKER   (osizeof(OCI_TEXT("%s")) - (OCI_Size)1)

#define ocharcount(l)  ((OCI_Int32)(l) / (OCI_Int32)sizeof(OCI_Char))
#define dbcharcount(l) ((OCI_Int32)(l) / (OCI_Int32)sizeof(dbtext))

#define OCI_ERR_AQ_LISTEN_TIMEOUT      25254
#define OCI_ERR_AQ_DEQUEUE_TIMEOUT     25228
#define OCI_ERR_SUB_BUG_OCI_UTF16      24915
#define OCI_ERR_AQ_QUEUE_NAME_INVALID  25200
#define OCI_ERR_AQ_QUEUE_NOT_EXIST     24010

#define OCI_DEFAUT_STMT_CACHE_SIZE     20

/* maximum size in bytes of token authentication material (Oracle documents a 16K limit) */

#define OCI_TOKEN_BUFFER_SIZE          16384

#define SCALE_FLOAT     (-127)

#define OCI_VARS_COUNT 2

#define OCI_VARS_TRUE_VALUE "TRUE"

#define OCI_VARS_WORKAROUND_UTF16_COLUMN_NAME  0
#define OCI_VARS_ENABLE_THREADED_V2            1

#ifndef min
#define min(a, b) (((a) < (b)) ? (a) : (b))
#endif

#ifndef max
#define max(a, b) (((a) > (b)) ? (a) : (b))
#endif

/* check OCI status */

#define OCI_FAILURE(res)                ((res) != OCI_SUCCESS)
#define OCI_SUCCESSFUL(res)             ((res) == OCI_SUCCESS)

/* indicator and nullity handlers */

#define OCI_IND(exp)                    (sb2) ((exp) ? 0 : -1)

#define OCI_NOT_USED(p)                 (p) = (p);

#define NB_ARG_VERSION                  3

/* infrastructure synchronization only in the shared threaded tier. Keyed on threading_mode:
   bootstrap entries before tier assignment never lock - sound, creation is single threaded */

#define LIB_THREADED(env)               ((env) && (OCI_ETM_SHARED == (env)->threading_mode))

#define IS_PLSQL_STMT(type)             \
                                        \
        ((OCI_CST_BEGIN   == (type)) || \
    (OCI_CST_DECLARE == (type)) ||      \
    (OCI_CST_CALL    == (type)))

#define IS_OCI_NUMBER(type, subtype) \
                                     \
        (OCI_CDT_NUMERIC == (type) && OCI_NUM_NUMBER == (subtype))

#define IS_ROWID_COL(col) \
                          \
        (OCI_CDT_TEXT == (col)->datatype && SQLT_RDD == (col)->libcode)

#define IS_OCILIB_OBJECT(type, subtype)    \
                                           \
        ((IS_OCI_NUMBER(type, subtype)) || \
    (OCI_CDT_TEXT    != (type) &&          \
    OCI_CDT_NUMERIC != (type) &&           \
    OCI_CDT_RAW     != (type) &&           \
    OCI_CDT_BOOLEAN != (type)))

#define IS_XMLTYPE(typinf)                             \
        ( NULL != (typinf) &&                          \
    NULL != (typinf)->name &&                          \
    SQLT_OPAQUE_TYPE == (typinf)->typecode &&          \
    0 == ostrcmp((typinf)->name, OCI_TEXT("XMLTYPE"))) \

#define IS_XMLTYPE_COL(col)                \
        ( NULL != (col) &&                 \
    (col)->sqlcode ==  SQLT_OPAQUE_TYPE && \
    IS_XMLTYPE((col)->typinf))

#define IS_DYNAMIC_FETCH_COLUMN(col)            \
        ( OCI_CDT_LONG    == (col)->datatype || \
    OCI_CDT_XMLTYPE == (col)->datatype )

#define OCI_MAX(a,b) ((a) > (b) ? (a) : (b))
#define SQLT_OPAQUE_TYPE 58   /*  SQL/OTS Opaque Types */

/* helpers mapping macros */

#ifdef OCI_CHARSET_MBCS

#define ostrcpy            strcpy
#define ostrncpy           strncpy
#define ostrcat            strcat
#define ostrncat           strncat
#define ostrlen            strlen
#define ostrcmp            strcmp
#define ostrtol            strtol
#define osscanf            sscanf
#define otoupper           toupper
#define oisdigit           isdigit

  #ifdef _WINDOWS
#define ovsprintf       _vsnprintf
  #else
#define ovsprintf       vsnprintf

  #endif

#else

#define ostrcpy           wcscpy
#define ostrncpy          wcsncpy
#define ostrcat           wcscat
#define ostrncat          wcsncat
#define ostrlen           wcslen
#define ostrcmp           wcscmp
#define ostrtol           wcstol
#define osscanf           swscanf
#define otoupper          towupper
#define oisdigit          iswdigit
#define ovsprintf         vswprintf

#endif

/* string size macros */

#define otextsize(s) (ostrlen(s) * sizeof(OCI_Char))

/* SODA document creation/fetch flags */

#define OCILIB_SODA_DOC_FLAGS(sdb) \
        (((sdb)->con->env->version_runtime >= OCI_23_4) ? OCI_SODA_AS_STORED : OCI_DEFAULT)

#endif    /* OCILIB_DEFS_H_INCLUDED */
