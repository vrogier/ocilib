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

#include "ocilibcpp/core.hpp"

namespace ocilib
{
    namespace core
    {
        inline HandleStore::HandleStore(bool synchronized) : _synchronized(synchronized)
        {
        }

        inline bool HandleStore::IsSynchronized() const noexcept
        {
            return _synchronized;
        }

        inline HandleStore::Shard& HandleStore::GetShard(AnyPointer handle)
        {
            std::size_t hash = std::hash<AnyPointer>{}(handle);
            hash ^= hash >> 16;

            return _shards[hash & (ShardCount - 1)];
        }

        inline void HandleStore::Remove(AnyPointer handle, const HandleControlBase* ctrl)
        {
            auto& shard = GetShard(handle);
            auto lock = ConditionalLock<StoreWriteLock>(shard.mutex, _synchronized);

            auto it = shard.map.find(handle);

            if (it != shard.map.end())
            {
                auto base = it->second.lock();

                if (!base || base.get() == ctrl)
                {
                    shard.map.erase(it);
                }
            }
        }

        inline void HandleStore::Drain()
        {
            /* collect strong refs under the shard locks, then free outside them:
               Free() re-enters Remove() on the same shards */
            std::vector<std::shared_ptr<HandleControlBase> > live;

            for (auto& shard : _shards)
            {
                auto lock = ConditionalLock<StoreReadLock>(shard.mutex, _synchronized);

                for (const auto& entry : shard.map)
                {
                    if (auto ctrl = entry.second.lock())
                    {
                        /* invariant: every allocated control is parented and therefore
                           already cascade-nulled when the environment drain runs; only
                           transient (non-owning) controls may survive to this point.
                           Freeing an allocated object here would release Oracle memory
                           after its environment is gone. This includes the environment
                           control itself: Environment is not copyable, so its only strong
                           owner is the Environment being destroyed. If it survives anyway
                           (unsupported concurrent use during teardown), freeing it here
                           nulls its handle, so its later destruction never touches this
                           store once it is gone */
                        assert(!ctrl->IsAllocated() && "allocated control survived environment cascade to the store drain");

                        live.push_back(std::move(ctrl));
                    }
                }
            }

            for (const auto& ctrl : live)
            {
                ctrl->Free();
            }
        }

        inline HandleStore* HandleStore::ResolveStore(const Handle* parent, AnyPointer handle)
        {
            if (parent)
            {
                return parent->GetStore();
            }

            if (handle != nullptr)
            {
                OCI_Environment* env = OCI_HandleGetEnvironment(handle);
                const auto binding = env ? static_cast<const EnvironmentBinding*>(OCI_HandleGetUserData(env)) : nullptr;

                if (binding != nullptr)
                {
                    return binding->store.get();
                }
            }

            return nullptr;
        }

        template <class T>
        inline Handle* HandleStore::ResolveControl(T handle)
        {
            if (handle == nullptr)
            {
                return nullptr;
            }

            if constexpr (std::is_same_v<T, OCI_Environment*>)
            {
                /* the environment control is reachable in O(1) through the
                   user-data binding installed by the Environment constructor */
                const auto binding = static_cast<const EnvironmentBinding*>(OCI_HandleGetUserData(handle));

                return binding ? binding->control : nullptr;
            }
            else
            {
                auto store = ResolveStore(nullptr, handle);

                if (!store)
                {
                    return nullptr;
                }

                auto control = store->template Find<T>(handle);

                return control ? control.get() : nullptr;
            }
        }


    }
}
