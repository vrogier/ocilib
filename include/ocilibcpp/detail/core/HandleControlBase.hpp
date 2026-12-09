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
        inline HandleControlBase::HandleControlBase(std::weak_ptr<HandleStore> store, FreeNotifyFunc freeNotify, AnyPointer extraInfo,
                                                    std::shared_ptr<void> lifetime)
            : _store(store), _extraInfo(extraInfo), _freeNotify(freeNotify), _lifetime(std::move(lifetime))
        {
        }

        inline void HandleControlBase::AddChild(std::shared_ptr<HandleControlBase> child)
        {
            child->SetParent(this);

            std::lock_guard<std::mutex> lock(_childrenMutex);

            _children.insert_or_assign(child.get(), child);
        }

        inline void HandleControlBase::RemoveChild(HandleControlBase* child)
        {
            std::lock_guard<std::mutex> lock(_childrenMutex);

            _children.erase(child);
        }

        inline void HandleControlBase::FreeChildren()
        {
            std::vector<std::shared_ptr<HandleControlBase> > children;

            {
                std::lock_guard<std::mutex> lock(_childrenMutex);

                for (auto& kv : _children)
                {
                    auto c = kv.second.lock();
                    if (c)
                    {
                        children.push_back(c);
                    }
                }

                _children.clear();
            }

            for (auto& c : children)
            {
                c->Free();
            }
        }

        inline void HandleControlBase::FreeChildren(const std::function<bool(HandleControlBase*)>& predicate)
        {
            std::vector<std::shared_ptr<HandleControlBase> > children;

            {
                std::lock_guard<std::mutex> lock(_childrenMutex);

                for (auto it = _children.begin(); it != _children.end();)
                {
                    auto c = it->second.lock();
                    if (!c)
                    {
                        it = _children.erase(it);
                    }
                    else if (predicate(c.get()))
                    {
                        children.push_back(c);
                        it = _children.erase(it);
                    }
                    else
                    {
                        ++it;
                    }
                }
            }

            for (auto& c : children)
            {
                c->Free();
            }
        }

        inline HandleControlBase* HandleControlBase::GetParent() const
        {
            return _parent.lock().get();
        }

        inline std::shared_ptr<HandleStore> HandleControlBase::GetStore() const
        {
            return _store.lock();
        }

        inline void HandleControlBase::SetParent(HandleControlBase* parent)
        {
            _parent = parent ? parent->shared_from_this() : std::shared_ptr<HandleControlBase>();
        }
    }
}
