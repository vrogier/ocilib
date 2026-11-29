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

    inline Pool::Pool()
    {

    }

    inline Pool::Pool(const AuthInfo& auth, const String& db, Pool::PoolType poolType, UInt32 minSize, UInt32 maxSize,UInt32 increment)
    {
        Open(auth, db, poolType, minSize, maxSize, increment);
    }

    inline void Pool::Open(const AuthInfo& auth, const String& db, Pool::PoolType poolType, UInt32 minSize,UInt32 maxSize, UInt32 increment)
    {
        Release();

        AcquireAllocatedWithNotification
        (
            core::Check
            (
                OCI_PoolCreate(auth, db.c_str(), poolType, minSize, maxSize, increment)
            ),
            auth.GetParent(),
            OnFreeSmartHandle
        );

        /* the token renewal callback is owned by the authentication object:
           keep it alive for the pool lifetime */

        GetHandleControl()->SetExtraInfos(core::OnAllocate(new AuthInfo(auth)));
    }

    inline void Pool::OnFreeSmartHandle(core::Handle* smartHandle)
    {
        if (smartHandle)
        {
            auto* auth = static_cast<AuthInfo*>(smartHandle->GetExtraInfos());

            smartHandle->SetExtraInfos(nullptr);

            delete core::OnDeallocate(auth);
        }
    }

    inline void Pool::Close()
    {
        Release();
    }

    inline Connection Pool::GetConnection(const String& sessionTag)
    {
        return Connection(core::Check(OCI_PoolGetConnection(*this, sessionTag.c_str(), nullptr)), GetHandle(), true);
    }

    inline Connection Pool::GetConnection(const String& sessionTag, const AuthInfo& auth)
    {
        return Connection(core::Check(OCI_PoolGetConnection(*this, sessionTag.c_str(), auth)), GetHandle(), true);
    }

    inline UInt32 Pool::GetTimeout() const
    {
        return core::Check(OCI_PoolGetTimeout(*this));
    }

    inline Pool& Pool::SetTimeout(UInt32 value)
    {
        core::Check(OCI_PoolSetTimeout(*this, value));
        return *this;
    }

    inline bool Pool::GetNoWait() const
    {
        return (core::Check(OCI_PoolGetNoWait(*this)) == TRUE);
    }

    inline Pool& Pool::SetNoWait(bool value)
    {
        core::Check(OCI_PoolSetNoWait(*this, value));
        return *this;
    }

    inline UInt32 Pool::GetBusyConnectionsCount() const
    {
        return core::Check(OCI_PoolGetBusyCount(*this));
    }

    inline UInt32 Pool::GetOpenedConnectionsCount() const
    {
        return core::Check(OCI_PoolGetOpenedCount(*this));
    }

    inline UInt32 Pool::GetMinSize() const
    {
        return core::Check(OCI_PoolGetMin(*this));
    }

    inline UInt32 Pool::GetMaxSize() const
    {
        return core::Check(OCI_PoolGetMax(*this));
    }

    inline UInt32 Pool::GetIncrement() const
    {
        return core::Check(OCI_PoolGetIncrement(*this));
    }

    inline UInt32 Pool::GetStatementCacheSize() const
    {
        return core::Check(OCI_PoolGetStatementCacheSize(*this));
    }

    inline Pool& Pool::SetStatementCacheSize(UInt32 value)
    {
        core::Check(OCI_PoolSetStatementCacheSize(*this, value));
        return *this;
    }

}
