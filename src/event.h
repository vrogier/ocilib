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

#ifndef OCILIB_EVENT_H_INCLUDED
#define OCILIB_EVENT_H_INCLUDED

#include "types.h"

OCI_SYM_LOCAL OCI_Boolean OcilibEventReset
(
    OCI_Event *evt
);

OCI_SYM_LOCAL OCI_EventType OcilibEventGetType
(
    OCI_Event * event
);

OCI_SYM_LOCAL OCI_EventOperation OcilibEventGetOperation
(
    OCI_Event * event
);

OCI_SYM_LOCAL const OCI_Char * OcilibEventGetDatabase
(
    OCI_Event * event
);

OCI_SYM_LOCAL const OCI_Char * OcilibEventGetObject
(
    OCI_Event * event
);

OCI_SYM_LOCAL const OCI_Char * OcilibEventGetRowid
(
    OCI_Event * event
);

OCI_SYM_LOCAL OCI_Subscription * OcilibEventGetSubscription
(
    OCI_Event * event
);

#endif /* OCILIB_EVENT_H_INCLUDED */
