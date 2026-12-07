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
    namespace detail
    {
        template<class T>
        struct IsOptional : std::false_type {};

        template<class T>
        struct IsOptional<std::optional<T> > : std::true_type {};

        template<class T>
        inline constexpr bool IsOptionalV = IsOptional<T>::value;

        template<class T>
        struct OptionalValue { typedef T type; };

        template<class T>
        struct OptionalValue<std::optional<T> > { typedef T type; };

        template<class T>
        using OptionalValueT = typename OptionalValue<T>::type;

        template<class T, class TRow>
        T RowAsValue(const TRow& row, UInt32 index)
        {
            if constexpr (IsOptionalV<T>)
            {
                return row.template GetOptional<OptionalValueT<T> >(index);
            }
            else
            {
                return row.template Get<T>(index);
            }
        }

        template<class TRow, class Tuple, size_t... I>
        Tuple RowAsImpl(const TRow& row, std::index_sequence<I...>)
        {
            return Tuple(RowAsValue<std::tuple_element_t<I, Tuple> >(row, static_cast<UInt32>(I))...);
        }
    }

    inline Row::Row(Resultset* resultset)
        : _rs(resultset)
    {
    }

    template<class T>
    inline T Row::Get(UInt32 index) const
    {
        return _rs->Get<T>(index);
    }

    template<class T>
    inline T Row::Get(StringArg name) const
    {
        return _rs->Get<T>(name);
    }

    template<class T>
    inline std::optional<T> Row::GetOptional(UInt32 index) const
    {
        return _rs->GetOptional<T>(index);
    }

    template<class T>
    inline std::optional<T> Row::GetOptional(StringArg name) const
    {
        return _rs->GetOptional<T>(name);
    }

    template<class ... T>
    inline std::tuple<T...> Row::As() const
    {
        return detail::RowAsImpl<Row, std::tuple<T...> >(*this, std::index_sequence_for<T...>());
    }
}
