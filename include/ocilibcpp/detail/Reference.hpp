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

    inline Reference::Reference()
    {
    }

    inline Reference::Reference(const TypeInfo &typeInfo)
    {
        auto connection = typeInfo.GetConnection();
        AcquireAllocated
        (
            core::Check(OCI_ReferenceCreate(typeInfo)),
            connection.GetHandle()
        );
    }

    inline Reference::Reference(OCI_Reference *pRef, core::Handle *parent)
    {
        AcquireTransient(pRef, parent);
    }

    inline TypeInfo Reference::GetTypeInfo() const
    {
        OCI_TypeInfo* typeInfo = core::Check(OCI_ReferenceGetTypeInfo(*this));

        Connection connection
        (
            core::Check(OCI_TypeInfoGetConnection(typeInfo)),
            GetHandle(),
            false
        );

        return TypeInfo(typeInfo, connection.GetHandle());
    }

    inline Object Reference::GetObject() const
    {
        return Object(core::Check(OCI_ReferenceGetObject(*this)), GetHandle());
    }

    inline Reference& Reference::Assign(const Reference& src)
    {
        if (IsNull())
        {
            auto typeInfo = src.GetTypeInfo();
            auto connection = typeInfo.GetConnection();

            AcquireAllocated
            (
                core::Check(OCI_ReferenceCreate(typeInfo)),
                connection.GetHandle()
            );
        }

        core::Check(OCI_ReferenceAssign(*this, src));
        return *this;
    }

    inline bool Reference::IsReferenceNull() const
    {
        return (core::Check(OCI_ReferenceIsNull(*this)) == TRUE);
    }

    inline Reference& Reference::SetReferenceNull()
    {
        core::Check(OCI_ReferenceSetNull(*this));
        return *this;
    }

    inline String Reference::ToString() const
    {
        if (!IsNull())
        {
            const UInt32 size = core::Check(OCI_ReferenceGetHexSize(*this));

            String result;

            result.resize(static_cast<Size>(size));

            core::Check(OCI_ReferenceToText(*this, size, const_cast<OCI_Char*>(result.data())));

            return result;
        }

        return OCI_STRING_NULL;
    }

}
