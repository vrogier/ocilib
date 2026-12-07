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

#ifndef OCILIB_STRING_WRITER_H_INCLUDED
#define OCILIB_STRING_WRITER_H_INCLUDED

#include "types.h"

OCI_SYM_LOCAL void OcilibStringWriterInit
(
    OCI_TextWriter *writer,
    OCI_Char       *buffer,
    OCI_Size        capacity
);

OCI_SYM_LOCAL void OcilibStringWriterAppendChar
(
    OCI_TextWriter *writer,
    OCI_Char        value
);

OCI_SYM_LOCAL void OcilibStringWriterAppendText
(
    OCI_TextWriter *writer,
    const OCI_Char *text,
    OCI_Size        text_size,
    OCI_Boolean     escape_quotes
);

OCI_SYM_LOCAL void OcilibStringWriterAppendBinary
(
    OCI_TextWriter      *writer,
    const unsigned char *binary,
    OCI_Size             binary_size
);

OCI_SYM_LOCAL void OcilibStringWriterCommit
(
    OCI_TextWriter* writer,
    OCI_Size        text_size
);

OCI_SYM_LOCAL OCI_Boolean OcilibStringWriterWriteType
(
    OCI_TextWriter *writer,
    OCI_Connection *con,
    OCI_Column     *col,
    void           *data,
    OCI_UInt32      data_size,
    OCI_Boolean     quote
);

#endif /* OCILIB_STRING_WRITER_H_INCLUDED */
