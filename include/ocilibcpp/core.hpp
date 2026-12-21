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
#include <array>
#include <cassert>
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <shared_mutex>
#include <string>
#include <thread>
#include <type_traits>
#include <unordered_map>
#include <vector>

#include "ocilibcpp/config.hpp"

namespace ocilib
{
    /**
     * @namespace ocilib::core
     * @brief OCILIB internal core classes
     *
     */

    namespace core
    {

        /**
         * @brief Internal usage.
         * Checks if the last OCILIB function call has raised an error.
         * If so, it raises a C++ exception using the retrieved error handle
         */
        template<class T>
        static T Check(T result);

        /**
         * @brief Internal usage.
         * Constructs a C++ string object from the given OCILIB string pointer
         */
        String MakeString(const OCI_Char* result, Int32 size = -1);

        /**
        * @brief Internal usage.
        * Constructs a C++ Raw object from the given OCILIB raw buffer
        */
        Raw MakeRaw(const void* result, UInt32 size);

        /**
         * @brief Internal usage.
         * Builds a string from a C *ToText call following the unified text output convention.
         * func is invoked as func(OCI_Char*, Size*).
         * With maxLength < 0 (unbounded output), the length is queried with a NULL buffer first,
         * then the text is filled (two conversions). With maxLength >= 0, the caller guarantees
         * the output never exceeds maxLength characters and the text is converted in one call.
         */
        template<class F>
        String GetText(F&& func, Int32 maxLength = -1);

        /**
         * @brief Internal usage.
         * Determine if the given type is a supported numeric type
         */
        template<class T>
        struct SupportedNumeric
        {
            static constexpr bool value = std::disjunction_v<
                std::is_same<T, Int16>,
                std::is_same<T, UInt16>,
                std::is_same<T, Int32>,
                std::is_same<T, UInt32>,
                std::is_same<T, Int64>,
                std::is_same<T, UInt64>,
                std::is_same<T, Float>,
                std::is_same<T, Double>,
                std::is_same<T, Number>
                >;
        };

        template<class T>
        using SupportedNumericT = std::enable_if_t<SupportedNumeric<T>::value>;

        /**
         * @brief Internal usage.
         * Determine if the given type is a supported numeric type
         */
        template<class T>
        struct SupportedVectorNumeric
        {
            static constexpr bool value = std::disjunction_v<
                std::is_same<T, unsigned char>,
                std::is_same<T, char>,
                std::is_same<T, Float>,
                std::is_same<T, Double>
                >;
        };

        template<class T>
        using SupportedVectorNumericT = std::enable_if_t<SupportedVectorNumeric<T>::value>;

        /**
         * @brief Internal usage.
         * Determine if the given type is an ocilib::Collection<> instantiation
         */
        template<class T>
        struct IsCollection : std::false_type {};

        template<class T>
        struct IsCollection<Collection<T> > : std::true_type {};

        template<class T>
        inline constexpr bool IsCollectionV = IsCollection<T>::value;

        /**
         * @brief
         * Template Enumeration template class providing some type safety to some extends for manipulating enumerated variables
         */
        template<class T>
        class Enum
        {
        public:

            typedef T Type;

            Enum();
            Enum(T value);

            T GetValue() const;

            operator T () const;
            explicit operator UInt32() const;

            bool operator == (const Enum& other) const;
            bool operator != (const Enum& other) const;

            bool operator == (const T& other) const;
            bool operator != (const T& other) const;

        private:

            T _value;
        };

        /**
         * @brief
         * Template Flags template class providing some type safety to some extends for manipulating flags set variables
         */
        template<class T>
        class Flags
        {
        public:

            typedef T Type;

            Flags();
            Flags(T flag);
            Flags(const Flags& other);

            Flags& operator = (const Flags& other) noexcept;

            Flags operator~ () const;

            Flags operator | (T other) const;
            Flags operator & (T other) const;
            Flags operator ^ (T other) const;

            Flags operator | (const Flags& other) const;
            Flags operator & (const Flags& other) const;
            Flags operator ^ (const Flags& other) const;

            Flags& operator |= (T other);
            Flags& operator &= (T other);
            Flags& operator ^= (T other);

            Flags& operator |= (const Flags& other);
            Flags& operator &= (const Flags& other);
            Flags& operator ^= (const Flags& other);

            bool operator == (T other) const;
            bool operator == (const Flags& other) const;

            UInt32 GetValues() const;

            bool IsSet(T other) const;

        private:

            Flags(UInt32 flags);

