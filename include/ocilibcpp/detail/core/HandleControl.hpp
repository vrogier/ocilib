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
#include "ocilibcpp/detail/core/HandleControlBase.hpp"
#include "ocilibcpp/detail/core/HandleStore.hpp"
#include "ocilibcpp/detail/support/HandleDeleter.hpp"

namespace ocilib
{
    namespace core
    {
        template<class T>
        inline HandleControl<T>::HandleControl(T handle, bool allocated, std::weak_ptr<HandleStore> store, FreeNotifyFunc freeNotify, AnyPointer extraInfo,
                                               std::shared_ptr<void> lifetime)
            : HandleControlBase(store, freeNotify, extraInfo, std::move(lifetime)), _handle(handle), _allocated(allocated)
        {
        }

        template<class T>
        inline HandleControl<T>::~HandleControl() noexcept
        {
            SILENT_CATCH(
                FreeChildren();

                if (_freeNotify)
                {
                    _freeNotify(this);
                }

                Free();
            )
        }

        template<class T>
        inline void HandleControl<T>::Free()
        {
            FreeChildren();

            T h = _handle.exchange(nullptr);

            if (h && _allocated)
            {
                support::HandleDeleter<T> deleter;
                deleter(h);
            }

            if (auto store = _store.lock())
            {
                store->Remove(h, this);
            }

            if (auto p = _parent.lock())
            {
                p->RemoveChild(this);
            }
        }

        template<class T>
        inline T HandleControl<T>::GetHandle() const
        {
            return _handle.load();
        }

        template<class T>
        inline bool HandleControl<T>::IsAllocated() const
        {
            return _allocated;
        }

        template<class T>
        inline OCI_Environment* HandleControl<T>::GetEnvironment() const
        {
            T h = _handle.load();
            return h ? OCI_HandleGetEnvironment(h) : nullptr;
        }

        template<class T>
        inline std::shared_ptr<HandleControl<T> > HandleStore::Find(AnyPointer handle)
        {
            {
                std::shared_lock<std::shared_mutex> lock(_mutex);

                auto it = _map.find(handle);

                if (it == _map.end())
                {
                    return nullptr;
                }

                auto base = it->second.lock();

                if (base)
                {
                    return std::dynamic_pointer_cast<HandleControl<T> >(base);
                }
            }

            /* expired entry: purge it under exclusive lock (re-checked as another
               thread may have registered a new control for the same handle) */

            std::unique_lock<std::shared_mutex> lock(_mutex);

            auto it = _map.find(handle);

            if (it != _map.end())
            {
                auto base = it->second.lock();

                if (base)
                {
                    return std::dynamic_pointer_cast<HandleControl<T> >(base);
                }

                _map.erase(it);
            }

            return nullptr;
        }
    }
}
