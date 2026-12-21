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

#include <new>
#include <stdexcept>

#include "ocilibcpp/types.hpp"
#include "ocilibcpp/detail/core/HandleStore.hpp"

namespace ocilib
{
    inline Environment::Environment(EnvironmentFlags mode, StringArg libpath) : _mode(mode), _charMaxSize(0), _initialized(false)
    {
        OCI_Environment* env = OCI_EnvironmentCreate(nullptr, nullptr, libpath.c_str(), _mode.GetValues());

        if (!env)
        {
            core::Check(TRUE);
            throw std::runtime_error("OCILIB environment creation failed (check Oracle client library availability and version)");
        }

        /* mode-aware lock elision: in non-shared threading tiers the concurrency
           contract guarantees no concurrent access inside the environment domain,
           making store/child-list mutex acquisition pure overhead. The effective
           mode is read back from the C layer so that creation-time normalization
           (events imply threaded mode) is reflected in the decision */

        const unsigned int effectiveMode = OCI_EnvironmentGetMode(env);
        const bool synchronized = ((effectiveMode & OCI_ENV_THREADED) != 0) && ((effectiveMode & OCI_ENV_NO_MUTEX) == 0);

        _store = std::make_shared<core::HandleStore>(synchronized);

        _handle.Acquire(env, true, nullptr, _store.get());

        /* the environment is the parent of every environment-created scalar,
           linked concurrently by all threads: shard its child list (before the
           control is published below) */
        _handle.GetHandleControl()->EnableChildSharding();

        _initialized = true;

        _binding.environment = this;
        _binding.store = _store;
        _binding.control = _handle.GetHandleControl();
        OCI_HandleSetUserData(env, &_binding);

        _charMaxSize = core::ComputeCharMaxSize(GetCharset());
    }

    inline Environment::~Environment()
    {
        SILENT_CATCH(
            if (GetHandle())
            {
                OCI_HandleSetUserData(GetHandle(), nullptr);
            }

            _binding.environment = nullptr;
            _binding.store.reset();
            _binding.control = nullptr;

            _handle.Release();

            /* null the handle of any still-live registered control
               (e.g. controls registered without a parent). After this point no
               surviving control can touch the store again, so the raw store
               pointer in controls stays valid for the whole store lifetime.
               Concurrent use of environment objects while the environment is
               being destroyed is unsupported, as in the underlying OCI layer. */
            _store->Drain();

            _initialized = false;
        )
    }

    inline Environment::EnvironmentFlags Environment::GetMode() const
    {
        /* delegate to the C layer: reports the effective mode, including
           creation-time normalization (events imply threaded mode) and the
           NoMutex modifier */
        return EnvironmentFlags(static_cast<EnvironmentFlagsValues>(core::Check(OCI_EnvironmentGetMode(GetHandle()))));
    }

    inline Environment::ImportMode Environment::GetImportMode() const
    {
        return ImportMode(static_cast<ImportMode::Type>(core::Check(OCI_EnvironmentGetImportMode(GetHandle()))));
    }

    inline Environment::CharsetMode Environment::GetCharset() const
    {
        return CharsetMode(static_cast<CharsetMode::Type>(core::Check(OCI_EnvironmentGetCharset(GetHandle()))));
    }

    inline UInt32 Environment::GetCharMaxSize() const
    {
        return _charMaxSize;
    }

    inline UInt64 Environment::GetStats(Stat stat) const
    {
        return core::Check(OCI_EnvironmentGetStats(GetHandle(), stat.GetValue()));
    }

    inline OracleVersion Environment::GetCompileVersion() const
    {
        return OracleVersion(static_cast<OracleVersion::Type>(core::Check(OCI_EnvironmentGetOCICompileVersion(GetHandle()))));
    }

    inline OracleVersion Environment::GetRuntimeVersion() const
    {
        return OracleVersion(static_cast<OracleVersion::Type>(core::Check(OCI_EnvironmentGetOCIRuntimeVersion(GetHandle()))));
    }

    inline UInt32 Environment::GetCompileMajorVersion() const
    {
        return OCI_VER_MAJ(core::Check(OCI_EnvironmentGetOCICompileVersion(GetHandle())));
    }

