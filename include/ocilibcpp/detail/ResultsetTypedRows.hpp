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

    template<class ... T>
    inline ResultsetTypedRows<T...>::Iterator::Iterator(const RowIterator& it)
        : _it(it)
    {
    }

    template<class ... T>
    inline typename ResultsetTypedRows<T...>::Iterator::value_type ResultsetTypedRows<T...>::Iterator::operator * () const
    {
        if (_snapshot.has_value())
        {
            return *_snapshot;
        }

        return _it.operator*().As<T...>();
    }

    template<class ... T>
    inline typename ResultsetTypedRows<T...>::Iterator& ResultsetTypedRows<T...>::Iterator::operator ++ ()
    {
        ++_it;
        _snapshot.reset();
        return *this;
    }

    template<class ... T>
    inline typename ResultsetTypedRows<T...>::Iterator ResultsetTypedRows<T...>::Iterator::operator ++ (int)
    {
        Iterator tmp(*this);
        tmp._snapshot.emplace(this->operator*());
        ++*this;
        return tmp;
    }

    template<class ... T>
    inline bool ResultsetTypedRows<T...>::Iterator::operator == (const Iterator& other) const
    {
        return _it == other._it;
    }

    template<class ... T>
    inline bool ResultsetTypedRows<T...>::Iterator::operator != (const Iterator& other) const
    {
        return _it != other._it;
    }

    template<class ... T>
    inline typename ResultsetTypedRows<T...>::Iterator ResultsetTypedRows<T...>::begin()
    {
        return Iterator(_rows.begin());
    }

    template<class ... T>
    inline typename ResultsetTypedRows<T...>::Iterator ResultsetTypedRows<T...>::end()
    {
        return Iterator(_rows.end());
    }

    template<class ... T>
    inline ResultsetTypedRows<T...>::ResultsetTypedRows(Resultset* resultset)
        : _rows(resultset)
    {
    }

}
