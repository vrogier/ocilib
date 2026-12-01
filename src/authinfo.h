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

#ifndef OCILIB_AUTHINFO_H_INCLUDED
#define OCILIB_AUTHINFO_H_INCLUDED

#include "types.h"

OCI_SYM_LOCAL OCI_AuthInfo* OcilibAuthInfoCreate
(
    OCI_Environment *env
);

OCI_SYM_LOCAL OCI_Boolean OcilibAuthInfoFree
(
    OCI_AuthInfo *auth
);

OCI_SYM_LOCAL OCI_AuthInfo* OcilibAuthInfoClone
(
    const OCI_AuthInfo *auth
);

OCI_SYM_LOCAL void OcilibAuthInfoStripBorrowedReferences
(
    OCI_AuthInfo *auth
);

OCI_SYM_LOCAL OCI_Boolean OcilibAuthInfoSetCredentials
(
    OCI_AuthInfo   *auth,
    const OCI_Char *user,
    const OCI_Char *pwd
);

OCI_SYM_LOCAL OCI_Boolean OcilibAuthInfoSetProxyClientName
(
    OCI_AuthInfo   *auth,
    const OCI_Char *name
);

OCI_SYM_LOCAL OCI_Boolean OcilibAuthInfoSetProxyDistinguishedName
(
    OCI_AuthInfo   *auth,
    const OCI_Char *name
);

OCI_SYM_LOCAL OCI_Boolean OcilibAuthInfoSetProxyCertificate
(
    OCI_AuthInfo        *auth,
    const unsigned char *data,
    OCI_UInt32           size
);

OCI_SYM_LOCAL OCI_Boolean OcilibAuthInfoSetProxyInitialRoles
(
    OCI_AuthInfo    *auth,
    const OCI_Char **roles,
    OCI_UInt32       count
);

OCI_SYM_LOCAL OCI_Boolean OcilibAuthInfoSetProxyConnection
(
    OCI_AuthInfo   *auth,
    OCI_Connection *con
);

OCI_SYM_LOCAL OCI_Boolean OcilibAuthInfoSetSessionMode
(
    OCI_AuthInfo   *auth,
    OCI_SessionMode mode
);

OCI_SYM_LOCAL OCI_Boolean OcilibAuthInfoSetShardingKeys
(
    OCI_AuthInfo    *auth,
    OCI_ShardingKey *skey,
    OCI_ShardingKey *sskey
);

OCI_SYM_LOCAL OCI_Boolean OcilibAuthInfoSetBearerToken
(
    OCI_AuthInfo   *auth,
    const OCI_Char *token
);

OCI_SYM_LOCAL OCI_Boolean OcilibAuthInfoSetIAMToken
(
    OCI_AuthInfo   *auth,
    const OCI_Char *token,
    const OCI_Char *iam_private_key
);

OCI_SYM_LOCAL OCI_Boolean OcilibAuthInfoHasProxyIdentity
(
    const OCI_AuthInfo *auth
);

OCI_SYM_LOCAL OCI_Boolean OcilibAuthInfoHasTokenMaterial
(
    const OCI_AuthInfo *auth
);

OCI_SYM_LOCAL void OcilibAuthInfoNormalizePrivateKey
(
    OCI_Char *key
);

OCI_SYM_LOCAL OCI_Boolean OcilibAuthInfoSetTokenCallback
(
    OCI_AuthInfo         *auth,
    OCI_AuthTokenCallback callback,
    void                 *ctx
);

OCI_SYM_LOCAL OCI_Boolean OcilibAuthInfoValidate
(
    OCI_Environment    *env,
    const OCI_AuthInfo *auth
);

#endif /* OCILIB_AUTHINFO_H_INCLUDED */
