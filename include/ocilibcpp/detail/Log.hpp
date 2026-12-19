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

#include "ocilibcpp/types.hpp"

namespace ocilib
{
    /* The logging callback holder is heap allocated and handed to the C library
       as the handler context: the library, which is the single process-wide
       source of truth for the logging configuration, owns its lifetime and
       disposes of it through handler_ctx_destroy when it is replaced or
       released. Handlers run under the logger lock and disposal happens under
       the same lock, so no synchronization is needed on the C++ side - the
       holder is immutable once created. No static state is involved at all. */

    namespace core
    {
        struct LogHandlerHolder
        {
            Log::HandlerProc proc;
        };

        inline void LogHandlerHolderDestroy(void* ctx)
        {
            delete static_cast<LogHandlerHolder*>(ctx);
        }
    }

    inline void Log::SetConfiguration(const Configuration& config)
    {
        core::LogHandlerHolder* holder = config.handler ? new core::LogHandlerHolder{ config.handler } : nullptr;

        OCI_LogConfig cconfig;

        cconfig.level               = static_cast<OCI_LogLevel>(config.level.GetValue());
        cconfig.categories          = static_cast<OCI_LogCategory>(config.categories.GetValues());
        cconfig.output              = config.output.empty() ? nullptr : config.output.c_str();
        cconfig.handler             = config.handler ? &Log::Handler : nullptr;
        cconfig.handler_ctx         = holder;
        cconfig.handler_ctx_destroy = holder ? &core::LogHandlerHolderDestroy : nullptr;

        if (!OCI_LogSetConfiguration(&cconfig))
        {
            /* adoption failed: the context is still ours */

            delete holder;

            core::Check(FALSE);
        }
    }

    inline void Log::Handler(void* ctx, const OCI_LogMessage* msg)
    {
        if (!msg || !ctx)
        {
            return;
        }

        const core::LogHandlerHolder& holder = *static_cast<const core::LogHandlerHolder*>(ctx);

        if (holder.proc)
        {
            Message message;

            message.level    = static_cast<LevelValues>(msg->level);
            message.category = static_cast<CategoryValues>(msg->category);
            message.threadId = msg->thread_id;
            message.message  = msg->message ? StringView(msg->message, msg->message_len) : StringView();

            holder.proc(message);
        }
    }
}
