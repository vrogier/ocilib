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

#include "column.h"

#include "connection.h"
#include "macros.h"
#include "memory.h"
#include "object.h"
#include "stringutils.h"
#include "typeinfo.h"

/* --------------------------------------------------------------------------------------------- *
* OcilibColumnGetVectorFormatString
* --------------------------------------------------------------------------------------------- */

const OCI_Char* OcilibColumnGetVectorFormatString
(
    OCI_VectorFormat format
)
{
    switch (format)
    {
        case OCI_VEC_FLEX:
            return OCI_TEXT("*");
        case OCI_VEC_FLOAT16:
            return OCI_TEXT("FLOAT16");
        case OCI_VEC_FLOAT32:
            return OCI_TEXT("FLOAT32");
        case OCI_VEC_FLOAT64:
            return OCI_TEXT("FLOAT64");
        case OCI_VEC_INT8:
            return OCI_TEXT("INT8");
        case OCI_VEC_BINARY:
            return OCI_TEXT("BINARY");
    }

    return OCI_TEXT("?");

}

/* --------------------------------------------------------------------------------------------- *
* OcilibColumnGetAttributeInfo
* --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibColumnGetAttributeInfo
(
    OCI_Column *col,
    OCI_UInt32  count,
    OCI_UInt32  index,
    OCI_Size   *p_size,
    OCI_Size   *p_align
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_COLUMN, col
    );

    CHECK_PTR(OCI_IPC_COLUMN, col);

    if (index >= count)
    {
        *p_size = 0;
        JUMP_EXIT_NO_CLEANUP();
    }

    switch (col->datatype)
    {
        case OCI_CDT_BOOLEAN:
        {
            *p_size = sizeof(OCI_Boolean);
            break;
        }
        case OCI_CDT_NUMERIC:
        {
            const OCI_SubType type = col->subtype;

            if (type & OCI_NUM_INT16)
            {
                *p_size = sizeof(OCI_Int16);
            }
            else if (type & OCI_NUM_INT32)
            {
                *p_size = sizeof(OCI_Int32);
            }
            else if (type & OCI_NUM_UINT64)
            {
                *p_size = sizeof(OCI_Int64);
            }
            else if (type & OCI_NUM_DOUBLE)
            {
                *p_size = sizeof(OCI_Double);
            }
            else if (type & OCI_NUM_FLOAT)
            {
                *p_size = sizeof(OCI_Float);
            }
            else
            {
                /* default mapping to OCI_Int64 */

                *p_size = sizeof(OCI_Int64);
            }

            *p_align = *p_size;
            break;
        }
        case OCI_CDT_OBJECT:
        {
            OcilibObjectGetUserStructSize(col->typinf, p_size, p_align);
            break;
        }
        default:
        {
            *p_size  = sizeof(void *);
            *p_align = *p_size;
            break;
        }
    }

    SET_SUCCESS();

    EXIT_FUNC();
}

#if OCI_VERSION_COMPILE >= OCI_12_1

/* --------------------------------------------------------------------------------------------- *
 * OcilibColumnGetAttrPackageName
 * --------------------------------------------------------------------------------------------- */

/* When describing the attributes of a type, OCI_ATTR_PACKAGE_NAME is not supported by the
   attribute parameter handle and raises ORA-24328. Moreover a PL/SQL index by table attribute
   and a schema level object attribute are both reported as SQLT_NTY with no package information,
   so they cannot be told apart on the attribute parameter itself.

   Describing the type descriptor the attribute refers to gives the authoritative qualification :
   package level types (PL/SQL records and index by tables) yield a package name while schema
   level types yield none, in which case package_name is left empty.

   This is a best effort lookup : it never throws, any failure simply returns FALSE */

static OCI_Boolean OcilibColumnGetAttrPackageName
(
    OCI_Connection *con,
    void           *param,
    OCI_Char       *package_name
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_CONNECTION, con
    );

    OCIDescribe *dschp     = NULL;
    OCIRef      *tdo_ref   = NULL;
    OCIType     *tdo       = NULL;
    OCIParam    *tdo_param = NULL;
    dbtext      *dbstr     = NULL;
    OCI_Int32    dbsize    = 0;
    sword        ret       = OCI_ERROR;

    CHECK_PTR(OCI_IPC_CONNECTION, con);
    CHECK_PTR(OCI_IPC_VOID,       param);
    CHECK_PTR(OCI_IPC_STRING,     package_name);

    OCI_CALL
    (
        ret, OCIAttrGet,
        (void*) param, (ub4) OCI_DTYPE_PARAM, (void*) &tdo_ref,
        (ub4*) NULL, (ub4) OCI_ATTR_REF_TDO, con->err
    );

    CHECK(OCI_SUCCESSFUL(ret) && NULL != tdo_ref);

    OCI_CALL
    (
        ret, OCITypeByRef,
        con->env->handle, con->err, tdo_ref,
        OCI_DURATION_SESSION, OCI_TYPEGET_ALL, &tdo
    );

    CHECK(OCI_SUCCESSFUL(ret) && NULL != tdo);

    CHECK(OcilibMemoryAllocHandle(con->env, con->env->handle,
                                  (dvoid**) (void*) &dschp, OCI_HTYPE_DESCRIBE));

    OCI_CALL
    (
        ret, OCIDescribeAny,
        con->handle, con->err, tdo,
        (ub4) 0, OCI_OTYPE_PTR,
        OCI_DEFAULT, OCI_PTYPE_UNK, dschp
    );

    CHECK(OCI_SUCCESSFUL(ret));

    OCI_CALL
    (
        ret, OCIAttrGet,
        (void*) dschp, (ub4) OCI_HTYPE_DESCRIBE, (void*) &tdo_param,
        (ub4*) NULL, (ub4) OCI_ATTR_PARAM, con->err
    );

    CHECK(OCI_SUCCESSFUL(ret) && NULL != tdo_param);

    OCI_CALL
    (
        ret, OCIAttrGet,
        (void*) tdo_param, (ub4) OCI_DTYPE_PARAM, (void*) &dbstr,
        (ub4*) &dbsize, (ub4) OCI_ATTR_PACKAGE_NAME, con->err
    );

    CHECK(OCI_SUCCESSFUL(ret) && NULL != dbstr && dbsize > 0);

    OcilibStringCopyOracleToNative(dbstr, package_name, dbcharcount(dbsize));

    SET_SUCCESS();

    CLEANUP_AND_EXIT_FUNC
    (
        if (NULL != dschp)
        {
            OcilibMemoryFreeHandle(con->env, dschp, OCI_HTYPE_DESCRIBE);
        }
    );
}

#endif