    inline UInt32 Environment::GetCompileMinorVersion() const
    {
        return OCI_VER_MIN(core::Check(OCI_EnvironmentGetOCICompileVersion(GetHandle())));
    }

    inline UInt32 Environment::GetCompileRevisionVersion() const
    {
        return OCI_VER_REV(core::Check(OCI_EnvironmentGetOCICompileVersion(GetHandle())));
    }

    inline UInt32 Environment::GetRuntimeMajorVersion() const
    {
        return OCI_VER_MAJ(core::Check(OCI_EnvironmentGetOCIRuntimeVersion(GetHandle())));
    }

    inline UInt32 Environment::GetRuntimeMinorVersion() const
    {
        return OCI_VER_MIN(core::Check(OCI_EnvironmentGetOCIRuntimeVersion(GetHandle())));
    }

    inline UInt32 Environment::GetRuntimeRevisionVersion() const
    {
        return OCI_VER_REV(core::Check(OCI_EnvironmentGetOCIRuntimeVersion(GetHandle())));
    }

    inline Environment& Environment::EnableWarnings(bool value)
    {
        core::Check(OCI_EnvironmentEnableWarnings(GetHandle(), static_cast<OCI_Boolean>(value)) == TRUE);

        return *this;
    }

    inline Environment& Environment::SetFormat(FormatType formatType, StringArg format)
    {
        core::Check(OCI_EnvironmentSetFormat(GetHandle(), formatType, format.c_str()) == TRUE);
        return *this;
    }

    inline String Environment::GetFormat(FormatType formatType) const
    {
        return core::MakeString(core::Check(OCI_EnvironmentGetFormat(GetHandle(), formatType)));
    }

    inline String Environment::GetLocaleString(LocaleCode code) const
    {
        return core::MakeString(core::Check(OCI_EnvironmentGetLocaleString(GetHandle(), code)));
    }

    inline void Environment::StartDatabase(const AuthInfo& auth, StringArg db, Environment::StartFlags startFlags,Environment::StartMode startMode,
                                           StringArg spfile)
    {
        core::Check(OCI_DatabaseStartup(GetHandle(), auth, db.c_str(),
                                        startMode.GetValues(), startFlags.GetValues(), spfile.c_str()));
    }

    inline void Environment::ShutdownDatabase(const AuthInfo& auth, StringArg db, Environment::ShutdownFlags shutdownFlags,
                                              Environment::ShutdownMode shutdownMode)
    {
        core::Check(OCI_DatabaseShutdown(GetHandle(), auth, db.c_str(),
                                         shutdownMode.GetValues(), shutdownFlags.GetValues()));
    }

    // cppcheck-suppress functionStatic ; kept as an instance member for API consistency with the other database administration methods
    inline void Environment::ChangePassword(const AuthInfo& auth, StringArg db, StringArg newPwd)
    {
        core::Check(OCI_DatabaseChangePassword(auth, db.c_str(), newPwd.c_str()));
    }

    inline Environment& Environment::SetHAHandler(HAHandlerProc handler)
    {
        core::Check(OCI_EnvironmentSetHAHandler(GetHandle(), static_cast<OCI_HAHandler>(handler != nullptr ? Environment::HAHandler : nullptr), this) == TRUE);

        SetUserCallback<HAHandlerProc>(GetEnvironmentHandle(), std::move(handler));
        return *this;
    }

    inline Environment& Environment::SetSubscriptionPort(UInt32 port)
    {
        core::Check(OCI_EnvironmentSetSubscriptionPort(GetHandle(), port) == TRUE);
        return *this;
    }

    inline UInt32 Environment::GetSubscriptionPort() const
    {
        return core::Check(OCI_EnvironmentGetSubscriptionPort(GetHandle()));
    }

    inline Environment& Environment::SetSubscriptionAddress(StringArg address)
    {
        core::Check(OCI_EnvironmentSetSubscriptionAddress(GetHandle(), address.c_str()) == TRUE);
        return *this;
    }

    inline Environment* Environment::GetInstance(OCI_Environment* env)
    {
        const auto binding = env ? static_cast<const core::EnvironmentBinding*>(OCI_HandleGetUserData(env)) : nullptr;

        return binding ? binding->environment : nullptr;
    }

