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

#include "stringlist.h"

#include "exception.h"
#include "macros.h"
#include "memory.h"
#include "stringutils.h"

/* --------------------------------------------------------------------------------------------- *
 * OcilibStringListCreate
 * --------------------------------------------------------------------------------------------- */

OCI_StringList * OcilibStringListCreate
(
    OCI_Environment *env,
    OCI_Char      ** values,
    OCI_UInt32       count
)
{
    /* adopts the array in all cases: on failure the array is released here,
       so callers never have to care about ownership on their error path */

    OCI_StringList *list = (OCI_StringList *) OcilibMemoryAlloc(env, OCI_IPC_STRING_LIST,
                                                                sizeof(*list), 1, TRUE);

    if (NULL == list)
    {
        OcilibStringArrayFree(env, (const OCI_Char **) values, count);
        return NULL;
    }

    list->env    = env;
    list->htype  = OCI_IPC_STRING_LIST;
    list->values = values;
    list->count  = count;

    return list;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibStringListFree
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibStringListFree
(
    OCI_StringList *list
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_STRING_LIST, list
    );

    CHECK_PTR(OCI_IPC_STRING_LIST, list);

    OCI_Environment *env = list->env;

    OcilibStringArrayFree(env, (const OCI_Char **) list->values, list->count);
    OcilibMemoryFree(env, list);

    SET_SUCCESS();

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibStringListGetCount
 * --------------------------------------------------------------------------------------------- */

OCI_UInt32 OcilibStringListGetCount
(
    OCI_StringList *list
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_UInt32, 0,
        /* context */ OCI_IPC_STRING_LIST, list
    );

    CHECK_PTR(OCI_IPC_STRING_LIST, list);

    SET_RETVAL(list->count);

    EXIT_FUNC();
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibStringListGetItem
 * --------------------------------------------------------------------------------------------- */

const OCI_Char * OcilibStringListGetItem
(
    OCI_StringList *list,
    OCI_UInt32      index
)
{
    ENTER_FUNC
    (
        /* returns */ const OCI_Char*, NULL,
        /* context */ OCI_IPC_STRING_LIST, list
    );

    CHECK_PTR(OCI_IPC_STRING_LIST, list);

    if (index >= list->count)
    {
        THROW(OcilibExceptionOutOfBounds, (OCI_Int32) index);
    }

    SET_RETVAL(list->values[index]);

    EXIT_FUNC();
}
