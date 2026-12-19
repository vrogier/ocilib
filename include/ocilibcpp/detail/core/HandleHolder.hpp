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

#include <cassert>

#include "ocilibcpp/detail/core/HandleStore.hpp"
#include "ocilibcpp/detail/core/HandleControl.hpp"

namespace ocilib
{
    namespace core
    {
        template<class T>
        bool HandleHolder<T>::IsNull() const
        {
            return !_control || _control->GetHandle() == nullptr;
        }

        template<class T>
        HandleHolder<T>::operator T()
        {
            return _control ? _control->GetHandle() : nullptr;
        }

        template<class T>
        HandleHolder<T>::operator T() const
        {
            return _control ? _control->GetHandle() : nullptr;
        }

        template<class T>
        HandleHolder<T>::operator bool()
        {
            return !IsNull();
        }

        template<class T>
        HandleHolder<T>::operator bool() const
        {
            return !IsNull();
        }

        template<class T>
        OCI_Environment* HandleHolder<T>::GetEnvironment() const
        {
            return _control ? _control->GetEnvironment() : nullptr;
        }

        template<class T>
        HandleControlBase* HandleHolder<T>::GetHandle() const
        {
            return _control.get();
        }

        template<class T>
        HandleControlBase* HandleHolder<T>::GetHandleControl() const
        {
            return _control.get();
        }

        template<class T>
        void HandleHolder<T>::AcquireAllocated(T handle, Handle* parent)
        {
            HandleStore* store = HandleStore::ResolveStore(parent, static_cast<AnyPointer>(handle));

            Acquire(handle, true, parent, store);
        }

        template<class T>
        void HandleHolder<T>::AcquireTransient(T handle, Handle* parent)
        {
            HandleStore* store = HandleStore::ResolveStore(parent, static_cast<AnyPointer>(handle));

            Acquire(handle, false, parent, store);
        }

        template<class T>
        void HandleHolder<T>::AcquireAllocatedWithNotification(T handle, Handle* parent, FreeNotifyFunc freeNotify)
        {
            HandleStore* store = HandleStore::ResolveStore(parent, static_cast<AnyPointer>(handle));

            Acquire(handle, true, parent, store, freeNotify);
        }

        template<class T>
        void HandleHolder<T>::AcquireAllocatedWithLifetime(T handle, Handle* parent, std::shared_ptr<void> lifetime)
        {
            HandleStore* store = HandleStore::ResolveStore(parent, static_cast<AnyPointer>(handle));

            Acquire(handle, true, parent, store, nullptr, nullptr, std::move(lifetime));
        }

        template<class T>
        void HandleHolder<T>::Acquire(const HandleHolder<T>& other)
        {
            if (&other != this)
            {
                Release();

                _control = other._control;
            }
        }

        template<class T>
        void HandleHolder<T>::AcquireControl(std::shared_ptr<HandleControl<T> > control)
        {
            _control = (control && control->GetHandle()) ? std::move(control) : nullptr;
        }

        template<class T>
        template<class U>
        U HandleHolder<T>::CloneInstance(const HandleHolder& self)
        {
            U result;

            T handle = core::Check(support::HandleTypeTraits<T>::Clone(static_cast<T>(self)));

            result.AcquireAllocated(handle, AdoptParent(handle));

            return result;
        }

        template<class T>
        Handle* HandleHolder<T>::AdoptParent(T handle)
        {
            /* a copied, cloned or assigned handle must not be parented to the
               source's direct parent: for a fetched source that parent is the
               transient resultset/statement chain and the new handle would die
               with it. For environment-backed scalars, the newly created handle
               belongs to the same environment as its source, so resolve its
               canonical environment control directly from the C handle rather
               than inferring it from the source wrapper chain. Connection-
               dependent values likewise resolve the canonical control of their
               owning connection. */

            constexpr auto adoption = support::HandleTypeTraits<T>::Adoption;

            if constexpr (adoption == support::AdoptionScope::Environment)
            {
                Handle* parent = HandleStore::ResolveControl(OCI_HandleGetEnvironment(handle));

                assert(parent && "OCI handle environment must be resolvable to its C++ environment control");

                return parent;
            }
            else
            {
                OCI_Connection* connection = core::Check(support::HandleTypeTraits<T>::GetConnection(handle));
                Handle* parent = HandleStore::ResolveControl(connection);

                assert(parent && "OCI handle connection must be resolvable to its C++ connection control");

                return parent;
            }
        }