    inline void Environment::HAHandler(void* ctx, OCI_Connection *pConnection, UInt32 source, UInt32 event, OCI_Timestamp  *pTimestamp)
    {
        OCI_Environment* env = pConnection ? OCI_HandleGetEnvironment(pConnection) : nullptr;
        Environment    * self = ctx ? static_cast<Environment*>(ctx) : GetInstance(env);

        if (!self)
        {
            return;
        }

        auto cb = self->GetUserCallback<HAHandlerProc>(self->GetEnvironmentHandle());

        if (cb)
        {
            auto connection = Connection(pConnection, self->GetEnvironmentHandle(), false);
            auto timestamp = Timestamp(pTimestamp, self->GetEnvironmentHandle());

            cb(connection, HAEventSource(static_cast<HAEventSourceValues>(source)), HAEventType(static_cast<HAEventTypeValues>(event)), timestamp);
        }
    }

    inline UInt32 Environment::TAFHandler(void* ctx, OCI_Connection *pConnection, UInt32 type, UInt32 event)
    {
        OCI_Environment* env = pConnection ? OCI_HandleGetEnvironment(pConnection) : nullptr;
        Environment    * self = ctx ? static_cast<Environment*>(ctx) : GetInstance(env);

        if (!self)
        {
            return OCI_FOC_OK;
        }

        auto cb = self->GetUserCallback<Connection::TAFHandlerProc>(pConnection);

        if (cb)
        {
            auto con = Connection(pConnection, self->GetEnvironmentHandle(), false);

            return static_cast<UInt32>(cb(con, Connection::FailoverRequest(static_cast<Connection::FailoverRequestValues>(type)),
                                          Connection::FailoverEvent(static_cast<Connection::FailoverEventValues>(event))));
        }

        return OCI_FOC_OK;
    }

    inline void Environment::NotifyHandler(void* ctx, OCI_Event *pEvent)
    {
        OCI_Subscription* sub = pEvent ? OCI_EventGetSubscription(pEvent) : nullptr;
        OCI_Environment * env = pEvent ? OCI_HandleGetEnvironment(pEvent) : nullptr;
        Environment     * self = ctx ? static_cast<Environment*>(ctx) : GetInstance(env);

        if (!self)
        {
            return;
        }

        auto cb = self->GetUserCallback<Subscription::NotifyHandlerProc>(sub);

        if (cb)
        {
            auto evt = Event(pEvent);

            cb(evt);
        }
    }

    inline void Environment::NotifyHandlerAQ(void* ctx, OCI_Dequeue *pDequeue)
    {
        OCI_Environment* env = pDequeue ? OCI_HandleGetEnvironment(pDequeue) : nullptr;
        Environment    * self = ctx ? static_cast<Environment*>(ctx) : GetInstance(env);

        if (!self)
        {
            return;
        }

        auto cb = self->GetUserCallback<Dequeue::NotifyAQHandlerProc>(pDequeue);

        if (cb)
        {
            auto dequeue = Dequeue(pDequeue, self->GetEnvironmentHandle());

            cb(dequeue);
        }
    }

    template<class F>
    inline F Environment::GetUserCallback(AnyPointer ptr)
    {
        std::lock_guard<std::mutex> lock(_callbacksMutex);

        auto it = _callbacks.find(ptr);
        if (it == _callbacks.end())
        {
            return F();
        }

        const Callback<F>* cb = dynamic_cast<Callback<F>*>(it->second.get());
        return cb ? cb->func : F();
    }

    template<class F>
    inline void Environment::SetUserCallback(AnyPointer ptr, F callback)
    {
        std::lock_guard<std::mutex> lock(_callbacksMutex);

        if (callback)
        {
            auto cb = std::make_unique<Callback<F> >();
            cb->func = std::move(callback);
            _callbacks[ptr] = std::move(cb);
        }
        else
        {
            _callbacks.erase(ptr);
        }
    }

    inline OCI_Environment* Environment::GetHandle() const
    {
        return static_cast<OCI_Environment*>(_handle);
    }

    inline core::Handle * Environment::GetEnvironmentHandle() const
    {
        return _handle.GetHandleControl();
    }

}
