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

#ifndef OCILIB_ENVIRONMENT_H_INCLUDED
#define OCILIB_ENVIRONMENT_H_INCLUDED

#include "types.h"

OCI_SYM_LOCAL char* OcilibEnvironmentGetVariable
(
    OCI_Environment *env,
    const char      *name
);

OCI_SYM_LOCAL OCI_Environment * OcilibEnvironmentCreate
(
    OCI_ErrorHandler err_handler,
    void            *err_ctx,
    const OCI_Char  *lib_path,
    OCI_EnvMode      mode,
    OCI_UInt32       version
);

OCI_SYM_LOCAL OCI_Boolean OcilibEnvironmentFree
(
    OCI_Environment *env
);


OCI_SYM_LOCAL OCI_UInt32 OcilibEnvironmentGetOCICompileVersion
(
    OCI_Environment *env
);

OCI_SYM_LOCAL OCI_UInt32 OcilibEnvironmentGetOCIRuntimeVersion
(
    OCI_Environment *env
);

OCI_SYM_LOCAL OCI_UInt32 OcilibEnvironmentGetMode
(
    OCI_Environment *env
);

OCI_SYM_LOCAL OCI_ImportMode OcilibEnvironmentGetImportMode
(
    OCI_Environment *env
);

OCI_SYM_LOCAL OCI_Charset OcilibEnvironmentGetCharset
(
    OCI_Environment *env
);

OCI_SYM_LOCAL OCI_UInt64 OcilibEnvironmentGetStats
(
    OCI_Environment *env,
    OCI_Stat         stat
);

OCI_SYM_LOCAL OCI_Boolean OcilibEnvironmentEnableWarnings
(
    OCI_Environment *env,
    OCI_Boolean      value
);

OCI_SYM_LOCAL OCI_Boolean OcilibEnvironmentSetErrorHandler
(
    OCI_Environment *env,
    OCI_ErrorHandler handler,
    void            *ctx
);

OCI_SYM_LOCAL OCI_Boolean OcilibEnvironmentSetHAHandler
(
    OCI_Environment *env,
    OCI_HAHandler    handler,
    void            *ctx
);

OCI_SYM_LOCAL OCI_Boolean OcilibEnvironmentSetSubscriptionPort
(
    OCI_Environment *env,
    OCI_UInt32       port
);

OCI_SYM_LOCAL OCI_Boolean OcilibEnvironmentSetSubscriptionAddress
(
    OCI_Environment *env,
    const OCI_Char * address
);

OCI_SYM_LOCAL OCI_UInt32 OcilibEnvironmentGetSubscriptionPort
(
    OCI_Environment *env
);

OCI_SYM_LOCAL const OCI_Char * OcilibEnvironmentGetLocaleString
(
    OCI_Environment *env,
    OCI_LocaleCode   code
);

OCI_SYM_LOCAL OCI_Boolean OcilibEnvironmentSetFormat
(
    OCI_Environment *env,
    OCI_FormatType   type,
    const OCI_Char * format
);

OCI_SYM_LOCAL const OCI_Char* OcilibEnvironmentGetFormat
(
    OCI_Environment *env,
    OCI_FormatType   type
);

#endif /* OCILIB_ENVIRONMENT_H_INCLUDED */
