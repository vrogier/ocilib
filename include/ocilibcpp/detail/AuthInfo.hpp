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
        AcquireAllocated
        (
            core::Check(OCI_AuthInfoCreate(env.GetHandle())),
            env.GetEnvironmentHandle()
        );
    }

    inline AuthInfo::AuthInfo(const Environment& env, const String& user, const String& password) : AuthInfo(env)
    {
        SetCredentials(user, password);
    }

    inline AuthInfo::AuthInfo(const AuthInfo& other)
    {
        if (!other.IsNull())
        {
            AcquireAllocated
            (
                core::Check(OCI_AuthInfoClone(other)),
                other.GetParent()
            );
        }
    }

    inline AuthInfo& AuthInfo::operator=(const AuthInfo& other)
    {
        if (this != &other)
        {
            AuthInfo copy(other);
            *this = std::move(copy);
        }

        return *this;
    }

    inline AuthInfo AuthInfo::Clone() const
    {
        return AuthInfo(*this);
    }

    inline AuthInfo& AuthInfo::SetSessionMode(Environment::SessionFlags mode)
    {
        core::Check(OCI_AuthInfoSetSessionMode(*this, mode.GetValues()));
        return *this;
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

    inline void AuthInfo::TokenCallbackHandler(void* ctx, OCI_AuthTokenRenewal* renewal)
    {
        const auto callback = reinterpret_cast<TokenCallbackProc>(ctx);

        TokenRenewal carrier(*renewal);

        callback(carrier);
    }

    inline AuthInfo& AuthInfo::SetTokenCallback(TokenCallbackProc callback)
    {
        core::Check(OCI_AuthInfoSetTokenCallback(*this,
                                                 nullptr != callback ? TokenCallbackHandler : nullptr,
                                                 reinterpret_cast<void*>(callback)));

        return *this;
    }

}
