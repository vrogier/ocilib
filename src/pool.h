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

#ifndef OCILIB_POOL_H_INCLUDED
#define OCILIB_POOL_H_INCLUDED

#include "types.h"

OCI_SYM_LOCAL OCI_Boolean OcilibPoolDispose
(
    OCI_Pool *pool
);

OCI_SYM_LOCAL OCI_Pool * OcilibPoolCreate
(
    OCI_Environment *env,
    const OCI_Char     *db,
    const OCI_Char     *user,
    const OCI_Char     *pwd,
    OCI_PoolType     type,
    OCI_SessionMode  mode,
    OCI_UInt32       min_con,
    OCI_UInt32       max_con,
    OCI_UInt32       incr_con
);

OCI_SYM_LOCAL OCI_Boolean OcilibPoolFree
(
    OCI_Environment *env,
    OCI_Pool        *pool
);

OCI_SYM_LOCAL OCI_Connection * OcilibPoolGetConnection
(
    OCI_Environment *env,
    OCI_Pool        *pool,
    const OCI_Char     *tag,
    OCI_ShardingKey *skey,
    OCI_ShardingKey *sskey
);

OCI_SYM_LOCAL OCI_UInt32 OcilibPoolGetTimeout
(
    OCI_Pool *pool
);

OCI_SYM_LOCAL OCI_Boolean OcilibPoolSetTimeout
(
    OCI_Pool  *pool,
    OCI_UInt32 value
);

OCI_SYM_LOCAL OCI_Boolean OcilibPoolGetNoWait
(
    OCI_Pool *pool
);

OCI_SYM_LOCAL OCI_Boolean OcilibPoolSetNoWait
(
    OCI_Pool   *pool,
    OCI_Boolean value
);

OCI_SYM_LOCAL OCI_UInt32 OcilibPoolGetBusyCount
(
    OCI_Pool *pool
);

OCI_SYM_LOCAL OCI_UInt32 OcilibPoolGetOpenedCount
(
    OCI_Pool *pool
);

OCI_SYM_LOCAL OCI_UInt32 OcilibPoolGetMin
(
    OCI_Pool *pool
);

OCI_SYM_LOCAL OCI_UInt32 OcilibPoolGetMax
(
    OCI_Pool *pool
);

OCI_SYM_LOCAL OCI_UInt32 OcilibPoolGetIncrement
(
    OCI_Pool *pool
);

OCI_SYM_LOCAL OCI_Boolean OcilibPoolSetStatementCacheSize
(
    OCI_Pool  *pool,
    OCI_UInt32 value
);

OCI_SYM_LOCAL OCI_UInt32 OcilibPoolGetStatementCacheSize
(
    OCI_Pool *pool
);

#endif /* OCILIB_POOL_H_INCLUDED */
