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

#ifndef OCILIB_DEFINES_H_INCLUDED
#define OCILIB_DEFINES_H_INCLUDED

#include "types.h"

OCI_SYM_LOCAL OCI_Define* OcilibDefineGet
(
    OCI_Resultset* rs,
    OCI_UInt32     index
);

OCI_SYM_LOCAL OCI_Int32 OcilibDefineGetIndex
(
    OCI_Resultset  * rs,
    const OCI_Char * name,
    OCI_Boolean      raise_error
);

OCI_SYM_LOCAL void* OcilibDefineGetData
(
    OCI_Define* def
);

OCI_SYM_LOCAL OCI_Boolean OcilibDefineIsDataNotNull
(
    OCI_Define* def
);

OCI_SYM_LOCAL OCI_Boolean OcilibDefineGetNumber
(
    OCI_Resultset * rs,
    OCI_UInt32      index,
    void          * value,
    OCI_NumericType type
);

OCI_SYM_LOCAL OCI_Boolean OcilibDefineAlloc
(
    OCI_Define* def
);

OCI_SYM_LOCAL OCI_Boolean OcilibDefineDef
(
    OCI_Define* def,
    ub4         position
);

#endif /* OCILIB_DEFINES_H_INCLUDED */
