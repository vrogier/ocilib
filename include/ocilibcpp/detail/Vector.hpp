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

#include <algorithm>

namespace ocilib
{
    namespace support
    {
        template<class T> struct VectorFormatResolver {};

        template<> struct VectorFormatResolver<char> { enum { Value = Vector::Int8 }; };
        template<> struct VectorFormatResolver<Float> { enum { Value = Vector::Float32 }; };
        template<> struct VectorFormatResolver<Double> { enum { Value = Vector::Float64 }; };
        template<> struct VectorFormatResolver<unsigned char> { enum { Value = Vector::Binary }; };
    }

    inline Vector::Vector()
    {

    }

    inline Vector::Vector(const Environment& env)
    {
        AcquireAllocated
        (
            core::Check(OCI_VectorCreate(env.GetHandle())),
            env.GetEnvironmentHandle()
        );
    }

    inline Vector::Vector(const Vector& other)
    {
        *this = other;
    }

    inline Vector& Vector::operator= (const Vector& other)
    {
        return CopyInstance(*this, other);
    }

    inline Vector Vector::Clone() const
    {
        return CloneInstance<Vector>(*this);
    }

    inline Vector::Vector(OCI_Vector *pVector, core::Handle *parent)
    {
        AcquireTransient(pVector, parent);
    }

    template<class T, core::SupportedVectorNumericT<T>*>
    Vector& Vector::Set(const std::vector<T>& values)
    {
        UInt32 dimensions = static_cast<UInt32>(values.size());

        if constexpr (std::is_same<T, unsigned char>::value)
        {
            /* binary input vectors contain packed bytes, eight dimensions per byte */
            dimensions *= 8u;
        }

        core::Check(OCI_VectorSetValues(*this, support::VectorFormatResolver<T>::Value, dimensions,
                                        static_cast<const void*>(values.data())));
        return *this;
    }

    template<class T, core::SupportedVectorNumericT<T>*>
    std::vector<T> Vector::Get()
    {
        std::vector<T> values;
        values.resize(static_cast<Size>(core::Check(OCI_VectorGetValuesSize(*this)) / sizeof(T)));

        core::Check(OCI_VectorGetValues(*this, values.data()));

        return values;
    }

    inline bool Vector::IsSparse()
    {
        return (core::Check(OCI_VectorIsSparse(*this)) == TRUE);
    }

    template<class T, core::SupportedVectorNumericT<T>*>
    Vector& Vector::SetSparse(const std::vector<UInt32>& indices, const std::vector<T>& values, UInt32 dimensions)
    {
        const UInt32 count = static_cast<UInt32>((std::min)(indices.size(), values.size()));

        core::Check(OCI_VectorSetSparseValues(*this, support::VectorFormatResolver<T>::Value, dimensions,
                                              count,
                                              indices.data(),
                                              static_cast<const void*>(values.data())));
        return *this;
    }

    template<class T, core::SupportedVectorNumericT<T>*>
    void Vector::GetSparse(std::vector<UInt32>& indices, std::vector<T>& values)
    {
        UInt32 count = GetDimensionCount();

        indices.resize(static_cast<Size>(count));
        values.resize(static_cast<Size>(count));

        core::Check(OCI_VectorGetSparseValues(*this, indices.data(), values.data(), &count));

        indices.resize(static_cast<Size>(count));
        values.resize(static_cast<Size>(count));
    }

    inline UInt32 Vector::GetDimensionCount()
    {
        UInt32 dimensions{};
        UInt32 format{};

        core::Check(OCI_VectorGetInfo(*this, &format, &dimensions));

        return dimensions;
    }

    inline Vector::VectorFormat Vector::GetFormat()
    {
        UInt32 dimensions{};
        UInt32 format{};

        core::Check(OCI_VectorGetInfo(*this, &format, &dimensions));

        return VectorFormat(static_cast<VectorFormat::Type>(format));
    };

    inline Vector& Vector::FromString(StringArg str, VectorFormat format, UInt32 dimensions)
    {
        core::Check(OCI_VectorFromText(*this, str.c_str(), static_cast<UInt32>(str.size()), format, dimensions));
        return *this;
    }

    inline String Vector::ToString() const
    {
        if (!IsNull())
        {
            return core::GetText([this](OCI_Char* buffer, Size* length)
                                 {
                                     return OCI_VectorToText(*this, buffer, length);
                                 });
        }

        return OCI_STRING_NULL;
    }

}