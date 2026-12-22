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

#include "atomic.h"

/* -----------------------------------------------------------------------------------------------
 * Internal atomic primitives.
 *
 * One implementation per compiler family, selection at compile time: 
 * - GCC and Clang use the __atomic builtins
 * - MSVC the intrinsic volatile forms
 * - other compilers fall back to a plain mutex. 
 * --------------------------------------------------------------------------------------------- */

#if defined(__GNUC__) || defined(__clang__)

/* --------------------------------------------------------------------------------------------- *
 * OcilibAtomicLoad (GCC/Clang)
 * --------------------------------------------------------------------------------------------- */

void * OcilibAtomicLoad
(
    void **ptr
)
{
    return __atomic_load_n(ptr, __ATOMIC_RELAXED);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibAtomicStore (GCC/Clang)
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibAtomicStore
(
    void **ptr,
    void  *value
)
{
    __atomic_store_n(ptr, value, __ATOMIC_RELAXED);

    return TRUE;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibAtomicCompareExchange (GCC/Clang)
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibAtomicCompareExchange
(
    void **ptr,
    void **expected,
    void  *desired
)
{
    return __atomic_compare_exchange_n(ptr, expected, desired, 0, __ATOMIC_RELAXED, __ATOMIC_RELAXED);
}

#elif defined(_MSC_VER)

#include <intrin.h>

/* --------------------------------------------------------------------------------------------- *
 * OcilibAtomicLoad (MSVC)
 * --------------------------------------------------------------------------------------------- */

void * OcilibAtomicLoad
(
    void **ptr
)
{
#if defined(_WIN64)

    return (void *) (size_t) __iso_volatile_load64((const volatile __int64 *) ptr);

#else

    return (void *) (size_t) __iso_volatile_load32((const volatile __int32 *) ptr);

#endif
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibAtomicStore (MSVC)
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibAtomicStore
(
    void **ptr,
    void  *value
)
{
#if defined(_WIN64)

    __iso_volatile_store64((volatile __int64 *) ptr, (__int64) (size_t) value);

#else

    __iso_volatile_store32((volatile __int32 *) ptr, (__int32) (size_t) value);

#endif

    return TRUE;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibAtomicCompareExchange (MSVC)
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibAtomicCompareExchange
(
    void **ptr,
    void **expected,
    void  *desired
)
{
    void *initial = _InterlockedCompareExchangePointer((void * volatile *) ptr, desired, *expected);

    const OCI_Boolean exchanged = (initial == *expected);

    if (!exchanged)
    {
        *expected = initial;
    }

    return exchanged;
}

#else

/* mutex fallback for compilers without the atomic intrinsics */

#include "types.h"
#include "mutex.h"
#include "once.h"

static OCI_Mutex *OcilibAtomicFallbackMutex;
static OCI_Once  OcilibAtomicFallbackOnce = OCI_ONCE_INIT;

/* --------------------------------------------------------------------------------------------- *
 * OcilibAtomicFallbackInit
 * --------------------------------------------------------------------------------------------- */

static void OcilibAtomicFallbackInit
(
    void
)
{
    /* allocation failure leaves the mutex NULL permanently (the once flag is consumed
       regardless): the operations then run unsynchronized rather than crashing - a
       degraded fallback for a process already failing allocations */

    OcilibAtomicFallbackMutex = OcilibMutexCreate(FALSE);
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibAtomicLoad (mutex fallback)
 * --------------------------------------------------------------------------------------------- */

void * OcilibAtomicLoad
(
    void **ptr
)
{
    void *value = NULL;

    OcilibOnceRun(&OcilibAtomicFallbackOnce, OcilibAtomicFallbackInit);
    if (NULL != OcilibAtomicFallbackMutex)
    {
        OcilibMutexLock(OcilibAtomicFallbackMutex);
    }

    value = *ptr;

    if (NULL != OcilibAtomicFallbackMutex)
    {
        OcilibMutexUnlock(OcilibAtomicFallbackMutex);
    }

    return value;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibAtomicStore (mutex fallback)
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibAtomicStore
(
    void **ptr,
    void  *value
)
{
    OcilibOnceRun(&OcilibAtomicFallbackOnce, OcilibAtomicFallbackInit);
    if (NULL != OcilibAtomicFallbackMutex)
    {
        OcilibMutexLock(OcilibAtomicFallbackMutex);
    }

    *ptr = value;

    if (NULL != OcilibAtomicFallbackMutex)
    {
        OcilibMutexUnlock(OcilibAtomicFallbackMutex);
    }

    return TRUE;
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibAtomicCompareExchange (mutex fallback)
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibAtomicCompareExchange
(
    void **ptr,
    void **expected,
    void  *desired
)
{
    OCI_Boolean exchanged = FALSE;

    OcilibOnceRun(&OcilibAtomicFallbackOnce, OcilibAtomicFallbackInit);
    if (NULL != OcilibAtomicFallbackMutex)
    {
        OcilibMutexLock(OcilibAtomicFallbackMutex);
    }

    exchanged = (*ptr == *expected);

    if (exchanged)
    {
        *ptr = desired;
    }
    else
    {
        *expected = *ptr;
    }

    if (NULL != OcilibAtomicFallbackMutex)
    {
        OcilibMutexUnlock(OcilibAtomicFallbackMutex);
    }

    return exchanged;
}

#endif