            UInt32 _flags;
        };

        /* Forward declarations */
        class HandleControlBase;
        template<class T> class HandleControl;
        class HandleStore;
        template<class T> class HandleHolder;
        template<class D, class T, class V> class IndexedIterator;

        using Handle = HandleControlBase;

        /* integer kind, not RTTI: cheap, valid across DLL boundaries; HandleControl<T> is final,
           so exact-kind comparison is equivalent to a dynamic cast */
        enum class HandleKind : std::uint8_t
        {
            AuthInfo, Environment, Connection, Pool, Transaction, Number, Date, Interval, Timestamp,
            Lob, Long, File, Collection, Object, Reference, Vector, Json, JsonNode, XmlType, Statement,
            Subscription, Agent, Message, Enqueue, Dequeue, DirectPath, SodaDatabase, ShardingKey,
            SodaCollection, SodaDocument, SodaOptions, SodaCollectionCursor, SodaDocumentCursor,
            Resultset, Column, Bind, Event, TypeInfo
        };

        struct EnvironmentBinding
        {
            Environment* environment = nullptr;
            std::shared_ptr<HandleStore> store;
            Handle* control = nullptr;
        };

        /**
         * @brief Internal usage.
         * Base class for C API handle control blocks (parent/child tree, shared ownership)
         */
        class HandleControlBase : public std::enable_shared_from_this<HandleControlBase>
        {
        public:

            using FreeNotifyFunc = void (*)(HandleControlBase*);

            /* non-owning: the Environment owns the store and nulls every surviving registered
               handle before destroying it. A control whose handle is null never touches the store */
            HandleControlBase(HandleStore* store = nullptr, FreeNotifyFunc freeNotify = nullptr,
                              AnyPointer extraInfo = nullptr, std::shared_ptr<void> lifetime = std::shared_ptr<void>());

            virtual ~HandleControlBase();

            virtual void Free() = 0;
            virtual void FreeFromParentCascade() = 0;
            virtual bool IsAllocated() const = 0;
            virtual OCI_Environment* GetEnvironment() const = 0;

            /* virtual constant: no per-instance cost - a stored byte grew the control block
               into a worse heap size class */
            virtual HandleKind GetKind() const noexcept = 0;

            AnyPointer GetExtraInfos() const;
            void SetExtraInfos(AnyPointer extraInfo);

            void AddChild(HandleControlBase* child);
            void RemoveChild(HandleControlBase* child);
            void FreeChildren();
            void FreeChildren(const std::function<bool(HandleControlBase*)>& predicate);

            HandleControlBase* GetParent() const;
            HandleStore* GetStore() const;

            /* single-shot parent claim: a live control never needs re-parenting (parents cascade
               children before dying) and the claim closes the deduplication race on the non-atomic
               _parent. Bit packed into the low bits of the children-state pointer */
            bool ClaimParent() noexcept
            {
                auto current = _childrenState.load(std::memory_order_acquire);

                for (;;)
                {
                    if (reinterpret_cast<std::uintptr_t>(current) & ParentClaimedBit)
                    {
                        return false;
                    }

                    auto desired = reinterpret_cast<ChildrenState*>(reinterpret_cast<std::uintptr_t>(current) | ParentClaimedBit);

                    if (_childrenState.compare_exchange_weak(current, desired, std::memory_order_acq_rel, std::memory_order_acquire))
                    {
                        return true;
                    }
                }
            }

            /* pinning: keep one control per stable raw child handle, repeated access reuses it */
            void EnableChildPinning() noexcept
            {
                auto current = _childrenState.load(std::memory_order_acquire);

                while (!(reinterpret_cast<std::uintptr_t>(current) & PinsChildrenBit))
                {
                    auto desired = reinterpret_cast<ChildrenState*>(reinterpret_cast<std::uintptr_t>(current) | PinsChildrenBit);

                    if (_childrenState.compare_exchange_weak(current, desired, std::memory_order_acq_rel, std::memory_order_acquire))
                    {
                        return;
                    }
                }
            }

            bool PinsChildren() const noexcept
            {
                return (reinterpret_cast<std::uintptr_t>(_childrenState.load(std::memory_order_acquire)) & PinsChildrenBit) != 0;
            }

            std::shared_ptr<HandleControlBase> FindPinned(AnyPointer handle, HandleKind kind) const;
            void Pin(AnyPointer handle, const std::shared_ptr<HandleControlBase>& child);