/* --------------------------------------------------------------------------------------------- *
 * OcilibColumnRetrieveInfo
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibColumnRetrieveInfo
(
    OCI_Column     *col,
    OCI_Connection *con,
    OCI_Statement  *stmt,
    void           *handle,
    OCI_Int32       index,
    OCI_Int32       ptype
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ (stmt ? OCI_IPC_STATEMENT : OCI_IPC_CONNECTION), (stmt ? (void*) stmt : (void*) con)
    );

    void *param = NULL;

    CHECK_PTR(OCI_IPC_COLUMN, col);

    col->con   = con;
    col->env   = con->env;
    col->htype = OCI_IPC_COLUMN;

    /* get descriptor */

    if (OCI_DESC_COLLECTION == ptype)
    {
        CHECK_ATTRIB_GET
        (
            OCI_DTYPE_PARAM, OCI_ATTR_COLLECTION_ELEMENT,
            handle, &param, NULL,
            con->err
        );
    }
    else
    {
        const ub4 htype = (OCI_DESC_RESULTSET == ptype) ? OCI_HTYPE_STMT : OCI_DTYPE_PARAM;

        CHECK_OCI
        (
            con->err,
            OCIParamGet,
            (dvoid *) handle, htype,  con->err,
            (void**) &param, (ub4) index
        );
    }

    /* sql code */
    CHECK_ATTRIB_GET
    (
        OCI_DTYPE_PARAM, OCI_ATTR_DATA_TYPE,
        param, &col->sqlcode, NULL,
        con->err
    );

    /* when the column is a record from a PL/SQL table, OCI returns an undocumented SQLT code */

#if OCI_VERSION_COMPILE >= OCI_12_1

    if (SQLT_UNDOCUMENTED_REC == col->sqlcode)
    {
        col->sqlcode = SQLT_REC;
    }

#endif

    /* size */

    CHECK_ATTRIB_GET
    (
        OCI_DTYPE_PARAM, OCI_ATTR_DATA_SIZE,
        param, &col->size, NULL,
        con->err
    );

    /* scale */

    CHECK_ATTRIB_GET
    (
        OCI_DTYPE_PARAM, OCI_ATTR_SCALE,
        param, &col->scale, NULL,
        con->err
    );

    /* precision */

    if (OCI_DESC_RESULTSET == ptype)
    {
        sb2 prec = 0;

        CHECK_ATTRIB_GET
        (
            OCI_DTYPE_PARAM, OCI_ATTR_PRECISION,
            param, &prec, NULL,
            con->err
        );

        col->prec = (sb2) prec;
    }
    else
    {
        ub1 prec = 0;

        CHECK_ATTRIB_GET
        (
            OCI_DTYPE_PARAM, OCI_ATTR_PRECISION,
            param, &prec, NULL,
            con->err
        );

        col->prec = (sb2) prec;
    }

    /* charset form */

    CHECK_ATTRIB_GET
    (
        OCI_DTYPE_PARAM, OCI_ATTR_CHARSET_FORM,
        param, &col->csfrm, NULL,
        con->err
    );

    /* type of column length for string based column */

#if OCI_VERSION_COMPILE >= OCI_9_2

    if (OcilibConnectionIsVersionSupported(con, OCI_9_2))
    {
        CHECK_ATTRIB_GET
        (
            OCI_DTYPE_PARAM, OCI_ATTR_CHAR_USED,
            param, &col->charused, NULL,
            con->err
        );
    }

    /* char size */

    if (col->charused)
    {
        CHECK_ATTRIB_GET
        (
            OCI_DTYPE_PARAM, OCI_ATTR_CHAR_SIZE,
            param, &col->charsize, NULL,
            con->err
        );
    }

#endif

    if (OcilibConnectionIsVersionSupported(con, OCI_9_0))
    {
        /* fractional time precision for timestamps */

        if ( SQLT_TIMESTAMP     == col->sqlcode ||
             SQLT_TIMESTAMP_TZ  == col->sqlcode ||
             SQLT_TIMESTAMP_LTZ == col->sqlcode )
        {
            CHECK_ATTRIB_GET
            (
                OCI_DTYPE_PARAM, OCI_ATTR_FSPRECISION,
                param, &col->prec, NULL,
                con->err
            );
        }

        /* leading and fractional precision for interval */

        if (SQLT_INTERVAL_DS == col->sqlcode  || SQLT_INTERVAL_YM == col->sqlcode)
        {
            CHECK_ATTRIB_GET
            (
                OCI_DTYPE_PARAM, OCI_ATTR_LFPRECISION,
                param, &col->prec, NULL,
                con->err
            );

            CHECK_ATTRIB_GET
            (
                OCI_DTYPE_PARAM, OCI_ATTR_FSPRECISION,
                param, &col->prec2, NULL,
                con->err
            );
        }
    }

#if OCI_VERSION_COMPILE >= OCI_12_2

    if (OcilibConnectionIsVersionSupported(con, OCI_12_2))
    {
        if (OCI_DESC_RESULTSET == ptype)
        {
            CHECK_ATTRIB_GET
            (
                OCI_DTYPE_PARAM, OCI_ATTR_COLLATION_ID,
                param, &col->collation_id, NULL,
                con->err
            );
        }
    }

#endif

#if OCI_VERSION_COMPILE >= OCI_12_1

    if (OcilibConnectionIsVersionSupported(con, OCI_12_1))
    {
        if (ptype < OCI_DESC_TYPE)
        {
            ub8 value = 0;

            CHECK_ATTRIB_GET
            (
                OCI_DTYPE_PARAM, OCI_ATTR_COL_PROPERTIES,
                param, &value, NULL,
                con->err
            );

            if (value & OCI_ATTR_COL_PROPERTY_IS_IDENTITY)
            {
                col->props |=  OCI_CPF_IS_IDENTITY;
            }

            if (value & OCI_ATTR_COL_PROPERTY_IS_GEN_ALWAYS)
            {
                col->props |=  OCI_CPF_IS_GEN_ALWAYS;
            }

            if (value & OCI_ATTR_COL_PROPERTY_IS_GEN_BY_DEF_ON_NULL)
            {
                col->props |=  OCI_CPF_IS_GEN_BY_DEFAULT_ON_NULL;
            }

  #if OCI_VERSION_COMPILE >= OCI_18_1

            if (value & OCI_ATTR_COL_PROPERTY_IS_LPART)
            {
                col->props |= OCI_CPF_IS_LPART;
            }

            if (value & OCI_ATTR_COL_PROPERTY_IS_CONID)
            {
                col->props |= OCI_CPF_IS_CONID;
            }

  #endif
        }
    }

#endif

#if OCI_VERSION_COMPILE >= OCI_23_4

    if (OcilibConnectionIsVersionSupported(con, OCI_23_4))
    {
        if (ptype < OCI_DESC_TYPE)
        {
            ub4 vec_dim = 0;
            ub1 vec_fmt = 0;

            CHECK_ATTRIB_GET
            (
                OCI_DTYPE_PARAM, OCI_ATTR_VECTOR_DATA_FORMAT,
                param, &vec_fmt, NULL,
                con->err
            );

            col->subtype = vec_fmt;

            CHECK_ATTRIB_GET
            (
                OCI_DTYPE_PARAM, OCI_ATTR_VECTOR_DIMENSION,
                param, &vec_dim, NULL,
                con->err
            );

            col->dimension = vec_dim;

            CHECK_ATTRIB_GET
            (
                OCI_DTYPE_PARAM, OCI_ATTR_HAS_JSON_SCHEMA,
                param, &col->json_schema, NULL,
                con->err
            );

            if (SQLT_VEC == col->sqlcode)
            {
                CHECK_ATTRIB_GET
                (
                    OCI_DTYPE_PARAM, OCI_ATTR_VECTOR_PROPERTY,
                    param, &col->vec_props, NULL,
                    con->err
                );
            }
        }
    }

