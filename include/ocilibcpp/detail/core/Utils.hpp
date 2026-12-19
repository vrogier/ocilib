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

#include "ocilibcpp/core.hpp"

namespace ocilib
{
    namespace core
    {
        template<class T>
        static T* OnAllocate(T* address, [[maybe_unused]] Size count = 1)
        {
#ifdef OCILIBPP_DEBUG_MEMORY_ENABLED
            GetMemoryDebugInfo().OnAllocate(address, count);
#endif

            return address;
        }

        template<class T>
        static T* OnDeallocate(T* address)
        {
#ifdef OCILIBPP_DEBUG_MEMORY_ENABLED
            GetMemoryDebugInfo().OnDeallocate(address);
#endif

            return address;
        }

        template<class T>
        T Check(T result)
        {
            OCI_Error* err = OCI_GetLastError();

            if (NULL != err)
            {
                throw Exception(err);
            }

            return result;
        }

        inline String MakeString(const OCI_Char* result, Int32 size)
        {
            return result ? (size >= 0 ? String(result, result + size) : String(result)) : String();
        }

        template<class F>
        String GetText(F&& func, Int32 maxLength)
        {
            /* a known maximum length presizes the result and skips the length
               query, which renders the whole value just like the fill call */
            Size length = maxLength < 0 ? 0 : static_cast<Size>(maxLength);

            if (maxLength < 0)
            {
                Check(func(static_cast<OCI_Char*>(nullptr), &length));
            }

            String result(length + 1, OCI_Char{});

            if (length > 0)
            {
                Size capacity = length + 1;

                Check(func(result.data(), &capacity));

                result.resize(capacity);
            }
            else
            {
                result.clear();
            }

            return result;
        }

        inline Raw MakeRaw(const void* result, UInt32 size)
        {
            const unsigned char* ptr = static_cast<const unsigned char*>(result);

            return (ptr && size > 0 ? Raw(ptr, ptr + size) : Raw());
        }

        inline UInt32 ComputeCharMaxSize(Environment::CharsetMode charsetMode)
        {
            const Int32 UTF8_BytesPerChar = 4;

            UInt32 res = sizeof(String::value_type);

            if (charsetMode == Environment::CharsetMbcs)
            {
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable: 4996)
#endif
                char* str = getenv("NLS_LANG");

#ifdef _MSC_VER
#pragma warning(pop)
#endif

                if (str)
                {
                    std::string nlsLang = str;

                    std::transform(nlsLang.begin(), nlsLang.end(), nlsLang.begin(),
                                   [](char c) {
                                       return static_cast<std::string::value_type>(toupper(c));
                                   });

                    if (String::npos != nlsLang.find("UTF8"))
                    {
                        res = UTF8_BytesPerChar;
                    }
                }
            }

            return res;
        }
    }
}
