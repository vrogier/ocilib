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

    inline AuthInfo::AuthInfo(const Environment& env)
    {
        AcquireAllocatedWithNotification
        (
            core::Check(OCI_AuthInfoCreate(env.GetHandle())),
            env.GetEnvironmentHandle(),
            OnFreeSmartHandle
        );
    }

    inline AuthInfo::AuthInfo(const Environment& env, const String& user, const String& password) : AuthInfo(env)
    {
        SetCredentials(user, password);
    }

    inline AuthInfo& AuthInfo::SetSessionMode(Environment::SessionFlags mode)
    {
        core::Check(OCI_AuthInfoSetSessionMode(*this, mode.GetValues()));
        return *this;
    }

    inline void AuthInfo::OnFreeSmartHandle(core::Handle* smartHandle)
    {
        if (smartHandle)
        {
            auto* callback = static_cast<TokenCallback*>(smartHandle->GetExtraInfos());

            smartHandle->SetExtraInfos(nullptr);

            delete core::OnDeallocate(callback);
        }
    }

    inline AuthInfo& AuthInfo::SetCredentials(const String& user, const String& password)
    {
        core::Check(OCI_AuthInfoSetCredentials(*this, user.c_str(), password.c_str()));
        return *this;
    }

    inline AuthInfo& AuthInfo::SetProxyClientName(const String& name)
    {
        core::Check(OCI_AuthInfoSetProxyClientName(*this, name.c_str()));
        return *this;
    }

    inline AuthInfo& AuthInfo::SetProxyDistinguishedName(const String& name)
    {
        core::Check(OCI_AuthInfoSetProxyDistinguishedName(*this, name.c_str()));
        return *this;
    }

    inline AuthInfo& AuthInfo::SetProxyCertificate(const unsigned char* data, UInt32 size)
    {
        core::Check(OCI_AuthInfoSetProxyCertificate(*this, data, size));
        return *this;
    }

    inline AuthInfo& AuthInfo::SetProxyInitialRoles(const std::vector<String>& roles)
    {
        std::vector<const OCI_Char*> ptrs;
        for (const auto& role : roles)
        {
            ptrs.push_back(role.c_str());
        }

        core::Check(OCI_AuthInfoSetProxyInitialRoles(*this, ptrs.data(), static_cast<OCI_UInt32>(ptrs.size())));
        return *this;
    }

    inline AuthInfo& AuthInfo::SetProxyConnection(const Connection& proxyConnection)
    {
        /* the proxy connection must outlive all client sessions derived from it */

        core::Check(OCI_AuthInfoSetProxyConnection(*this, proxyConnection));
        return *this;
    }

    inline AuthInfo& AuthInfo::SetShardingKeys(const ShardingKey& skey)
    {
        core::Check(OCI_AuthInfoSetShardingKeys(*this, skey, nullptr));
        return *this;
    }

    inline AuthInfo& AuthInfo::SetShardingKeys(const ShardingKey& skey, const ShardingKey& sskey)
    {
        core::Check(OCI_AuthInfoSetShardingKeys(*this, skey, sskey));
        return *this;
    }

    inline AuthInfo& AuthInfo::SetBearerToken(const String& token)
    {
        core::Check(OCI_AuthInfoSetBearerToken(*this, token.c_str()));
        return *this;
    }

    inline AuthInfo& AuthInfo::SetIAMToken(const String& token, const String& iamPrivateKey)
    {
        core::Check(OCI_AuthInfoSetIAMToken(*this, token.c_str(), iamPrivateKey.c_str()));
        return *this;
    }

    inline AuthInfo& AuthInfo::SetTokenCallback(TokenCallback callback)
    {
        /* the callback is stored in a heap object attached to the handle control block:
           its lifetime is exactly the underlying C handle lifetime, whatever happens
           to the C++ wrapper instances sharing it */

        TokenCallback* stored = static_cast<TokenCallback*>(GetHandleControl()->GetExtraInfos());

        if (nullptr == stored)
        {
            stored = core::OnAllocate(new TokenCallback());
            GetHandleControl()->SetExtraInfos(stored);
        }

        *stored = std::move(callback);

        if (*stored)
        {
            core::Check(OCI_AuthInfoSetTokenCallback(*this,
                                                     [](void* ctx, OCI_AuthTokenRenewal* renewal) -> OCI_Boolean
                                                     {
                                                         /* the user callback must never let an exception
                                                            propagate through the C library and OCI frames:
                                                            the unwind is undefined behavior across the C
                                                            boundary */

                                                         try
                                                         {
                                                             const TokenCallback* func = static_cast<TokenCallback*>(ctx);

                                                             if (nullptr == func || !*func)
                                                             {
                                                                 return FALSE;
                                                             }

                                                             TokenRenewal carrier(*renewal);

                                                             return (*func)(carrier) ? TRUE : FALSE;
                                                         }
                                                         catch (...)
                                                         {
                                                             return FALSE;
                                                         }
                                                     },
                                                     stored));
        }
        else
        {
            core::Check(OCI_AuthInfoSetTokenCallback(*this, nullptr, nullptr));
        }

        return *this;
    }

}
