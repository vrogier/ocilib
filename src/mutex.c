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

#include "mutex.h"

/* --------------------------------------------------------------------------------------------- *
 * OcilibMutexCreate
 * --------------------------------------------------------------------------------------------- */

OCI_Mutex * OcilibMutexCreate
(
    OCI_Boolean recursive
)
{
    OCI_Mutex *mutex = (OCI_Mutex *) calloc(1, sizeof(OCI_Mutex));

    if (NULL != mutex)
    {
        OCI_Boolean success = FALSE;

#if defined(OCILIB_C11_THREADS)

        success = (thrd_success == mtx_init(&mutex->handle, recursive ? mtx_recursive : mtx_plain));

#else

        pthread_mutexattr_t attr;

        if (0 == pthread_mutexattr_init(&attr))
        {
            if (0 == pthread_mutexattr_settype(&attr, recursive ? PTHREAD_MUTEX_RECURSIVE
                                                                : PTHREAD_MUTEX_NORMAL))
            {
                success = (0 == pthread_mutex_init(&mutex->handle, &attr));
            }

            pthread_mutexattr_destroy(&attr);
        }

#endif

        if (!success)
        {
            free(mutex);

            mutex = NULL;
        }
    }

    return mutex;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibMutexFree
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibMutexFree
(
    OCI_Mutex *mutex
)
{
    OCI_Boolean success = FALSE;

    if (NULL != mutex)
    {

#if defined(OCILIB_C11_THREADS)

        mtx_destroy(&mutex->handle);

        success = TRUE;

#else

        success = (0 == pthread_mutex_destroy(&mutex->handle));

#endif

        free(mutex);
    }

    return success;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibMutexLock
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibMutexLock
(
    OCI_Mutex *mutex
)
{
    OCI_Boolean success = FALSE;

#if defined(OCILIB_C11_THREADS)

    success = (thrd_success == mtx_lock(&mutex->handle));

#else

    success = (0 == pthread_mutex_lock(&mutex->handle));

#endif

    return success;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibMutexUnlock
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibMutexUnlock
(
    OCI_Mutex *mutex
)
{
    OCI_Boolean success = FALSE;

#if defined(OCILIB_C11_THREADS)

    success = (thrd_success == mtx_unlock(&mutex->handle));

#else

    success = (0 == pthread_mutex_unlock(&mutex->handle));

#endif

    return success;
}
