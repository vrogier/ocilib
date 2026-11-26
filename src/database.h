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

#ifndef OCILIB_DATABASE_H_INCLUDED
#define OCILIB_DATABASE_H_INCLUDED

#include "types.h"

OCI_SYM_LOCAL OCI_Boolean OcilibEnvironmentSetUserPassword
(
    OCI_Environment *env,
    const OCI_Char    * db,
    const OCI_Char    * user,
    const OCI_Char    * pwd,
    const OCI_Char    * new_pwd
);

OCI_SYM_LOCAL OCI_Boolean OcilibDatabaseStartup
(
    OCI_Environment      *env,
    const OCI_Char         * db,
    const OCI_Char         * user,
    const OCI_Char         * pwd,
    OCI_SessionMode       sess_mode,
    OCI_DatabaseStartMode start_mode,
    OCI_DatabaseStartFlag start_flag,
    const OCI_Char         * spfile
);

OCI_SYM_LOCAL OCI_Boolean OcilibDatabaseShutdown
(
    OCI_Environment         *env,
    const OCI_Char            * db,
    const OCI_Char            * user,
    const OCI_Char            * pwd,
    OCI_SessionMode          sess_mode,
    OCI_DatabaseShutdownMode shut_mode,
    OCI_DatabaseShutdownFlag shut_flag
);

#endif /* OCILIB_DATABASE_H_INCLUDED */
