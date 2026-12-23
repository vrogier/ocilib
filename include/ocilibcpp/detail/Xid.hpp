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

#include <cstring>
#include <stdexcept>

#include "ocilibcpp/types.hpp"

namespace ocilib
{

    inline Xid::Xid()
    {
        _value.formatID     = -1;
        _value.gtrid_length = 0;
        _value.bqual_length = 0;
        std::memset(_value.data, 0, sizeof(_value.data));
    }

    inline Xid::Xid(long formatId, const Raw& gtrid, const Raw& bqual)
    {
        if (gtrid.size() + bqual.size() > sizeof(_value.data))
        {
            throw std::length_error("Xid gtrid and bqual do not fit in the 128-byte XA data buffer");
        }

        _value.formatID     = formatId;
        _value.gtrid_length = static_cast<long>(gtrid.size());
        _value.bqual_length = static_cast<long>(bqual.size());
        std::memset(_value.data, 0, sizeof(_value.data));
        std::memcpy(_value.data, gtrid.data(), gtrid.size());
        std::memcpy(_value.data + gtrid.size(), bqual.data(), bqual.size());
    }

    inline long Xid::FormatID() const
    {
        return _value.formatID;
    }

    inline Raw Xid::Gtrid() const
    {
        const auto* first = reinterpret_cast<const unsigned char*>(_value.data);

        return Raw(first, first + _value.gtrid_length);
    }

    inline Raw Xid::Bqual() const
    {
        const auto* first = reinterpret_cast<const unsigned char*>(_value.data) + _value.gtrid_length;

        return Raw(first, first + _value.bqual_length);
    }

    inline bool Xid::IsNull() const
    {
        return _value.formatID == -1;
    }

    inline const OCI_XID* Xid::Native() const
    {
        return IsNull() ? nullptr : &_value;
    }

}
