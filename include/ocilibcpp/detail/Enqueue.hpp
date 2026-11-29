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

    inline Enqueue::Enqueue(const TypeInfo &typeInfo, const String& queueName)
    {
        auto connection = typeInfo.GetConnection();

        AcquireAllocated
        (
            core::Check(OCI_EnqueueCreate(typeInfo, queueName.c_str())),
            connection.GetHandle()
        );
    }

    inline void Enqueue::Put(const Message &message)
    {
        core::Check(OCI_EnqueuePut(*this, message));
    }

    inline Enqueue::EnqueueVisibility Enqueue::GetVisibility() const
    {
        return EnqueueVisibility(static_cast<EnqueueVisibility::Type>(core::Check(OCI_EnqueueGetVisibility(*this))));
    }

    inline Enqueue& Enqueue::SetVisibility(EnqueueVisibility value)
    {
        core::Check(OCI_EnqueueSetVisibility(*this, value));
        return *this;
    }

    inline Enqueue::EnqueueMode Enqueue::GetMode() const
    {
        return EnqueueMode(static_cast<EnqueueMode::Type>(core::Check(OCI_EnqueueGetSequenceDeviation(*this))));
    }

    inline Enqueue& Enqueue::SetMode(EnqueueMode value)
    {
        core::Check(OCI_EnqueueSetSequenceDeviation(*this, value));
        return *this;
    }

    inline Raw Enqueue::GetRelativeMsgID() const
    {
        UInt32 size = OCI_SIZE_BUFFER;

        std::vector<unsigned char> buffer(static_cast<Size>(size + 1));

        core::Check(OCI_EnqueueGetRelativeMsgID(*this, static_cast<AnyPointer>(buffer.data()), &size));

        return core::MakeRaw(buffer.data(), size);
    }

    inline Enqueue& Enqueue::SetRelativeMsgID(const Raw &value)
    {
        const AnyPointer data = value.empty() ? nullptr : static_cast<AnyPointer>(const_cast<Raw::value_type*>(&value[0]));

        core::Check(OCI_EnqueueSetRelativeMsgID(*this, data, static_cast<UInt32>(value.size())));
        return *this;
    }

}
