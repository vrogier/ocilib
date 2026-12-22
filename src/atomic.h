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

/*
 * Small internal atomic surface used where ownership teardown can race with
 * thread-local diagnostic state; compiler intrinsics keep it lock-free on the
 * supported mainstream targets, with a mutex fallback for the others.
 * Pointer-only surface: if integer variants are ever needed they get suffixed
 * names then. All operations have relaxed semantics - atomicity is required,
 * not ordering. Load returns the value; store and compare-exchange return
 * OCI_Boolean per the library-wide no-void rule - for a plain store, TRUE
 * means completion (a store has no failure channel on any platform).
 *
 * OcilibAtomicCompareExchange is a compare-and-swap, NOT an unconditional
 * exchange: it stores desired only when *ptr still equals *expected (the
 * current value is written back into *expected on failure). This conditional
 * semantics is load-bearing for the error-environment teardown walk - an
 * unconditional store would clobber links re-stamped to a newer environment.
 */

#ifndef OCILIB_ATOMIC_H_INCLUDED
#define OCILIB_ATOMIC_H_INCLUDED

#include "ocilibc/types.h"

OCI_SYM_LOCAL void * OcilibAtomicLoad
(
    void **ptr
);

OCI_SYM_LOCAL OCI_Boolean OcilibAtomicStore
(
    void **ptr,
    void  *value
);

OCI_SYM_LOCAL OCI_Boolean OcilibAtomicCompareExchange
(
    void **ptr,
    void **expected,
    void  *desired
);

#endif /* OCILIB_ATOMIC_H_INCLUDED */
