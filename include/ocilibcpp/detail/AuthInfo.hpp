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

    inline AuthInfo::AuthInfo(const Environment& env, StringArg user, StringArg password) : AuthInfo(env)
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

            _tokenCallbackState = other._tokenCallbackState;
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

    inline AuthInfo& AuthInfo::SetCredentials(StringArg user, StringArg password)
    {
        core::Check(OCI_AuthInfoSetCredentials(*this, user.c_str(), password.c_str()));
        return *this;
    }

    inline AuthInfo& AuthInfo::SetProxyClientName(StringArg name)
    {
        core::Check(OCI_AuthInfoSetProxyClientName(*this, name.c_str()));
        return *this;
    }

    inline AuthInfo& AuthInfo::SetProxyDistinguishedName(StringArg name)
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
        std::vector<const OCI_Char*> ptrs(roles.size());

        std::transform(roles.begin(), roles.end(), ptrs.begin(),
                       [](const String& role) {
                           return role.c_str();
                       });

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

    inline AuthInfo& AuthInfo::SetBearerToken(StringArg token)
    {
        core::Check(OCI_AuthInfoSetBearerToken(*this, token.c_str()));
        return *this;
    }

    inline AuthInfo& AuthInfo::SetIAMToken(StringArg token, StringArg iamPrivateKey)
    {
        core::Check(OCI_AuthInfoSetIAMToken(*this, token.c_str(), iamPrivateKey.c_str()));
        return *this;
    }

    inline void AuthInfo::TokenCallbackHandler(void* ctx, OCI_AuthTokenRenewal* renewal)
    {
        const auto state = static_cast<TokenCallbackState*>(ctx);

        if (state && state->callback && renewal)
        {
            TokenRenewal carrier(*renewal);

            state->callback(carrier);
        }
    }

    inline AuthInfo::TokenCallbackStatePtr AuthInfo::GetTokenCallbackState() const
    {
        return _tokenCallbackState;
    }

    inline AuthInfo& AuthInfo::SetTokenCallback(TokenCallbackProc callback)
    {
        if (IsNull())
        {
            return *this;
        }

        TokenCallbackStatePtr state;

        if (callback)
        {
            state = std::make_shared<TokenCallbackState>();
            state->callback = std::move(callback);
        }

        core::Check(OCI_AuthInfoSetTokenCallback(*this, state ? TokenCallbackHandler : nullptr, state.get()));

        _tokenCallbackState = std::move(state);

        return *this;
    }

}
