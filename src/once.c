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

#include "once.h"

/* --------------------------------------------------------------------------------------------- *
 * OcilibOnceRun
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibOnceRun
(
    OCI_Once *flag,
    void    (*func)
    (
        void
    )
)
{
    OCI_Boolean success = FALSE;

#if defined(OCILIB_C11_THREADS)

    /* C11 call_once is void: completion is the success signal */

    call_once(flag, func);

    success = TRUE;

#else

    success = (0 == pthread_once(flag, func));

#endif

    return success;
}
