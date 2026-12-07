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

#pragma once

#include "ocilibcpp/types.hpp"

namespace ocilib
{

    inline TokenRenewal::TokenRenewal(OCI_AuthTokenRenewal& carrier)
        : _carrier(carrier)
    {
    }

    inline TokenRenewal& TokenRenewal::SetToken(StringArg token)
    {
        /* Ownership: retained copy — the carrier owns this member string;
           the underlying C structure borrows it until the library copies it
           when the callback returns */

        _token = token;
        _carrier.token = _token.c_str();
        _carrier.token_size = 0;

        return *this;
    }

    inline TokenRenewal& TokenRenewal::SetIAMPrivateKey(StringArg iamPrivateKey)
    {
        _iamPrivateKey = iamPrivateKey;
        _carrier.iam_private_key = _iamPrivateKey.c_str();
        _carrier.iam_private_key_size = 0;

        return *this;
    }

}