            /* spread the child list over cacheline-padded shards picked per thread, so concurrent
               link/unlink no longer serializes on one lock. Call before sharing the control. */
            void EnableChildSharding();

        protected:

            struct ChildEntry
            {
                HandleControlBase* ptr;
                std::weak_ptr<HandleControlBase> weak;
            };

            struct ChildList
            {
                std::vector<ChildEntry> children;
                std::mutex mutex;
            };

            static constexpr std::size_t ChildShardCount = 8;

            struct alignas(64) ChildShard : ChildList
            {
            };

            /* the inherited mutex guards the unsharded and pinned lists; shards carry their own */
            struct ChildrenState : ChildList
            {
                std::vector<std::pair<AnyPointer, std::shared_ptr<HandleControlBase> > > pinned;
                std::unique_ptr<ChildShard[]> shards;
            };

            // cppcheck-suppress constParameterReference ; the unsharded branch returns the state itself as a mutable child list
            static ChildList& GetChildList(ChildrenState& state, std::uint8_t shard) noexcept
            {
                return state.shards ? static_cast<ChildList&>(state.shards[shard]) : static_cast<ChildList&>(state);
            }

            /* thread-id derived shard hint: no shared counter state */
            static std::uint8_t GetCurrentThreadShard() noexcept
            {
                thread_local const auto shard = static_cast<std::uint8_t>(std::hash<std::thread::id>{}(std::this_thread::get_id()) % ChildShardCount);

                return shard;
            }

            static constexpr std::uintptr_t ParentClaimedBit = 1u;
            static constexpr std::uintptr_t PinsChildrenBit  = 2u;
            static constexpr std::uintptr_t ChildrenStateMask = ~static_cast<std::uintptr_t>(0xF);
            static constexpr std::uint32_t InvalidChildIndex = 0xFFFFFFFFu;

            static ChildrenState* UntagChildrenState(const ChildrenState* ptr) noexcept
            {
                return const_cast<ChildrenState*>(reinterpret_cast<const ChildrenState*>(reinterpret_cast<std::uintptr_t>(ptr) & ChildrenStateMask));
            }

            /* rarely populated fields factored out of the hot control block layout */
            struct Extras
            {
                AnyPointer extraInfo = nullptr;
                FreeNotifyFunc freeNotify = nullptr;
                std::shared_ptr<void> lifetime;
            };

            ChildrenState* GetChildrenState() const;
            ChildrenState* EnsureChildrenState();
            Extras* GetExtras() const;
            Extras* EnsureExtras();
            void SetParent(HandleControlBase* parent);

            std::atomic<ChildrenState*> _childrenState{ nullptr };
            std::atomic<Extras*> _extras{ nullptr };
            std::weak_ptr<HandleControlBase> _parent;
            HandleStore* _store;
            /* copy of the store synchronization flag: destructor paths may run after the store
               is gone - dereferencing _store there is use-after-free (ASan-verified) */
            bool _syncLocking;
            /* slot in the parent's children vector, guarded by its list mutex */
            std::uint32_t _indexInParent = InvalidChildIndex;
            /* shard holding this control: written once at linking, never changed */
            std::uint8_t _shardInParent = 0;
        };

        /**
         * @brief Internal usage.
         * Typed C API handle control block
         */
        template<class T>
        class HandleControl final : public HandleControlBase
        {
        public:

            HandleControl(T handle, bool allocated, HandleStore* store, FreeNotifyFunc freeNotify = nullptr, AnyPointer extraInfo = nullptr,
                          std::shared_ptr<void> lifetime = std::shared_ptr<void>());
            ~HandleControl() noexcept override;

            void Free() override;
            void FreeFromParentCascade() override;
            T GetHandle() const;
            bool IsAllocated() const override;
            HandleKind GetKind() const noexcept override;
            OCI_Environment* GetEnvironment() const override;

        private:

            void FreeInternal(bool removeFromParent);

            std::atomic<T> _handle;
            bool _allocated;
        };

        /* store locking types: sharded read/write mutex - readers (Find)
           vastly outnumber writers */
        using StoreMutex = std::shared_mutex;
        template<class M> using StoreReadLock = std::shared_lock<M>;
        template<class M> using StoreWriteLock = std::unique_lock<M>;

        /* engaged lock when enabled, empty one otherwise - prvalue branches guarantee copy
           elision, the disabled case costs nothing beyond the branch */
        template<template<class> class Lock, class Mutex>
        inline Lock<Mutex> ConditionalLock(Mutex& m, bool enabled)
        {
            return enabled ? Lock<Mutex>(m) : Lock<Mutex>();
        }

