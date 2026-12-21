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
#include "ocilibcpp/detail/support/HandleTypeTraits.hpp"

namespace ocilib
{
    namespace core
    {
        template<class T>
        inline std::shared_ptr<HandleControl<T> > ControlCast(std::shared_ptr<HandleControlBase> base) noexcept
        {
            return (base && base->GetKind() == support::HandleTypeTraits<T>::Kind)
                   ? std::static_pointer_cast<HandleControl<T> >(std::move(base))
                   : std::shared_ptr<HandleControl<T> >();
        }

        template<class T>
        inline HandleControl<T>::HandleControl(T handle, bool allocated, HandleStore* store, FreeNotifyFunc freeNotify, AnyPointer extraInfo,
                                               std::shared_ptr<void> lifetime)
            : HandleControlBase(store, freeNotify, extraInfo, std::move(lifetime)), _handle(handle), _allocated(allocated)
        {
        }

        template<class T>
        inline HandleControl<T>::~HandleControl() noexcept
        {
            SILENT_CATCH(
                FreeChildren();

                if (auto* extras = GetExtras(); extras && extras->freeNotify)
                {
                    extras->freeNotify(this);
                }

                Free();
            )
        }

        template<class T>
        inline void HandleControl<T>::Free()
        {
            FreeInternal(true);
        }

        template<class T>
        inline void HandleControl<T>::FreeFromParentCascade()
        {
            FreeInternal(false);
        }

        template<class T>
        inline void HandleControl<T>::FreeInternal(bool removeFromParent)
        {
            if (_handle.load() == nullptr)
            {
                return;
            }

            FreeChildren();

            T h = _handle.exchange(nullptr);

            if (h == nullptr)
            {
                return;
            }

            if (_allocated)
            {
                support::HandleTypeTraits<T>::Free(h);
            }

            if (_store)
            {
                _store->Remove(h, this);
            }

            if (removeFromParent)
            {
                if (auto p = _parent.lock())
                {
                    p->RemoveChild(this);
                }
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
        inline HandleKind HandleControl<T>::GetKind() const noexcept
        {
            return support::HandleTypeTraits<T>::Kind;
        }

        template<class T>
        inline OCI_Environment* HandleControl<T>::GetEnvironment() const
        {
            T h = _handle.load();
            return h ? OCI_HandleGetEnvironment(h) : nullptr;
        }

        template<class T, class Factory>
        inline std::shared_ptr<HandleControl<T> > HandleStore::FindOrRegister(AnyPointer handle, Factory&& factory)
        {
            auto& shard = GetShard(handle);

            {
                auto lock = ConditionalLock<StoreReadLock>(shard.mutex, _synchronized);

                auto it = shard.map.find(handle);

                if (it != shard.map.end())
                {
                    if (auto base = it->second.lock())
                    {
                        if (auto typed = ControlCast<T>(std::move(base)))
                        {
                            return typed;
                        }
                    }
                }
            }

            auto lock = ConditionalLock<StoreWriteLock>(shard.mutex, _synchronized);

            auto it = shard.map.find(handle);

            if (it != shard.map.end())
            {
                if (auto base = it->second.lock())
                {
                    if (auto typed = ControlCast<T>(std::move(base)))
                    {
                        return typed;
                    }
                }

                shard.map.erase(it);
            }

            auto ctrl = factory();

            shard.map.emplace(handle, ctrl);

            return ctrl;
        }

        /* Freshly allocated handles cannot have a live registration: skip the
           shared-lock probe and insert under the exclusive lock directly. A
           live entry can only occur for the rare non-fresh uses (e.g. the
           environment handle itself) and is still honored. */
        template<class T, class Factory>
        inline std::shared_ptr<HandleControl<T> > HandleStore::RegisterAllocated(AnyPointer handle, Factory&& factory)
        {
            auto& shard = GetShard(handle);
            auto lock = ConditionalLock<StoreWriteLock>(shard.mutex, _synchronized);

            auto emplaced = shard.map.try_emplace(handle);

            if (!emplaced.second)
            {
                if (auto typed = ControlCast<T>(emplaced.first->second.lock()))
                {
                    return typed;
                }
            }

            auto ctrl = factory();

            emplaced.first->second = ctrl;

            return ctrl;
        }

        template<class T>
        inline std::shared_ptr<HandleControl<T> > HandleStore::Find(AnyPointer handle)
        {
            auto& shard = GetShard(handle);

            {
                auto lock = ConditionalLock<StoreReadLock>(shard.mutex, _synchronized);

                auto it = shard.map.find(handle);

                if (it == shard.map.end())
                {
                    return nullptr;
                }

                auto base = it->second.lock();

                if (base)
                {
                    return ControlCast<T>(std::move(base));
                }
            }

            /* expired entry: purge it under exclusive lock (re-checked as another
               thread may have registered a new control for the same handle) */

            auto lock = ConditionalLock<StoreWriteLock>(shard.mutex, _synchronized);

            auto it = shard.map.find(handle);

            if (it != shard.map.end())
            {
                auto base = it->second.lock();

                if (base)
                {
                    return ControlCast<T>(std::move(base));
                }

                shard.map.erase(it);
            }

            return nullptr;
        }
    }
}
