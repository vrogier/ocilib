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

    inline Subscription::Subscription()
    {

    }

    inline Subscription::Subscription(OCI_Subscription* pSubscription)
    {
        AcquireTransient(pSubscription, core::HandleStore::ResolveControl(OCI_HandleGetEnvironment(pSubscription)));
    }

    inline Subscription::Subscription(const Connection& connection, StringArg name, ChangeTypes changeTypes, NotifyHandlerProc handler, SubscriptionMode mode,
                                      UInt32 timeout)
    {
        Environment* env = Environment::GetInstance(connection.GetEnvironment());

        AcquireAllocatedWithNotification
        (
            core::Check
            (
                OCI_SubscriptionCreate
                (
                    connection, name.c_str(), changeTypes.GetValues(),
                    static_cast<OCI_NotifyHandler> (handler != nullptr ? Environment::NotifyHandler : nullptr),
                    env,
                    mode.GetValue(), timeout
                )
            ),
            env->GetEnvironmentHandle(),
            OnFreeHandle
        );

        env->SetUserCallback<Subscription::NotifyHandlerProc>(static_cast<OCI_Subscription*>(*this), std::move(handler));
    }

    inline void Subscription::OnFreeHandle(core::Handle* handle)
    {
        auto control = (handle->GetKind() == core::HandleKind::Subscription) ? static_cast<core::HandleControl<OCI_Subscription*>*>(handle) : nullptr;

        if (!control || !control->GetHandle())
        {
            return;
        }

        if (auto env = Environment::GetInstance(handle->GetEnvironment()))
        {
            env->SetUserCallback<Subscription::NotifyHandlerProc>(control->GetHandle(), nullptr);
        }
    }

    inline void Subscription::Watch(StringArg sql)
    {
        auto      connection = GetConnection();
        Statement st(core::Check(OCI_StatementCreate(connection)), connection.GetHandle());

        st.Execute(sql);

        core::Check(OCI_SubscriptionAddStatement(*this, st));
    }

    inline String Subscription::GetName() const
    {
        return core::MakeString(core::Check(OCI_SubscriptionGetName(*this)));
    }

    inline UInt32 Subscription::GetTimeout() const
    {
        return core::Check(OCI_SubscriptionGetTimeout(*this));
    }

    inline Connection Subscription::GetConnection() const
    {
        OCI_Connection* connection = core::Check(OCI_SubscriptionGetConnection(*this));

        return Connection(connection, core::HandleStore::ResolveControl(connection), false);
    }

}
