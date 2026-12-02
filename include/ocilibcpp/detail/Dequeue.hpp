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

#include <algorithm>

#include "ocilibcpp/types.hpp"

namespace ocilib
{

    inline Dequeue::Dequeue(const TypeInfo &typeInfo, const String& queueName)
    {
        auto connection = typeInfo.GetConnection();

        AcquireAllocated
        (
            core::Check(OCI_DequeueCreate(typeInfo, queueName.c_str())),
            connection.GetHandle()
        );
    }

    inline Dequeue::Dequeue(OCI_Dequeue *pDequeue, core::Handle* parent)
    {
        AcquireTransient(pDequeue,parent);
    }

    inline Message Dequeue::Get()
    {
        return Message(core::Check(OCI_DequeueGet(*this)), nullptr);
    }

    inline Agent Dequeue::Listen(Int32 timeout)
    {
        return Agent(core::Check(OCI_DequeueListen(*this, timeout)), nullptr);
    }

    inline String Dequeue::GetConsumer() const
    {
        return core::MakeString(core::Check(OCI_DequeueGetConsumer(*this)));
    }

    inline Dequeue& Dequeue::SetConsumer(const String& value)
    {
        core::Check(OCI_DequeueSetConsumer(*this, value.c_str()));
        return *this;
    }

    inline String Dequeue::GetCorrelation() const
    {
        return core::MakeString(core::Check(OCI_DequeueGetCorrelation(*this)));
    }

    inline Dequeue& Dequeue::SetCorrelation(const String& value)
    {
        core::Check(OCI_DequeueSetCorrelation(*this, value.c_str()));
        return *this;
    }

    inline Raw Dequeue::GetRelativeMsgID() const
    {
        UInt32 size = OCI_SIZE_BUFFER;

        std::vector<unsigned char> buffer(static_cast<Size>(size + 1));

        core::Check(OCI_DequeueGetRelativeMsgID(*this, static_cast<AnyPointer>(buffer.data()), &size));

        return core::MakeRaw(buffer.data(), size);
    }

    inline Dequeue& Dequeue::SetRelativeMsgID(const Raw &value)
    {
        const AnyPointer data = value.empty() ? nullptr : static_cast<AnyPointer>(const_cast<Raw::value_type*>(&value[0]));

        core::Check(OCI_DequeueSetRelativeMsgID(*this, data, static_cast<UInt32>(value.size())));
        return *this;
    }

    inline Dequeue::DequeueVisibility Dequeue::GetVisibility() const
    {
        return DequeueVisibility(static_cast<DequeueVisibility::Type>(core::Check(OCI_DequeueGetVisibility(*this))));
    }

    inline Dequeue& Dequeue::SetVisibility(DequeueVisibility value)
    {
        core::Check(OCI_DequeueSetVisibility(*this, value));
        return *this;
    }

    inline Dequeue::DequeueMode Dequeue::GetMode() const
    {
        return DequeueMode(static_cast<DequeueMode::Type>(core::Check(OCI_DequeueGetMode(*this))));
    }

    inline Dequeue& Dequeue::SetMode(DequeueMode value)
    {
        core::Check(OCI_DequeueSetMode(*this, value));
        return *this;
    }

    inline Dequeue::NavigationMode Dequeue::GetNavigation() const
    {
        return NavigationMode(static_cast<NavigationMode::Type>(core::Check(OCI_DequeueGetNavigation(*this))));
    }

    inline Dequeue& Dequeue::SetNavigation(NavigationMode value)
    {
        core::Check(OCI_DequeueSetNavigation(*this, value));
        return *this;
    }

    inline Int32 Dequeue::GetWaitTime() const
    {
        return core::Check(OCI_DequeueGetWaitTime(*this));
    }

    inline Dequeue& Dequeue::SetWaitTime(Int32 value)
    {
        core::Check(OCI_DequeueSetWaitTime(*this, value));
        return *this;
    }

    inline Dequeue& Dequeue::SetAgents(std::vector<Agent> &agents)
    {
        const Size              size = agents.size();
        std::vector<OCI_Agent*> buffer(size);

        for (Size i = 0; i < size; ++i)
        {
            buffer[i] = static_cast<const Agent &>(agents[i]);
        }

        core::Check(OCI_DequeueSetAgentList(*this, buffer.data(), static_cast<UInt32>(size)));
        return *this;
    }

    inline void Dequeue::Subscribe(const Connection& connection, std::vector<Dequeue>& dequeues, UInt32 timeout, NotifyAQHandlerProc handler)
    {
        const Size                size = dequeues.size();
        std::vector<OCI_Dequeue*> handles(size);

        std::transform(dequeues.begin(), dequeues.end(), handles.begin(),
                       [](Dequeue& dequeue) {
                           return static_cast<OCI_Dequeue*>(dequeue);
                       });

        Environment* cpp_env = Environment::GetInstance(connection.GetEnvironment());

        std::vector<NotifyAQHandlerProc> previous_handlers(size);

        for (Size i = 0; i < size; ++i)
        {
            auto previous = cpp_env->GetUserCallback<NotifyAQHandlerProc>(handles[i]);

            if (const auto target = previous.target<NotifyAQHandlerProc>())
            {
                previous_handlers[i] = *target;
            }
        }

        for (auto handle : handles)
        {
            cpp_env->SetUserCallback<NotifyAQHandlerProc>(handle, handler);
        }

        try
        {
            core::Check(OCI_DequeueSubscribe(connection, handles.data(), static_cast<UInt32>(size), timeout,
                                             static_cast<OCI_AQNotifyHandler>(handler != nullptr ? Environment::NotifyHandlerAQ : nullptr)));
        }
        catch (...)
        {
            for (Size i = 0; i < size; ++i)
            {
                cpp_env->SetUserCallback<NotifyAQHandlerProc>(handles[i], previous_handlers[i]);
            }

            throw;
        }
    }

    inline void Dequeue::Unsubscribe()
    {
        core::Check(OCI_DequeueUnsubscribe(*this));

        Environment* env = Environment::GetInstance(GetEnvironment());

        env->SetUserCallback<NotifyAQHandlerProc>(static_cast<OCI_Dequeue*>(*this), nullptr);
    }

}