        /**
        * @brief Internal usage.
         * Provide a store for C Handles to C++ Handles mapping
         */
        class HandleStore
        {
        public:

            /* synchronized=false elides locking: valid only for non-shared tiers. Stores are
               scoped to exactly one environment */
            explicit HandleStore(bool synchronized = true);

            bool IsSynchronized() const noexcept;

            template <class T>
            std::shared_ptr<HandleControl<T> > Find(AnyPointer handle);

            template <class T, class Factory>
            std::shared_ptr<HandleControl<T> > FindOrRegister(AnyPointer handle, Factory&& factory);

            template <class T, class Factory>
            std::shared_ptr<HandleControl<T> > RegisterAllocated(AnyPointer handle, Factory&& factory);

            void Remove(AnyPointer handle, const HandleControlBase* ctrl);

            static HandleStore* ResolveStore(const Handle* parent, AnyPointer handle);

            /* environment teardown: nulls every surviving registered handle so no control
               can touch the store again */
            void Drain();

            template <class T>
            static Handle* ResolveControl(T handle);

        private:

            /* readers (Find) vastly outnumber writers */
            static constexpr std::size_t ShardCount = 32;

            struct alignas(64) Shard
            {
                mutable StoreMutex mutex;
                std::unordered_map<AnyPointer, std::weak_ptr<HandleControlBase> > map;
            };

            Shard& GetShard(AnyPointer handle);

            std::array<Shard, ShardCount> _shards;
            bool _synchronized;
        };

        /**
        * @brief Internal usage.
        * Smart pointer class with shared ownership for managing OCILIB object handles
        *
        * @note
        * Wrapping a raw C API handle (OCI_*) in a C++ object requires the owning
        * OCI_Environment to have been created through the C++ API
        * (ocilib::Environment). Handles belonging to environments created via
        * the pure C API (OCI_EnvironmentCreate) cannot be deduplicated by the
        * handle store and are not supported — assigning such a C handle to a
        * C++ object is unsupported usage.
        */
        template<class T>
        class HandleHolder
        {
        public:

            HandleHolder() = default;
            HandleHolder(const HandleHolder& other) = default;
            HandleHolder& operator=(const HandleHolder& other) = default;
            HandleHolder(HandleHolder&& other) noexcept = default;
            HandleHolder& operator=(HandleHolder&& other) noexcept = default;

            ~HandleHolder() = default;

            bool IsNull() const;

            explicit operator bool();
            explicit operator bool() const;

            operator T();
            operator T() const;

            OCI_Environment* GetEnvironment() const;

            Handle* GetHandle() const;
            HandleControlBase* GetHandleControl() const;
            HandleControlBase* GetParent() const;

        protected:

            using FreeNotifyFunc = HandleControlBase::FreeNotifyFunc;

            void AcquireAllocated(T handle, Handle* parent);
            void AcquireTransient(T handle, Handle* parent);
            void AcquireAllocatedWithNotification(T handle, Handle* parent, FreeNotifyFunc freeNotify);
            void AcquireAllocatedWithLifetime(T handle, Handle* parent, std::shared_ptr<void> lifetime);
            void Acquire(const HandleHolder& other);
            void AcquireControl(std::shared_ptr<HandleControl<T> > control);

            template<class W>
            static W CloneInstance(const HandleHolder& self);

            template<class W, bool CloneAdopt>
            static W& MutateInstance(W& self, const W& other, bool(*verb)(T, T));

            template<class W>
            static W& CopyInstance(W& self, const W& other);

            template<class W>
            static W& AssignInstance(W& self, const W& src);

            static Handle* AdoptParent(T handle);

            void Acquire(T handle, bool allocated, Handle* parent, HandleStore* store, FreeNotifyFunc freeNotify = nullptr,
                         AnyPointer extraInfo = nullptr, std::shared_ptr<void> lifetime = std::shared_ptr<void>());
            void Release();
            void ReleaseHandle();

        private:

            std::shared_ptr<HandleControl<T> > _control;
        };

        /**
        * @brief
        * Abstract class allowing derived classes to be compatible
        * with any type supporting the operator << String
        */
        class Streamable
        {
        public:

            virtual ~Streamable() noexcept {}

            operator String() const
            {
                return ToString();
            }

            virtual String ToString() const = 0;

            template<class T>
            friend T& operator << (T& lhs, const Streamable& rhs)
            {
                lhs << static_cast<String>(rhs);
                return lhs;
            }
        };
    }
}