#endif

    /* check nullable only for table based column */

    if (ptype < OCI_DESC_TYPE)
    {
        CHECK_ATTRIB_GET
        (
            OCI_DTYPE_PARAM, OCI_ATTR_IS_NULL,
            param, &col->nullable, NULL,
            con->err
        );
    }
    else
    {
        col->nullable = TRUE;
    }

    /* name */

#if defined(OCI_CHARSET_WIDE)

    /* Ugly workaround for Oracle Bug 9838993 */

    if ((OCI_DESC_RESULTSET == ptype) && (con->env->env_vars[OCI_VARS_WORKAROUND_UTF16_COLUMN_NAME]))
    {
        OCIParamStruct *param_struct = (OCIParamStruct*) param;

        if (param_struct && param_struct->column_info && param_struct->column_info->name &&
            (param_struct->column_info->attributes[1] != 0))
        {
            const OCI_Size char_count = param_struct->column_info->attributes[1];

            ALLOC_DATA(OCI_IPC_STRING, col->name, char_count + 1);

            OcilibStringMbcsToNative(param_struct->column_info->name, col->name, char_count);
        }
        else
        {
            CHECK(FALSE);
        }
    }
    else

#endif

    {
        OCI_Int32 dbsize   = 0;
        dbtext   *dbstr    = NULL;
        const ub4 attrname = (OCI_DESC_COLLECTION == ptype) ? OCI_ATTR_TYPE_NAME : OCI_ATTR_NAME;

        CHECK_ATTRIB_GET
        (
            OCI_DTYPE_PARAM, attrname,
            param, &dbstr, &dbsize,
            con->err
        );

        if (dbstr)
        {
            col->name = OcilibStringDuplicateFromDBString(con->env, dbstr, dbcharcount(dbsize));

            CHECK_NULL(col->name);
        }
    }

    /* user type descriptor */

    if (
        SQLT_NTY == col->sqlcode ||
        SQLT_REF == col->sqlcode
#if OCI_VERSION_COMPILE >= OCI_12_1
        || SQLT_REC == col->sqlcode
        || SQLT_TAB == col->sqlcode
#endif
        )
    {
        dbtext   *dbstr_name     = NULL;
        dbtext   *dbstr_schema   = NULL;
        dbtext   *dbstr_package  = NULL;
        OCI_Int32 dbsize_name    = 0;
        OCI_Int32 dbsize_schema  = 0;
        OCI_Int32 dbsize_package = 0;

        OCI_Char schema_name[OCI_SIZE_OBJ_NAME + 1]     = OCI_TEXT("");
        OCI_Char package_name[OCI_SIZE_OBJ_NAME + 1]    = OCI_TEXT("");
        OCI_Char type_name[OCI_SIZE_OBJ_NAME + 1]       = OCI_TEXT("");
        OCI_Char full_name[(OCI_SIZE_OBJ_NAME * 3) + 3] = OCI_TEXT("");

        CHECK_ATTRIB_GET
        (
            OCI_DTYPE_PARAM, OCI_ATTR_TYPE_NAME,
            param, &dbstr_name, &dbsize_name,
            con->err
        );
        CHECK_ATTRIB_GET
        (
            OCI_DTYPE_PARAM, OCI_ATTR_SCHEMA_NAME,
            param, &dbstr_schema, &dbsize_schema,
            con->err
        );

#if OCI_VERSION_COMPILE >= OCI_12_1

        if (OCI_DESC_RESULTSET == ptype)
        {
            /* for PL/SQL types returned by implicit resultsets, the package name is carried
               by the statement handle */

            if (SQLT_REC == col->sqlcode || SQLT_TAB == col->sqlcode)
            {
                CHECK_ATTRIB_GET
                (
                    OCI_DTYPE_PARAM, OCI_ATTR_PACKAGE_NAME,
                    handle, &dbstr_package, &dbsize_package,
                    con->err
                );
            }
        }
        else
        {
            /* see OcilibColumnGetAttrPackageName() : describing a type attribute can not get
               the package name from the attribute parameter handle */

            OcilibColumnGetAttrPackageName(con, param, package_name);
        }

#endif

        /* Retrieve correct schema name */

        if (NULL != dbstr_schema && (dbsize_schema > 0))
        {
            OcilibStringCopyOracleToNative(dbstr_schema, schema_name, dbcharcount(dbsize_schema));

            if (0 == OcilibStringCaseCompare(schema_name, OCI_TEXT("PUBLIC")))
            {
                schema_name[0] = 0;
            }
        }

        /* Retrieve correct type name */

        if (NULL != dbstr_package && (dbsize_package > 0))
        {
            OcilibStringCopyOracleToNative(dbstr_package, package_name, dbcharcount(dbsize_package));
        }

        /* Retrieve correct type name */

        if (NULL != dbstr_name && (dbsize_name > 0))
        {
            OcilibStringCopyOracleToNative(dbstr_name, type_name, dbcharcount(dbsize_name));
        }

        /* Format full type name respecting case sensitivity if needed in order to not fail type
         * info retrieval.*/

        OcilibStringGetFullTypeName(schema_name, package_name, type_name, NULL, full_name,
                                    (sizeof(full_name) / sizeof(OCI_Char)) - 1);

        col->typinf = OcilibTypeInfoGet(con, full_name, OCI_TIF_TYPE);
        CHECK_NULL(col->typinf);
    }

    /* Check if the column is XMLTYPE */

    if (IS_XMLTYPE(col->typinf))
    {
        col->sqlcode = SQLT_OPAQUE_TYPE;
        col->size    = sizeof(OCI_XmlType*);
    }

    SET_SUCCESS();

    CLEANUP_AND_EXIT_FUNC
    (
        if (NULL != param)
        {
            sword ret;

            OCI_CALL(ret, OCIDescriptorFree, param, OCI_DTYPE_PARAM);
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibColumnMapInfo
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibColumnMapInfo
(
    OCI_Column    *col,
    OCI_Connection*con,
    OCI_Statement *stmt
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ (stmt ? OCI_IPC_STATEMENT : OCI_IPC_CONNECTION), (stmt ? (void*)stmt : (void*)con)
    );

    CHECK_PTR(OCI_IPC_COLUMN, col);
    CHECK_PTR(OCI_IPC_COLUMN, con);

    const ub2 char_size = (ub2)(con->env->nls_utf8? OCI_UTF8_BYTES_PER_CHAR : sizeof(OCI_Char));

    col->con = con;

    /* map Oracle SQL code to OCILIB types and setup of internal buffer size */

    col->libcode = col->sqlcode;

    switch (col->libcode)
    {
        case SQLT_INT:
        case SQLT_UNDOCUMENTED_BIN_INTEGER:
#if OCI_VERSION_COMPILE >= OCI_12_1
        case OCI_TYPECODE_PLS_INTEGER:
#endif
        {
            col->datatype = OCI_CDT_NUMERIC;
            col->libcode  = SQLT_INT;

            /* set buffer size only if it's not a "returning into" placeholder */

            if (0 == col->bufsize)
            {
                col->subtype = OCI_NUM_INT32;
                col->bufsize = sizeof(OCI_Int32);
            }

            if (0 == col->size)
            {
                col->size = (ub2) col->bufsize;
            }
            break;
        }
        case SQLT_UIN:
        {
            col->datatype = OCI_CDT_NUMERIC;

            /* set buffer size only if it's not a "returning into" placeholder */

            if (0 == col->bufsize)
            {
                col->subtype = OCI_NUM_UINT32;
                col->bufsize = sizeof(OCI_UInt32);
            }

            if (0 == col->size)
            {
                col->size = (ub2) col->bufsize;
            }
            break;
        }
        case SQLT_FLT:
        case SQLT_VNU:
        case SQLT_PDN:
        case SQLT_NUM:
        {
            col->datatype = OCI_CDT_NUMERIC;
            col->subtype  = OCI_NUM_NUMBER;
            col->libcode  = SQLT_VNU;
            col->bufsize  = sizeof(OCINumber);

            if (0 == col->size)
            {
                col->size = (ub2) col->bufsize;
            }
            break;
        }

#if OCI_VERSION_COMPILE >= OCI_12_1

        case SQLT_BOL:

        {
            col->datatype = OCI_CDT_BOOLEAN;
            col->subtype  = 0;
            col->libcode  = SQLT_BOL;
            col->bufsize  = sizeof(OCI_Boolean);

            if (0 == col->size)
            {
                col->size = (ub2) col->bufsize;
            }
            break;
        }

#endif

#if OCI_VERSION_COMPILE >= OCI_10_1

        case SQLT_BFLOAT:
        case SQLT_IBFLOAT:
        {
            col->datatype = OCI_CDT_NUMERIC;
            col->subtype  = OCI_NUM_FLOAT;
            col->libcode  = SQLT_BFLOAT;
            col->bufsize  = sizeof(OCI_Float);

            if (0 == col->size)
            {
                col->size = (ub2) col->bufsize;
            }
            break;
        }

#endif

#if OCI_VERSION_COMPILE >= OCI_10_1

        case SQLT_BDOUBLE:
        case SQLT_IBDOUBLE:
        {
            col->datatype = OCI_CDT_NUMERIC;
            col->subtype  = OCI_NUM_DOUBLE;
            col->libcode  = SQLT_BDOUBLE;
            col->bufsize  = sizeof(OCI_Double);

            if (0 == col->size)
            {
                col->size = (ub2) col->bufsize;
            }
            break;
        }

#endif

        case SQLT_DAT:
        case SQLT_ODT:
        {
            col->datatype = OCI_CDT_DATETIME;

            /* We map to SQLT_ODT only it the column is not part of a
               "returning into" clause (workaround for Oracle
               known bug #3269146
            */

            if (0 == col->bufsize)
            {
                col->libcode = SQLT_ODT;
                col->bufsize = sizeof(OCIDate);
            }
            break;
        }
        case SQLT_CUR:
        case SQLT_RSET:
        {
            col->datatype   = OCI_CDT_CURSOR;
            col->bufsize    = sizeof(OCIStmt *);
            col->handletype = OCI_HTYPE_STMT;
            break;
        }
        case SQLT_RID:
        case SQLT_RDD:
        {
            col->libcode    = SQLT_RDD;
            col->datatype   = OCI_CDT_TEXT;
            col->bufsize    = (ub4)sizeof(OCIRowid*);
            col->handletype = OCI_DTYPE_ROWID;
            break;
        }
        case SQLT_BIN:
        {
            /* adding one extra character space for string conversion */

            col->datatype = OCI_CDT_RAW;
            col->bufsize  = (ub4) (col->size + (ub2) sizeof(OCI_Char));
            break;
        }
        case SQLT_BLOB:
        {
            col->datatype   = OCI_CDT_LOB;
            col->subtype    = OCI_BLOB;
            col->handletype = OCI_DTYPE_LOB;
            col->bufsize    = (ub4) sizeof(OCILobLocator *);
            break;
        }
        case SQLT_CLOB:
        {
            col->datatype   = OCI_CDT_LOB;
            col->handletype = OCI_DTYPE_LOB;
            col->bufsize    = (ub4) sizeof(OCILobLocator *);

            if (SQLCS_NCHAR == col->csfrm)
            {
                col->subtype = OCI_NCLOB;
            }
            else
            {
                col->subtype = OCI_CLOB;
            }
            break;
        }
        case SQLT_BFILE:
        {
            col->datatype   = OCI_CDT_FILE;
            col->subtype    = OCI_BFILE;
            col->handletype = OCI_DTYPE_LOB;
            col->bufsize    = (ub4) sizeof(OCILobLocator *);
            break;
        }
        case SQLT_CFILE:
        {
            col->datatype   = OCI_CDT_FILE;
            col->subtype    = OCI_CFILE;
            col->bufsize    = (ub4) sizeof(OCILobLocator *);
            col->handletype = OCI_DTYPE_LOB;
            break;
        }
        case SQLT_LNG:
        case SQLT_LVC:
        case SQLT_LBI:
        case SQLT_LVB:
        case SQLT_VBI:
        {
            if ((SQLT_LNG ==col->libcode || SQLT_LVC == col->libcode) &&
                (stmt && OCI_LONG_IMPLICIT == stmt->long_mode))
            {
                col->datatype = OCI_CDT_TEXT;
                col->subtype  = OCI_CLONG;
                col->bufsize  = (OCI_SIZE_PIECE_DYNAMIC_FETCH+1) * char_size;

            }
            else
            {
                col->datatype = OCI_CDT_LONG;
                col->bufsize  = INT_MAX;

                if (SQLT_LBI == col->libcode ||
                    SQLT_LVB == col->libcode ||
                    SQLT_VBI == col->libcode )
                {
                    col->subtype = OCI_BLONG;
                }
                else
                {
                    col->subtype = OCI_CLONG;
                }
            }
            break;
        }

#if OCI_VERSION_COMPILE >= OCI_9_0

        case SQLT_TIMESTAMP:
        {
            col->datatype   = OCI_CDT_TIMESTAMP;
            col->subtype    = OCI_TIMESTAMP;
            col->handletype = OCI_DTYPE_TIMESTAMP;
            col->bufsize    = (ub4) sizeof(OCIDateTime *);
            break;
        }
        case SQLT_TIMESTAMP_TZ:
        {
            col->datatype   = OCI_CDT_TIMESTAMP;
            col->subtype    = OCI_TIMESTAMP_TZ;
            col->handletype = OCI_DTYPE_TIMESTAMP_TZ;
            col->bufsize    = (ub4) sizeof(OCIDateTime *);
            break;
        }
        case SQLT_TIMESTAMP_LTZ:
        {
            col->datatype   = OCI_CDT_TIMESTAMP;
            col->subtype    = OCI_TIMESTAMP_LTZ;
            col->handletype = OCI_DTYPE_TIMESTAMP_LTZ;
            col->bufsize    = (ub4) sizeof(OCIDateTime *);
            break;
        }
        case SQLT_INTERVAL_YM:
        {
            col->datatype   = OCI_CDT_INTERVAL;
            col->subtype    = OCI_INTERVAL_YM;
            col->handletype = OCI_DTYPE_INTERVAL_YM;
            col->bufsize    = (ub4) sizeof(OCIInterval *);
            break;
        }
        case SQLT_INTERVAL_DS:
        {
            col->datatype   = OCI_CDT_INTERVAL;
            col->subtype    = OCI_INTERVAL_DS;
            col->handletype = OCI_DTYPE_INTERVAL_DS;
            col->bufsize    = (ub4) sizeof(OCIInterval *);
            break;
        }

#endif

#if OCI_VERSION_COMPILE >= OCI_9_0

        case SQLT_PNTY:

#endif

        case SQLT_NTY:
        {
            col->libcode  = SQLT_NTY;
            col->bufsize  = (ub4) sizeof(void *);
            col->datatype = (SQLT_NCO == col->typinf->typecode) ? OCI_CDT_COLLECTION : OCI_CDT_OBJECT;
            break;
        }

        case SQLT_JSON:
        {
            col->libcode    = SQLT_JSON;
            col->datatype   = OCI_CDT_JSON;
            col->handletype = OCI_DTYPE_JSON;
            col->bufsize    = (ub4) sizeof(OCIJson *);
            break;
        }

        case SQLT_REF:
        {
            col->libcode  = SQLT_REF;
            col->bufsize  = (ub4) sizeof(OCIRef *);
            col->datatype = OCI_CDT_REF;
            break;
        }

#if OCI_VERSION_COMPILE >= OCI_12_1

        case SQLT_REC:
        {
            col->libcode  = SQLT_REC;
            col->bufsize  = (ub4) sizeof(void *);
            col->datatype = OCI_CDT_OBJECT;
            break;
        }

#endif

#if OCI_VERSION_COMPILE >= OCI_23_4

        case SQLT_VEC:
        {
            col->libcode    = SQLT_VEC;
            col->bufsize    = (ub4) sizeof(OCIVector*);
            col->datatype   = OCI_CDT_VECTOR;
            col->handletype = OCI_DTYPE_VECTOR;
            break;
        }

#endif

        case SQLT_CHR:
        case SQLT_STR:
        case SQLT_VCS:
        case SQLT_AFC:
        case SQLT_AVC:
        case SQLT_VST:
        case SQLT_LAB:
        case SQLT_OSL:
        case SQLT_SLS:
        default:
        {
            col->libcode = SQLT_STR;

            if (IS_XMLTYPE_COL(col))
            {
                col->datatype = OCI_CDT_XMLTYPE;
                col->bufsize  = INT_MAX;
            }
            else
            {
                col->datatype = OCI_CDT_TEXT;
                col->bufsize  = (ub4)((col->size + 1) * char_size);
            }

            break;
        }
    }

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibColumnGetName
 * --------------------------------------------------------------------------------------------- */

const OCI_Char * OcilibColumnGetName
(
    OCI_Column *col
)
{
    GET_PROP
    (
        /* result */ const OCI_Char *, NULL,
        /* handle */ OCI_IPC_COLUMN, col,
        /* member */ name
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibColumnGetType
 * --------------------------------------------------------------------------------------------- */

OCI_SqlType OcilibColumnGetType
(
    OCI_Column *col
)
{
    GET_PROP
    (
        /* result */ OCI_SqlType, OCI_UNKNOWN,
        /* handle */ OCI_IPC_COLUMN, col,
        /* member */ datatype
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibColumnGetCharsetForm
 * --------------------------------------------------------------------------------------------- */

OCI_CharsetForm OcilibColumnGetCharsetForm
(
    OCI_Column *col
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_CharsetForm, OCI_CSF_NONE,
        /* context */ OCI_IPC_COLUMN, col
    );

    CHECK_PTR(OCI_IPC_COLUMN, col);

    OCI_CharsetForm charset_form = OCI_CSF_NONE;

    if (SQLCS_NCHAR == col->csfrm)
    {
        charset_form = OCI_CSF_NATIONAL;
    }
    else if (SQLCS_IMPLICIT == col->csfrm)
    {
        charset_form = OCI_CSF_DEFAULT;
    }

    SET_RETVAL(charset_form);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibColumnGetSize
 * --------------------------------------------------------------------------------------------- */

OCI_UInt32 OcilibColumnGetSize
(
    OCI_Column *col
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_UInt32, 0,
        /* context */ OCI_IPC_COLUMN, col
    );

    CHECK_PTR(OCI_IPC_COLUMN, col);

    /* Oracle 9i introduced CHAR attribute on string columns to indicate the
       size of the column is not in bytes (default) but in chars
       OCI_ColumnDescribe() already managed the Oracle compatibility
       version, so if the column character size member is zero it means :
       - the column is not a string column
       - the size is not in char
       - client does not support the OCI_ATTR_CHAR_SIZE attribute */

    SET_RETVAL((col->charused && col->charsize > 0) ? col->charsize : col->size);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibColumnGetScale
 * --------------------------------------------------------------------------------------------- */

OCI_Int32 OcilibColumnGetScale
(
    OCI_Column *col
)
{
    GET_PROP
    (
        /* result */ OCI_Int32, 0,
        /* handle */ OCI_IPC_COLUMN, col,
        /* member */ scale
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibColumnGetPrecision
 * --------------------------------------------------------------------------------------------- */

OCI_Int32 OcilibColumnGetPrecision
(
    OCI_Column *col
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Int32, 0,
        /* context */ OCI_IPC_COLUMN, col
    );

    CHECK_PTR(OCI_IPC_COLUMN, col);

    SET_RETVAL((OCI_CDT_NUMERIC == col->datatype) ? (OCI_Int32) col->prec : 0);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibColumnGetFractionalPrecision
 * --------------------------------------------------------------------------------------------- */

OCI_Int32 OcilibColumnGetFractionalPrecision
(
    OCI_Column *col
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Int32, 0,
        /* context */ OCI_IPC_COLUMN, col
    );

    CHECK_PTR(OCI_IPC_COLUMN, col);

    OCI_Int32 precision = 0;

    if (OCI_CDT_TIMESTAMP == col->datatype)
    {
        precision = (OCI_Int32) col->prec;
    }
    else if (OCI_CDT_INTERVAL == col->datatype)
    {
        precision = (OCI_Int32)col->prec2;
    }

    SET_RETVAL(precision);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibColumnGetLeadingPrecision
 * --------------------------------------------------------------------------------------------- */

OCI_Int32 OcilibColumnGetLeadingPrecision
(
    OCI_Column *col
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Int32, 0,
        /* context */ OCI_IPC_COLUMN, col
    );

    CHECK_PTR(OCI_IPC_COLUMN, col);

    SET_RETVAL((OCI_CDT_INTERVAL == col->datatype) ? (OCI_Int32) col->prec : 0);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibColumnGetNullable
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibColumnGetNullable
(
    OCI_Column *col
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_COLUMN, col
    );

    CHECK_PTR(OCI_IPC_COLUMN, col);

    SET_RETVAL(1 == col->nullable);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibColumnGetCharUsed
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibColumnGetCharUsed
(
    OCI_Column *col
)
{
    GET_PROP
    (
        /* result */ OCI_Boolean, FALSE,
        /* handle */ OCI_IPC_COLUMN, col,
        /* member */ charused
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibColumnGetPropertyFlags
 * --------------------------------------------------------------------------------------------- */

OCI_ColumnPropFlags OcilibColumnGetPropertyFlags
(
    OCI_Column *col
)
{
    GET_PROP
    (
        /* result */ OCI_ColumnPropFlags, 0,
        /* handle */ OCI_IPC_COLUMN, col,
        /* member */ props
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibColumnIsVectorSparse
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibColumnIsVectorSparse
(
    OCI_Column *col
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_COLUMN, col
    );

    CHECK_PTR(OCI_IPC_COLUMN, col);

    SET_RETVAL(0 != (col->vec_props & OCI_ATTR_VECTOR_COL_PROPERTY_IS_SPARSE));

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
* OcilibColumnGetCollationID
* --------------------------------------------------------------------------------------------- */

OCI_CollationID OcilibColumnGetCollationID
(
    OCI_Column *col
)
{
    GET_PROP
    (
        /* result */ OCI_CollationID, OCI_CCI_NONE,
        /* handle */ OCI_IPC_COLUMN, col,
        /* member */ collation_id
    );
}

/* --------------------------------------------------------------------------------------------- *
* OcilibColumnGetDimension
* --------------------------------------------------------------------------------------------- */

OCI_UInt32 OcilibColumnGetDimension
(
    OCI_Column *col
)
{
    GET_PROP
    (
        /* result */ OCI_UInt32, 0,
        /* handle */ OCI_IPC_COLUMN, col,
        /* member */ dimension
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibColumnGetSqlType
 * --------------------------------------------------------------------------------------------- */

const OCI_Char * OcilibColumnGetSqlType
(
    OCI_Column *col
)
{
    ENTER_FUNC
    (
        /* returns */ const OCI_Char*, NULL,
        /* context */ OCI_IPC_COLUMN, col
    );

    CHECK_PTR(OCI_IPC_COLUMN, col);

    const OCI_Char *type = NULL;

    /* VARCHAR type will not be returned because Oracle does not make any
       difference with VARCHAR2. If a column is created with VARCHAR, it is
       internally created as VARCHAR2
    */

    switch(col->sqlcode)
    {
        case SQLT_AFC:
        {
            type = (SQLCS_NCHAR == col->csfrm) ? OCI_TEXT("NCHAR") : OCI_TEXT("CHAR");;
            break;
        }
        case SQLT_AVC:
        case SQLT_STR:
        case SQLT_CHR:
        {
            type = (SQLCS_NCHAR == col->csfrm) ? OCI_TEXT("NVARCHAR2") : OCI_TEXT("VARCHAR2");
            break;
        }
        case SQLT_NUM:
        {
            type = (SCALE_FLOAT == col->scale && col->prec > 0) ? OCI_TEXT("FLOAT") : OCI_TEXT("NUMBER");
            break;
        }
        case SQLT_INT:
        {
            type = OCI_TEXT("INTEGER");
            break;
        }
        case SQLT_FLT:
        {
            type = OCI_TEXT("FLOAT");
            break;
        }

#if OCI_VERSION_COMPILE >= OCI_10_1

        case SQLT_BFLOAT:
        case SQLT_IBFLOAT:
        {
            type = OCI_TEXT("BINARY FLOAT");
            break;
        }
        case SQLT_BDOUBLE:
        case SQLT_IBDOUBLE:
        {
            type = OCI_TEXT("BINARY DOUBLE");
            break;
        }

#endif

        case SQLT_LNG:
        case SQLT_LVC:
        {
            type = OCI_TEXT("LONG");
            break;
        }
        case SQLT_DAT:
        case SQLT_ODT:
        case SQLT_DATE:
        {
            type = OCI_TEXT("DATE");
            break;
        }
        case SQLT_RDD:
        case SQLT_RID:
        {
            type = OCI_TEXT("ROWID");
            break;
        }
        case SQLT_BIN:
        {
            type = OCI_TEXT("RAW");
            break;
        }
        case SQLT_LBI:
        case SQLT_LVB:
        case SQLT_VBI:
        {
            type = OCI_TEXT("LONG RAW");
            break;
        }
        case SQLT_RSET:
        {
            type = OCI_TEXT("RESULTSET");
            break;
        }
        case SQLT_CUR:
        {
            type = OCI_TEXT("CURSOR");
            break;
        }
        case SQLT_CLOB:
        {
            type = (col->subtype == OCI_NCLOB) ? OCI_TEXT("NCLOB") : OCI_TEXT("CLOB");
            break;
        }
        case SQLT_BLOB:
        {
            type = OCI_TEXT("BLOB");
            break;
        }
        case SQLT_BFILE:
        {
            type = OCI_TEXT("BINARY FILE LOB");
            break;
        }
        case SQLT_CFILE:
        {
            type = OCI_TEXT("CFILE");
            break;
        }

#if OCI_VERSION_COMPILE >= OCI_9_0

        case SQLT_TIMESTAMP:
        {
            type = OCI_TEXT("TIMESTAMP");
            break;
        }
        case SQLT_TIMESTAMP_TZ:
        {
            type = OCI_TEXT("TIMESTAMP WITH TIME ZONE");
            break;
        }
        case SQLT_TIMESTAMP_LTZ:
        {
            type = OCI_TEXT("TIMESTAMP WITH LOCAL TIME ZONE");
            break;
        }
        case SQLT_INTERVAL_YM:
        {
            type = OCI_TEXT("INTERVAL YEAR TO MONTH");
            break;
        }
        case SQLT_INTERVAL_DS:
        {
            type = OCI_TEXT("INTERVAL DAY TO SECOND");
            break;
        }

#endif

        case SQLT_REF:
        {
            type = OCI_TEXT("REF");
            break;
        }

#if OCI_VERSION_COMPILE >= OCI_9_0

        case SQLT_PNTY:

#endif

        case SQLT_NTY:
        {
            type = col->typinf ? col->typinf->name : OCI_TEXT("NAMED TYPE");
            break;
        }

#if OCI_VERSION_COMPILE >= OCI_12_1

        case SQLT_BOL:
        {
            type = OCI_TEXT("PL/SQL BOOLEAN");
            break;
        }

        case SQLT_REC:
        case SQLT_UNDOCUMENTED_REC:
        {
            type = col->typinf ? col->typinf->name : OCI_TEXT("PL/SQL RECORD");
            break;
        }

        case SQLT_TAB:
        {
            type = col->typinf ? col->typinf->name : OCI_TEXT("PL/SQL TABLE INDEX BY");
            break;
        }

        case SQLT_UNDOCUMENTED_BIN_INTEGER:
        {
            type = OCI_TEXT("PL/SQL BINARY INTEGER");
            break;
        }

        case OCI_TYPECODE_PLS_INTEGER:
        {
            type = OCI_TEXT("PL/SQL INTEGER");
            break;
        }

#endif

        case SQLT_OPAQUE_TYPE:
        {
            type = (IS_XMLTYPE_COL(col)) ? OCI_TEXT("XMLTYPE") : OCI_TEXT("?");
            break;
        }

#if OCI_VERSION_COMPILE >= OCI_23_4

        case SQLT_VEC:
        {
            type = OCI_TEXT("VECTOR");
            break;
        }

#endif

        default:
        {
            /* unknown data type ? Should not happen because all
                 data types are supported */

            type = OCI_TEXT("?");
        }
    }

    SET_RETVAL(type);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibColumnGetFullSQLType
 * --------------------------------------------------------------------------------------------- */

#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-nonliteral"
#endif

OCI_UInt32 OcilibColumnGetFullSqlType
(
    OCI_Column *col,
    OCI_Char   *buffer,
    OCI_UInt32  len
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_UInt32, 0,
        /* context */ OCI_IPC_COLUMN, col
    );

    CHECK_PTR(OCI_IPC_COLUMN, col);
    CHECK_PTR(OCI_IPC_STRING, buffer);

    buffer[0] = 0;

    OCI_UInt32 size = 0;

    /* ISO C functions are supposed to be "standard", but we still see specific
       implementations that make some usage not portable and worse not compatible.
       MS Windows is implementing string conversion tokens (%s/%ls) of the standard
       library formatting functions differently from UNIX systems !
    */

    /* This function returns the same strings as Sql*Plus DESC command */

    switch(col->sqlcode)
    {
        case SQLT_AFC:
        {

            const OCI_Char *fmt = OCI_TEXT("%sCHAR(%i%s)");
            size = (OCI_UInt32) OcilibStringFormat(buffer, (OCI_Int32)len, fmt,
                                                   SQLCS_NCHAR == col->csfrm ? OCI_TEXT("N") : OCI_TEXT(""),
                                                   (OCI_Int32) (col->charused ? col->charsize : col->size),
                                                   col->charused && SQLCS_NCHAR != col->csfrm ? OCI_TEXT(" CHAR") : OCI_TEXT(""));
            break;
        }
        case SQLT_AVC:
        case SQLT_STR:
        case SQLT_CHR:
        {
            const OCI_Char *fmt = OCI_TEXT("%sVARCHAR(%i%s)");

            size = (OCI_UInt32) OcilibStringFormat(buffer, (OCI_Int32)len, fmt, SQLCS_NCHAR == col->csfrm ? OCI_TEXT("N") : OCI_TEXT(""),
                                                   (OCI_Int32) (col->charused ? col->charsize : col->size),
                                                   col->charused &&  SQLCS_NCHAR != col->csfrm ? OCI_TEXT(" CHAR") : OCI_TEXT(""));
            break;
        }
        case SQLT_NUM:
        {
            if (SCALE_FLOAT == col->scale && col->prec > 0)
            {
                size = (OCI_UInt32) OcilibStringFormat(buffer, (OCI_Int32)len,  OCI_TEXT("FLOAT(%i)"), col->prec);
            }
            else if (col->scale > 0 && col->prec > 0)
            {
                size = (OCI_UInt32) OcilibStringFormat(buffer, (OCI_Int32)len,  OCI_TEXT("NUMBER(%i,%i)"), (OCI_Int32) col->prec, (OCI_Int32) col->scale);
            }
            else if (col->prec > 0)
            {
                size = (OCI_UInt32) OcilibStringFormat(buffer, (OCI_Int32)len,  OCI_TEXT("NUMBER(%i)"), (OCI_Int32) col->prec);
            }
            else
            {
                size = (OCI_UInt32) OcilibStringFormat(buffer, (OCI_Int32)len,  OCI_TEXT("NUMBER"));
            }

            break;
        }
        case SQLT_INT:
        {
            size = (OCI_UInt32) OcilibStringFormat(buffer, (OCI_Int32)len,  OCI_TEXT("NUMBER"));
            break;
        }
        case SQLT_FLT:
        {
            size = (OCI_UInt32) OcilibStringFormat(buffer, (OCI_Int32)len,  OCI_TEXT("FLOAT(%i)"), (OCI_Int32) col->prec);
            break;
        }

#if OCI_VERSION_COMPILE >= OCI_10_1

        case SQLT_BFLOAT:
        case SQLT_IBFLOAT:
        {
            size = (OCI_UInt32) OcilibStringFormat(buffer, (OCI_Int32)len,  OCI_TEXT("BINARY FLOAT"));
            break;
        }
        case SQLT_BDOUBLE:
        case SQLT_IBDOUBLE:
        {
            size = (OCI_UInt32) OcilibStringFormat(buffer, (OCI_Int32)len,  OCI_TEXT("BINARY DOUBLE"));
            break;
        }

#endif

        case SQLT_LNG:
        case SQLT_LVC:
        {
            size = (OCI_UInt32) OcilibStringFormat(buffer, (OCI_Int32)len, OCI_TEXT("LONG"));
            break;
        }
        case SQLT_DAT:
        case SQLT_ODT:
        case SQLT_DATE:
        {
            size = (OCI_UInt32) OcilibStringFormat(buffer, (OCI_Int32)len, OCI_TEXT("DATE"));
            break;
        }
        case SQLT_RDD:
        case SQLT_RID:
        {
            size = (OCI_UInt32) OcilibStringFormat(buffer, (OCI_Int32)len,  OCI_TEXT("ROWID"));
            break;
        }
        case SQLT_BIN:
        {
            size = (OCI_UInt32) OcilibStringFormat(buffer, (OCI_Int32)len, OCI_TEXT("RAW(%i)"), (OCI_Int32) col->size);
            break;
        }
        case SQLT_LBI:
        case SQLT_LVB:
        case SQLT_VBI:
        {
            size = (OCI_UInt32) OcilibStringFormat(buffer, (OCI_Int32)len, OCI_TEXT("LONG RAW(%i)"), (OCI_Int32) col->size);
            break;
        }
        case SQLT_RSET:
        {
            size = (OCI_UInt32) OcilibStringFormat(buffer, (OCI_Int32)len,  OCI_TEXT("RESULTSET"));
            break;
        }
        case SQLT_CUR:
        {
            size = (OCI_UInt32) OcilibStringFormat(buffer, (OCI_Int32)len,  OCI_TEXT("CURSOR"));
            break;
        }
        case SQLT_CLOB:
        {
            size = (OCI_UInt32) OcilibStringFormat(buffer, (OCI_Int32)len, (col->subtype == OCI_NCLOB) ? OCI_TEXT("NCLOB") : OCI_TEXT("CLOB"));
            break;
        }
        case SQLT_BLOB:
        {
            size = (OCI_UInt32) OcilibStringFormat(buffer, (OCI_Int32)len,  OCI_TEXT("BLOB"));
            break;
        }
        case SQLT_BFILE:
        {
            size = (OCI_UInt32) OcilibStringFormat(buffer, (OCI_Int32)len,  OCI_TEXT("BINARY FILE LOB"));
            break;
        }
        case SQLT_CFILE:
        {
            size = (OCI_UInt32) OcilibStringFormat(buffer, (OCI_Int32)len,  OCI_TEXT("CFILE"));
            break;
        }

#if OCI_VERSION_COMPILE >= OCI_9_0

        case SQLT_TIMESTAMP:
        {
            size = (OCI_UInt32) OcilibStringFormat(buffer, (OCI_Int32)len,  OCI_TEXT("TIMESTAMP(%i)"), (OCI_Int32) col->prec);
            break;
        }
        case SQLT_TIMESTAMP_TZ:
        {
            size = (OCI_UInt32) OcilibStringFormat(buffer, (OCI_Int32)len,  OCI_TEXT("TIMESTAMP(%i) WITH TIME ZONE"), (OCI_Int32) col->prec);
            break;
        }
        case SQLT_TIMESTAMP_LTZ:
        {
            size = (OCI_UInt32) OcilibStringFormat(buffer, (OCI_Int32)len,  OCI_TEXT("TIMESTAMP(%i) WITH LOCAL TIME ZONE"), (OCI_Int32) col->prec);
            break;
        }
        case SQLT_INTERVAL_YM:
        {
            size = (OCI_UInt32) OcilibStringFormat(buffer, (OCI_Int32)len,  OCI_TEXT("INTERVAL(%i) YEAR TO MONTH(%i)"),
                                                   (OCI_Int32) col->prec, (OCI_Int32) col->prec2);
            break;
        }
        case SQLT_INTERVAL_DS:
        {
            size = (OCI_UInt32) OcilibStringFormat(buffer, (OCI_Int32)len,  OCI_TEXT("INTERVAL(%i) DAY TO SECOND(%i)"),
                                                   (OCI_Int32) col->prec, (OCI_Int32) col->prec2);
            break;
        }

#endif

        case SQLT_REF:
        {
            size = (OCI_UInt32) OcilibStringFormat(buffer, (OCI_Int32)len,  OCI_TEXT("REF"));
            break;
        }

#if OCI_VERSION_COMPILE >= OCI_9_0

        case SQLT_PNTY:

#endif

        case SQLT_NTY:
        {
            if (col->typinf)
            {
                OCI_Char fullname[(OCI_SIZE_OBJ_NAME * 2) + 2] = OCI_TEXT("");

                OcilibStringGetFullTypeName(col->typinf->schema, NULL, col->typinf->name, NULL,
                                            fullname, (sizeof(fullname) / sizeof(OCI_Char)) - 1);

                size = (OCI_UInt32) OcilibStringFormat(buffer, (OCI_Int32)len, OCI_TEXT("%s"), fullname);
            }
            else
            {
                size = (OCI_UInt32) OcilibStringFormat(buffer, (OCI_Int32)len, OCI_TEXT("NAMED TYPE"));
            }
            break;
        }

#if OCI_VERSION_COMPILE >= OCI_12_1

        case SQLT_BOL:
        {
            size = (OCI_UInt32) OcilibStringFormat(buffer, (OCI_Int32)len, OCI_TEXT("PL/SQL BOOLEAN"));
            break;
        }

        case SQLT_REC:
        case SQLT_UNDOCUMENTED_REC:
        {
            size = (OCI_UInt32) OcilibStringFormat(buffer, (OCI_Int32)len, OCI_TEXT("%s"), col->typinf ? col->typinf->name : OCI_TEXT("PL/SQL RECORD"));
            break;
        }

        case SQLT_TAB:
        {
            size = (OCI_UInt32) OcilibStringFormat(buffer, (OCI_Int32)len, OCI_TEXT("%s"),
                                                   col->typinf ? col->typinf->name : OCI_TEXT("PL/SQL TABLE INDEX BY"));
            break;
        }

        case SQLT_UNDOCUMENTED_BIN_INTEGER:
        {
            size = (OCI_UInt32) OcilibStringFormat(buffer, (OCI_Int32)len, OCI_TEXT("PL/SQL BINARY INTEGER"));
            break;
        }

        case OCI_TYPECODE_PLS_INTEGER:
        {
            size = (OCI_UInt32) OcilibStringFormat(buffer, (OCI_Int32)len, OCI_TEXT("PL/SQL INTEGER"));
            break;
        }

#endif

        case SQLT_OPAQUE_TYPE:
        {
            size = (OCI_UInt32) OcilibStringFormat(buffer, (OCI_Int32)len,
                                                   IS_XMLTYPE_COL(col) ? OCI_TEXT("XMLTYPE") : OCI_TEXT("?"));
            break;
        }

#if OCI_VERSION_COMPILE >= OCI_23_4

        case SQLT_VEC:
        {
            OCI_Char        str_dim[OCI_SIZE_FORMAT] = OCI_TEXT("*");
            const OCI_Char* str_fmt                  = OcilibColumnGetVectorFormatString(col->subtype);

            if (col->dimension > 0)
            {
                OcilibStringFormat(str_dim, OCI_SIZE_FORMAT, OCI_TEXT("%i"), col->dimension);
            }

            const OCI_Char *fmt = (col->vec_props & OCI_ATTR_VECTOR_COL_PROPERTY_IS_SPARSE) ?
                                  OCI_TEXT("VECTOR(%s, %s, SPARSE)") : OCI_TEXT("VECTOR(%s, %s)");

            size = (OCI_UInt32) OcilibStringFormat(buffer, (OCI_Int32)len, fmt, str_dim, str_fmt);

            break;
        }

#endif

        default:
        {
            size = (OCI_UInt32) OcilibStringFormat(buffer, (OCI_Int32)len, OCI_TEXT("?"));
            break;
        }
    }

    SET_RETVAL(size);

    EXIT_FUNC();
}

#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

/* --------------------------------------------------------------------------------------------- *
 * OcilibColumnGetTypeInfo
 * --------------------------------------------------------------------------------------------- */

OCI_TypeInfo * OcilibColumnGetTypeInfo
(
    OCI_Column *col
)
{
    GET_PROP
    (
        /* result */ OCI_TypeInfo*, NULL,
        /* handle */ OCI_IPC_COLUMN, col,
        /* member */ typinf
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibColumnGetSubType
 * --------------------------------------------------------------------------------------------- */

OCI_SubType OcilibColumnGetSubType
(
    OCI_Column *col
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_SubType, OCI_UNKNOWN,
        /* context */ OCI_IPC_COLUMN, col
    );

    CHECK_PTR(OCI_IPC_COLUMN, col);

    OCI_SubType subtype = OCI_UNKNOWN;

    if (OCI_CDT_LONG      == col->datatype  ||
        OCI_CDT_LOB       == col->datatype  ||
        OCI_CDT_FILE      == col->datatype  ||
        OCI_CDT_TIMESTAMP == col->datatype  ||
        OCI_CDT_INTERVAL  == col->datatype  ||
        OCI_CDT_NUMERIC   == col->datatype ||
        OCI_CDT_VECTOR    == col->datatype)
    {
        subtype = col->subtype;
    }

    SET_RETVAL(subtype);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibColumnHasJsonSchema
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibColumnHasJsonSchema
(
    OCI_Column *col
)
{
    GET_PROP
    (
        /* result */ OCI_Boolean, FALSE,
        /* handle */ OCI_IPC_COLUMN, col,
        /* member */ json_schema
    );
}
