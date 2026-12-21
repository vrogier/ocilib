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
        inline HandleControlBase::HandleControlBase(HandleStore* store, FreeNotifyFunc freeNotify, AnyPointer extraInfo,
                                                    std::shared_ptr<void> lifetime)
            : _store(store), _syncLocking(store == nullptr || store->IsSynchronized())
        {
            if (freeNotify || extraInfo || lifetime)
            {
                Extras* extras = EnsureExtras();

                extras->freeNotify = freeNotify;
                extras->extraInfo  = extraInfo;
                extras->lifetime   = std::move(lifetime);
            }
        }

        inline HandleControlBase::~HandleControlBase()
        {
            delete UntagChildrenState(_childrenState.load(std::memory_order_acquire));
            delete _extras.load(std::memory_order_acquire);
        }

        inline HandleControlBase::ChildrenState* HandleControlBase::GetChildrenState() const
        {
            return UntagChildrenState(_childrenState.load(std::memory_order_acquire));
        }

        inline HandleControlBase::ChildrenState* HandleControlBase::EnsureChildrenState()
        {
            auto current = _childrenState.load(std::memory_order_acquire);

            for (;;)
            {
                if (auto* state = UntagChildrenState(current))
                {
                    return state;
                }

                auto fresh = std::make_unique<ChildrenState>();

                /* preserve the parent-claim bit while installing the pointer */
                auto desired = reinterpret_cast<ChildrenState*>(
                    reinterpret_cast<std::uintptr_t>(fresh.get()) | (reinterpret_cast<std::uintptr_t>(current) & ~ChildrenStateMask));

                if (_childrenState.compare_exchange_weak(current, desired, std::memory_order_acq_rel, std::memory_order_acquire))
                {
                    return fresh.release();
                }
            }
        }

        inline AnyPointer HandleControlBase::GetExtraInfos() const
        {
            const auto* extras = GetExtras();

            return extras ? extras->extraInfo : nullptr;
        }

        inline void HandleControlBase::SetExtraInfos(AnyPointer extraInfo)
        {
            EnsureExtras()->extraInfo = extraInfo;
        }

        inline HandleControlBase::Extras* HandleControlBase::GetExtras() const
        {
            return _extras.load(std::memory_order_acquire);
        }

        inline HandleControlBase::Extras* HandleControlBase::EnsureExtras()
        {
            if (auto* extras = GetExtras())
            {
                return extras;
            }

            auto fresh = std::make_unique<Extras>();
            Extras* expected = nullptr;

            if (_extras.compare_exchange_strong(expected, fresh.get(), std::memory_order_acq_rel, std::memory_order_acquire))
            {
                return fresh.release();
            }

            return expected;
        }

        inline void HandleControlBase::AddChild(HandleControlBase* child)
        {
            child->SetParent(this);

            auto* state = EnsureChildrenState();

            child->_shardInParent = state->shards ? GetCurrentThreadShard() : 0;

            auto& list = GetChildList(*state, child->_shardInParent);
            auto lock = ConditionalLock<std::unique_lock>(list.mutex, _syncLocking);

            assert(child->_indexInParent == InvalidChildIndex);
            child->_indexInParent = static_cast<std::uint32_t>(list.children.size());
            list.children.push_back({ child, child->weak_from_this() });
        }

        inline void HandleControlBase::EnableChildSharding()
        {
            auto* state = EnsureChildrenState();

            assert(!PinsChildren() && "child sharding and child pinning are exclusive");

            if (!state->shards)
            {
                state->shards = std::make_unique<ChildShard[]>(ChildShardCount);
            }
        }

        inline void HandleControlBase::RemoveChild(HandleControlBase* child)
        {
            auto* state = GetChildrenState();

            if (!state)
            {
                return;
            }

            std::shared_ptr<HandleControlBase> pinnedEntry;

            {
                auto& list = GetChildList(*state, child->_shardInParent);
                auto lock = ConditionalLock<std::unique_lock>(list.mutex, _syncLocking);

                /* invariant: any entry still present belongs to a child that has
                   not yet completed RemoveChild. Its object is alive, because a
                   dying child unlinks itself inside its destructor body before
                   member destruction, whenever its parent is alive. */
                const auto i = child->_indexInParent;

                if (i < list.children.size() && list.children[i].ptr == child)
                {
                    if (i + 1 != list.children.size())
                    {
                        list.children[i] = std::move(list.children.back());
                        list.children[i].ptr->_indexInParent = i;
                    }

                    list.children.pop_back();
                    child->_indexInParent = InvalidChildIndex;
                }

                /* sharded hubs never pin, and their shard locks do not guard
                   the pinned list */
                if (state->shards)
                {
                    return;
                }

                const auto pinnedIt = std::find_if(state->pinned.begin(), state->pinned.end(),
                                                   [child](const auto& entry) { return entry.second.get() == child; });

                if (pinnedIt != state->pinned.end())
                {
                    pinnedEntry = std::move(pinnedIt->second);
                    state->pinned.erase(pinnedIt);
                }
            }

            /* the pinned control must be released outside the lock: its destructor
               re-enters Free(), hence RemoveChild(), on this same state. The child
               calling RemoveChild is always kept alive by its caller, so dropping
               the last pin reference here cannot reenter the dying child. */
        }

        // cppcheck-suppress constParameterPointer ; AnyPointer is the established opaque handle type across the whole API
        inline std::shared_ptr<HandleControlBase> HandleControlBase::FindPinned(AnyPointer handle, HandleKind kind) const
        {
            auto* state = GetChildrenState();

            if (!state)
            {
                return {};
            }

            auto lock = ConditionalLock<std::unique_lock>(state->mutex, _syncLocking);

            const auto it = std::find_if(state->pinned.begin(), state->pinned.end(),
                                         [handle, kind](const auto& entry)
                                         {
                                             return entry.first == handle && entry.second->GetKind() == kind;
                                         });

            return it != state->pinned.end() ? it->second : std::shared_ptr<HandleControlBase>();
        }

        inline void HandleControlBase::Pin(AnyPointer handle, const std::shared_ptr<HandleControlBase>& child)
        {
            auto* state = EnsureChildrenState();

            assert(!state->shards && "child sharding and child pinning are exclusive");

            auto lock = ConditionalLock<std::unique_lock>(state->mutex, _syncLocking);

            for (auto& entry : state->pinned)
            {
                if (entry.first == handle && entry.second->GetKind() == child->GetKind())
                {
                    entry.second = child;
                    return;
                }
            }

            state->pinned.emplace_back(handle, child);
        }

        inline void HandleControlBase::FreeChildren()
        {
            auto* state = GetChildrenState();

            if (!state)
            {
                return;
            }

            std::vector<std::shared_ptr<HandleControlBase> > children;
            // cppcheck-suppress variableScope ; intentionally scoped to the function body: pin references must be released only after the children-state lock has been released
            std::vector<std::pair<AnyPointer, std::shared_ptr<HandleControlBase> > > pinned;

            /* called with the list's mutex held; lists are locked one at a
               time, never nested */
            const auto collect = [&children](ChildList& list)
            {
                for (auto& entry : list.children)
                {
                    auto c = entry.weak.lock();

                    if (c)
                    {
                        c->_indexInParent = InvalidChildIndex;
                        children.push_back(c);
                    }

                    /* entries that fail to lock belong to dying children whose
                       pending RemoveChild finds a mismatched ptr and does nothing;
                       never write to them */
                }

                list.children.clear();
            };

            if (state->shards)
            {
                for (std::size_t i = 0; i < ChildShardCount; ++i)
                {
                    auto lock = ConditionalLock<std::unique_lock>(state->shards[i].mutex, _syncLocking);
                    collect(state->shards[i]);
                }
            }

            {
                auto lock = ConditionalLock<std::unique_lock>(state->mutex, _syncLocking);

                collect(*state);
                pinned.swap(state->pinned);
            }

            for (auto& c : children)
            {
                c->FreeFromParentCascade();
            }

            /* pinned controls are released here, outside the lock: their
               destructors re-enter RemoveChild() on this same state */
        }

        inline void HandleControlBase::FreeChildren(const std::function<bool(HandleControlBase*)>& predicate)
        {
            auto* state = GetChildrenState();

            if (!state)
            {
                return;
            }

            std::vector<std::shared_ptr<HandleControlBase> > children;
            // cppcheck-suppress variableScope ; intentionally scoped to the function body: pin references must be released only after the children-state lock has been released
            std::vector<std::shared_ptr<HandleControlBase> > pinned;

            /* called with the list's mutex held; lists are locked one at a
               time, never nested */
            const auto collect = [&children, &predicate](ChildList& list)
            {
                std::size_t kept = 0;

                for (auto& entry : list.children)
                {
                    auto c = entry.weak.lock();

                    if (!c)
                    {
                        continue;
                    }

                    if (predicate(c.get()))
                    {
                        c->_indexInParent = InvalidChildIndex;
                        children.push_back(c);
                    }
                    else
                    {
                        c->_indexInParent = static_cast<std::uint32_t>(kept);
                        list.children[kept++] = entry;
                    }
                }

                list.children.resize(kept);
            };

            if (state->shards)
            {
                for (std::size_t i = 0; i < ChildShardCount; ++i)
                {
                    auto lock = ConditionalLock<std::unique_lock>(state->shards[i].mutex, _syncLocking);
                    collect(state->shards[i]);
                }
            }

            {
                auto lock = ConditionalLock<std::unique_lock>(state->mutex, _syncLocking);

                collect(*state);

                for (auto it = state->pinned.begin(); it != state->pinned.end();)
                {
                    if (predicate(it->second.get()))
                    {
                        pinned.push_back(std::move(it->second));
                        it = state->pinned.erase(it);
                    }
                    else
                    {
                        ++it;
                    }
                }
            }

            for (auto& c : children)
            {
                c->FreeFromParentCascade();
            }
        }

        inline HandleControlBase* HandleControlBase::GetParent() const
        {
            return _parent.lock().get();
        }

        inline HandleStore* HandleControlBase::GetStore() const
        {
            return _store;
        }

        inline void HandleControlBase::SetParent(HandleControlBase* parent)
        {
            _parent = parent ? parent->weak_from_this() : std::weak_ptr<HandleControlBase>();
        }
    }
}
