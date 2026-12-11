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

#include <cstdlib>
#include <cwchar>

#include "ocilibcpp/types.hpp"

namespace ocilib
{
    inline Exception::Exception(OCI_Error *err) noexcept
        :
        _row(OCI_ErrorGetRow(err)),
        _type(static_cast<ExceptionType::Type>(OCI_ErrorGetType(err))),
        _category(static_cast<ExceptionCategory::Type>(OCI_ErrorGetCategory(err))),
        _code(OCI_ErrorGetCode(err))
    {
        OCI_Statement* pStatement = OCI_ErrorGetStatement(err);
        OCI_Connection* pConnection = OCI_ErrorGetConnection(err);

        _texts = CaptureTexts(OCI_ErrorGetMessage(err), OCI_ErrorGetString(err));

        /* must come last: resolving the handle store calls the C API, which
           resets the thread error object 'err' may point to */

        _statement = CaptureSource(pStatement);
        _connection = CaptureSource(pConnection);
    }

    inline std::shared_ptr<const Exception::Texts> Exception::CaptureTexts(const OCI_Char* message, const OCI_Char* fullMessage) noexcept
    {
        try
        {
            auto texts = std::make_shared<Texts>();

            if (message)
            {
                texts->message = message;
            }

            if (fullMessage)
            {
                texts->fullMessage = fullMessage;

#if !defined(OCI_CHARSET_MBCS)

                /* a wide character may need several bytes in the current locale */

                const Size bufferLength = texts->fullMessage.size() * static_cast<Size>(MB_CUR_MAX);

                texts->what.resize(bufferLength);

                const OCI_Char* ptr = fullMessage;

                mbstate_t mbs{};

    #if defined(_MSC_VER)
                __pragma(warning(disable : 4996))
    #endif

                const Size convLength = wcsrtombs(&texts->what[0], &ptr, bufferLength, &mbs);

    #if defined(_MSC_VER)
                __pragma(warning(default: 4996))
    #endif

                texts->what.resize((static_cast<Size>(-1) == convLength) ? 0 : convLength);

#endif
            }

            return texts;
        }
        catch (...)
        {
            return nullptr;
        }
    }

    template<class T>
    inline std::weak_ptr<core::HandleControl<T> > Exception::CaptureSource(T handle) noexcept
    {
        try
        {
            if (handle)
            {
                const Environment* env = Environment::GetInstance(OCI_HandleGetEnvironment(handle));

                if (env && env->_store)
                {
                    return env->_store->Find<T>(handle);
                }
            }
        }
        catch (...)
        {
        }

        return std::weak_ptr<core::HandleControl<T> >();
    }

    inline const char * Exception::what() const noexcept
    {
        if (!_texts)
        {
            return "";
        }

#if defined(OCI_CHARSET_MBCS)

        return _texts->fullMessage.c_str();

#else

        return _texts->what.c_str();

#endif
    }

    inline String Exception::GetMessage() const
    {
        return _texts ? _texts->message : String();
    }

    inline String Exception::ToString() const
    {
        return _texts ? _texts->fullMessage : String();
    }

    inline Exception::ExceptionType Exception::GetType() const
    {
        return _type;
    }

    inline Exception::ExceptionCategory Exception::GetCategory() const
    {
        return _category;
    }

    inline UInt32 Exception::GetCode() const
    {
        return _code;
    }

    inline Statement Exception::GetStatement() const
    {
        Statement result;
        result.AcquireControl(_statement.lock());
        return result;
    }

    inline Connection Exception::GetConnection() const
    {
        Connection result;
        result.AcquireControl(_connection.lock());
        return result;
    }

    inline Int32 Exception::GetRow() const
    {
        return _row;
    }

}
