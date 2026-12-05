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

#ifndef OCILIB_SUBSCRIPTION_H_INCLUDED
#define OCILIB_SUBSCRIPTION_H_INCLUDED

#include "types.h"

OCI_SYM_LOCAL OCI_Boolean OcilibSubscriptionDispose
(
    OCI_Subscription *sub
);

OCI_SYM_LOCAL OCI_Subscription * OcilibSubscriptionCreate
(
    OCI_Connection      *con,
    const OCI_Char      *name,
    OCI_SubscriptionType type,
    OCI_NotifyHandler    handler,
    void                *ctx,
    OCI_SubscriptionMode mode,
    OCI_UInt32           timeout
);

OCI_SYM_LOCAL OCI_Boolean OcilibSubscriptionUnregister
(
    OCI_Subscription *sub
);

OCI_SYM_LOCAL OCI_Boolean OcilibSubscriptionAddStatement
(
    OCI_Subscription *sub,
    OCI_Statement    *stmt
);

OCI_SYM_LOCAL const OCI_Char * OcilibSubscriptionGetName
(
    OCI_Subscription *sub
);

OCI_SYM_LOCAL OCI_UInt32 OcilibSubscriptionGetPort
(
    OCI_Subscription *sub
);

OCI_SYM_LOCAL OCI_UInt32 OcilibSubscriptionGetTimeout
(
    OCI_Subscription *sub
);

OCI_SYM_LOCAL OCI_Connection * OcilibSubscriptionGetConnection
(
    OCI_Subscription *sub
);

#endif /* OCILIB_SUBSCRIPTION_H_INCLUDED */