        template<class T>
        template<class W, bool CloneAdopt>
        W& HandleHolder<T>::MutateInstance(W& self, const W& other, bool(*verb)(T, T))
        {
            if (&self != &other)
            {
                /* null source nulls the target, consistently with AuthInfo:
                   copying or assigning "no value" yields "no value" */
                if (other.IsNull())
                {
                    self.Release();

                    return self;
                }

                bool adopted = false;

                if (self.IsNull())
                {
                    T handle;

                    if constexpr (CloneAdopt)
                    {
                        handle  = core::Check(support::HandleTypeTraits<T>::Clone(static_cast<T>(other)));
                        adopted = true;
                    }
                    else
                    {
                        handle = core::Check(support::HandleTypeTraits<T>::CreateForAssign(static_cast<T>(other)));
                    }

                    self.AcquireAllocated(handle, AdoptParent(handle));
                }

                if (!adopted)
                {
                    core::Check(verb(static_cast<T>(self), static_cast<T>(other)));
                }
            }

            return self;
        }

        template<class T>
        template<class W>
        W& HandleHolder<T>::CopyInstance(W& self, const W& other)
        {
            return MutateInstance<W, true>(self, other, support::HandleTypeTraits<T>::Copy);
        }

        template<class T>
        template<class W>
        W& HandleHolder<T>::AssignInstance(W& self, const W& src)
        {
            return MutateInstance<W, false>(self, src, support::HandleTypeTraits<T>::Assign);
        }

        template<class T>
        void HandleHolder<T>::Acquire(T handle, bool allocated, Handle* parent, HandleStore* store, FreeNotifyFunc freeNotify,
                                      AnyPointer extraInfo, std::shared_ptr<void> lifetime)
        {
            if (_control && _control->GetHandle() == handle)
            {
                return;
            }

            Release();

            if (!handle)
            {
                return;
            }

            /* resultset transient pinning: a pinning parent keeps one
               control per raw handle and repeated access reuses it. Correctness
               never depends on the reuse: if the C layer ever stops reusing
               objects, lookups simply miss and the regular path applies. */
            [[maybe_unused]] bool pin = false;

            if constexpr (support::IsPinnableTransientV<T>)
            {
                pin = !allocated && parent && parent->PinsChildren();

                if (pin)
                {
                    if (auto pinned = parent->FindPinned(static_cast<AnyPointer>(handle), support::HandleTypeTraits<T>::Kind))
                    {
                        auto typed = std::static_pointer_cast<HandleControl<T> >(std::move(pinned));

                        if (typed->GetHandle() == handle)
                        {
                            _control = std::move(typed);
                            return;
                        }
                    }
                }
            }

            auto createControl = [&]
            {
                return std::make_shared<HandleControl<T> >(handle, allocated, store, freeNotify, extraInfo, std::move(lifetime));
            };

            _control = !store     ? createControl()
                     :  allocated ? store->template RegisterAllocated<T>(handle, createControl)
                     :              store->template FindOrRegister<T>(handle, createControl);

            /* The first registration of a C handle defines its canonical
               ownership. Claiming ownership of a handle already registered
               as transient is always a usage error (the reverse - a
               transient wrapper around an owned handle - is legitimate and
               safely shares the owning control, e.g. HA/TAF callbacks). */

            assert(!(allocated && !_control->IsAllocated()) &&
                   "OCI handle ownership conflict: handle already registered as transient");

            /* The deduplicated control may predate any parent registration
               (first wrapper created without a parent). Register it now so
               that cascade destruction still reaches the object. An
               existing different parent is canonical and kept: a control
               has a single parent by design. */

            if (parent && _control->ClaimParent())
            {
                parent->AddChild(_control.get());
            }

            if constexpr (support::IsPinnableTransientV<T>)
            {
                if (pin && _control->GetParent() == parent)
                {
                    parent->Pin(static_cast<AnyPointer>(handle), _control);
                }
            }
        }

        template<class T>
        inline HandleControlBase* HandleHolder<T>::GetParent() const
        {
            return _control ? _control->GetParent() : nullptr;
        }

        template<class T>
        void HandleHolder<T>::ReleaseHandle()
        {
            if (_control)
            {
                _control->Free();
            }

            Release();
        }

        template<class T>
        void HandleHolder<T>::Release()
        {
            _control.reset();
        }
    }
}
