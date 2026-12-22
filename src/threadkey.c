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

#include "threadkey.h"

/* --------------------------------------------------------------------------------------------- *
 * OcilibThreadKeyCreate
 * --------------------------------------------------------------------------------------------- */

OCI_ThreadKey * OcilibThreadKeyCreate
(
    OCI_ThreadKeyDestructor dtor
)
{
    OCI_ThreadKey *key = (OCI_ThreadKey *) calloc(1, sizeof(OCI_ThreadKey));

    if (NULL != key)
    {
        OCI_Boolean success = FALSE;

#if defined(OCILIB_C11_THREADS)

        success = (thrd_success == tss_create(&key->handle, dtor));

#else

        success = (0 == pthread_key_create(&key->handle, dtor));

#endif

        if (!success)
        {
            free(key);

            key = NULL;
        }
    }

    return key;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibThreadKeyFree
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibThreadKeyFree
(
    OCI_ThreadKey *key
)
{
    OCI_Boolean success = FALSE;

    if (NULL != key)
    {

#if defined(OCILIB_C11_THREADS)

        tss_delete(key->handle);

        success = TRUE;

#else

        success = (0 == pthread_key_delete(key->handle));

#endif

        free(key);
    }

    return success;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibThreadKeyGet
 * --------------------------------------------------------------------------------------------- */

void * OcilibThreadKeyGet
(
    OCI_ThreadKey *key
)
{
    void *value = NULL;

#if defined(OCILIB_C11_THREADS)

    value = tss_get(key->handle);

#else

    value = pthread_getspecific(key->handle);

#endif

    return value;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibThreadKeySet
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibThreadKeySet
(
    OCI_ThreadKey *key,
    void          *value
)
{
    OCI_Boolean success = FALSE;

#if defined(OCILIB_C11_THREADS)

    success = (thrd_success == tss_set(key->handle, value));

#else

    success = (0 == pthread_setspecific(key->handle, value));

#endif

    return success;
}
