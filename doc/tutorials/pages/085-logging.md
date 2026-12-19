---
title: Diagnostics — logging in depth
navtitle: Logging
part: 0
level: beginner
---

# Diagnostics — logging in depth

**Objectives** — by the end of this page you will be able to:

- switch on OCILIB's structured logging without touching your code
- choose the right level and categories for what you're debugging
- read every field of a log line and trace calls from ENTER to LEAVE

## Concepts

OCILIB emits **structured, opt-in logging** — steered through environment variables or programmatically from code.

The variables are read when the first live environment initializes the process-global logger.

No code changes, no rebuild, and it applies identically to C and C++ programs (it lives below the language API).

Three variables configure everything:

| Variable | Values | Default |
|----------|--------|---------|
| `OCILIB_LOG_LEVEL` | `ERROR` \| `WARN` \| `INFO` \| `DEBUG` \| `TRACE` | off |
| `OCILIB_LOG_CAT` | `LIB`, `MEM`, `OCI`, `ALL` — comma-separated list | `ALL` |
| `OCILIB_LOG_OUTPUT` | a file path \| `STDERR` \| `STDOUT` | `stderr` |

```bash
export OCILIB_LOG_LEVEL=DEBUG
export OCILIB_LOG_CAT=LIB,OCI
export OCILIB_LOG_OUTPUT=/tmp/ocilib.log
./my_app
```

## Levels — cumulative, from quiet to everything

A level shows itself **plus every lower level** — `INFO` also prints warnings and
errors, `TRACE` prints all of it:

| Level | What it shows |
|-------|---------------|
| `ERROR` | OCILIB exceptions and memory-leak reports |
| `WARN` | OCI exception warnings |
| `INFO` | connect/disconnect, statements prepared/executed, successful database operations |
| `DEBUG` | other non-critical diagnostics — execute results and details |
| `TRACE` | `ENTER`/`LEAVE` call tracing plus the deepest diagnostics — the most verbose |

Pick the *smallest* level that answers your question: `INFO` for "did it connect?",
`DEBUG` for "what did the calls return?", `TRACE` for "show me the whole flow".

## Categories — which subsystem reports

Categories filter *what* logs; they're a bitmask combined as a comma list in
`OCILIB_LOG_CAT`:

| Category | Contents |
|----------|----------|
| `LIB` | OCILIB's own diagnostics: exceptions, connect/prepare/execute, and the API `ENTER`/`LEAVE` call trace |
| `MEM` | memory + handle allocations and frees, and memory-leak reports |
| `OCI` | `ENTER`/`LEAVE` trace of the **raw OCI calls** OCILIB issues (`OCIStmtExecute`, `OCIParamGet`, …) — see exactly which Oracle calls happen under each API call |
| `ALL` | `LIB` + `MEM` + `OCI` |

!!! note "One deliberate exception"
    Error retrieval itself (`OCIErrorGet`) is never traced — it runs inside error
    handling, so logging it would recurse.

## Anatomy of a log line

Every line follows one shape:

```text
YYYY-MM-DD HH:MM:SS.mmm  [LVL]  [CAT]  [ThreadId]  fn: message
└─ timestamp           └─3-char level└─category└─OS thread id
```

`[LVL]` is `ERR`, `WRN`, `INF`, `DBG` or `TRC`. `[ThreadId]` is the OS thread id
of the logging thread (`GetCurrentThreadId` on Windows, `pthread_self()` on
POSIX) — grep one id to follow a single thread's calls when a multithreaded app
shows a deadlock or a race. On call-trace lines the message itself is `ENTER`
or `LEAVE` — the two bookends of a call.

## Full example — tracing a connection

Take the smallest possible program — create the environment, connect, free
everything:

:::sample
```c
#include "ocilib.h"
#include <stdio.h>
#include <stdlib.h>

void err_handler(void *ctx, OCI_Error *err)
{
    (void) ctx;

    printf("%s\n", OCI_ErrorGetString(err));
}

int main(void)
{
    OCI_Environment *env = OCI_EnvironmentCreate(err_handler, NULL, NULL, OCI_ENV_DEFAULT);
    OCI_AuthInfo *auth = OCI_AuthInfoCreate(env);
    OCI_AuthInfoSetCredentials(auth, getenv("OCILIB_DEMO_USR"), getenv("OCILIB_DEMO_PWD"));
    OCI_Connection  *cn  = OCI_ConnectionCreate(auth, getenv("OCILIB_DEMO_DB"));
    OCI_AuthInfoFree(auth);

    printf("connected: %s\n", cn ? "yes" : "no");

    OCI_ConnectionFree(cn);
    OCI_EnvironmentFree(env);
    return EXIT_SUCCESS;
}
```

```cpp
#include "ocilib.hpp"
#include <cstdlib>
#include <iostream>

int main()
{
    try
    {
        ocilib::Environment env;
        ocilib::Connection con(ocilib::AuthInfo(env, getenv("OCILIB_DEMO_USR"), getenv("OCILIB_DEMO_PWD")), getenv("OCILIB_DEMO_DB"));
        std::cout << "connected: yes\n";
    }
    catch (const std::exception &ex)
    {
        std::cout << ex.what() << std::endl;
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
```
:::

Run it with tracing on:

```bash
export OCILIB_LOG_LEVEL=TRACE
export OCILIB_LOG_CAT=ALL
./connect_demo            # log goes to stderr
```

and the log tells the whole internal story — your API call opening (`ENTER`), the
raw Oracle calls it makes underneath (`OCI` category), the allocations behind the
scenes (`MEM`), and the call closing (`LEAVE`) with its return value:

```output
2026-12-11 17:15:18.208 [TRC] [LIB] [23712] OcilibConnectionCreate: ENTER
2026-12-11 17:15:18.208 [DBG] [MEM] [23712] OcilibMemoryAlloc: ptr=[000001FAAD15F790] bytes=[272] type=[12]
2026-12-11 17:15:18.208 [TRC] [OCI] [23712] OCIHandleAlloc: ENTER
2026-12-11 17:15:18.208 [TRC] [OCI] [23712] OCIHandleAlloc: LEAVE (ret=0)
2026-12-11 17:15:18.252 [TRC] [OCI] [23712] OCISessionGet: ENTER
2026-12-11 17:15:18.356 [TRC] [OCI] [23712] OCISessionGet: LEAVE (ret=0)
2026-12-11 17:15:18.356 [INF] [LIB] [23712] OcilibConnectionCreate: handle=[000001FAAD15F790] connected db=[localhost:1522/FREEPDB1] user=[usr] tag =[]
2026-12-11 17:15:18.356 [TRC] [LIB] [23712] OcilibConnectionCreate: LEAVE (ret=000001FAAD15F790)
2026-12-11 17:15:18.356 [TRC] [LIB] [23712] OcilibConnectionFree: ENTER
2026-12-11 17:15:18.356 [TRC] [LIB] [23712] OcilibConnectionFree: LEAVE (ret=1)
```

A `LEAVE (ret=…)` value is rendered according to the call's return type: integers
print as plain decimal (`ret=0`, `ret=1`), pointers as addresses
(`ret=000001FAAD15F790`), and strings as quoted text (`ret="…"`) — so `ret=0` on
an OCI call is the Oracle success code `OCI_SUCCESS`, not an address.

Read traces as **matched ENTER/LEAVE pairs**: the calls between an `ENTER` and its `LEAVE` are what that call did internally — including which OCI primitives it used and what they returned.

A `LEAVE (ret=…)` showing an error return is where a failure surfaced.

## Picking the right mix

| Problem | Recommended |
|---------|-------------|
| "It won't connect" | `INFO` + `LIB` — see the connect call and its params |
| "Which OCI call fails?" | `DEBUG` or `TRACE` + `OCI` — ENTER/LEAVE lines for the raw OCI calls |
| "Handle/memory leak?" | `WARN` or higher + `MEM` — alloc/free + leak reports |
| "Trace my whole session" | `TRACE` + `ALL` — every API and OCI call, ENTER/LEAVE paired |

## Using it well

- **File output for runs, stderr for REPL** — `OCILIB_LOG_OUTPUT=/tmp/ocilib.log`
  keeps program output readable while preserving the trace.
- **Errors appear in context** — the same errors your handler sees show up in the
  `LIB` stream, surrounded by the calls that led to them.
- **Pair with [server-side traces](connection-attrs.html)** — client-side `ENTER`/`LEAVE` call
  flow *and* `V$SESSION` module/action visibility in the same session.

!!! important "Set them before startup"
    Logging is environment-variable driven.
    The first live environment initializes the process-global logger from those variables.
    Set them before the program starts — changing them later has no effect while that
    logger remains active.

## Putting it together — the typical sequence

OCILIB logging is a process-global diagnostic channel shared by every environment
in the application:

1. **Configure it before startup** — set `OCILIB_LOG_LEVEL`; optionally narrow
   `OCILIB_LOG_CAT` or redirect `OCILIB_LOG_OUTPUT`.
2. **Create the environment and run your code** — the first live environment
   reads those variables; matching API, memory and raw OCI events are written
   as they happen.
3. **Read the sink** — stderr, stdout or the file selected by
   `OCILIB_LOG_OUTPUT`; there is no runtime callback or trace-handle API.
4. **Adjust and rerun** — change the variables and restart the application.
   Keep verbose tracing out of production: it is a debug tool, not monitoring.

!!! tip "Hints"
    Levels are cumulative, so start at `INFO` and increase the level only
    when you need more detail; use categories to choose the kind of evidence —
    `LIB` for OCILIB flow, `OCI` for raw Oracle calls, `MEM` for allocations; and
    the SQL text logged at prepare time is often the fastest way to confirm what
    statement text OCILIB actually sent.

## Configuring from code — `OCI_LogSetConfiguration`

Environment variables need no rebuild, but sometimes code is the right place:
a support mode toggled from your UI, a test harness capturing lines, or bridging
OCILIB into your application's own logging system. One function, one struct:

```c
static void my_bridge(void *ctx, const OCI_LogMessage *msg)
{
    app_log_write((app_logger *) ctx, msg->level, msg->message, msg->message_len);
}

OCI_LogConfig config;

config.level               = OCI_LOG_LEVEL_DEBUG;   /* OCI_LOG_LEVEL_NONE disables entirely */
config.categories          = OCI_LOG_CAT_ALL;
config.output              = OCI_TEXT("STDERR");    /* NULL: no text output; otherwise file path, "STDOUT", "STDERR" */
config.handler             = my_bridge;             /* NULL: no callback */
config.handler_ctx         = &my_logger;
config.handler_ctx_destroy = NULL;                  /* NULL: the context is never disposed */

if (!OCI_LogSetConfiguration(&config))
{
    /* FALSE: nothing was applied — inspect OCI_GetLastError() */
}
```

The call is **atomic**: it validates everything first — level in range, output
file openable — and either replaces the whole configuration or fails with
`FALSE` and a library error, leaving the previous state untouched.

The text output and the handler are **independent consumers**: every enabled
line goes to whichever of them is set. `output == NULL` with a handler is valid
pure-callback operation — no text written anywhere.

The handler receives a **structured** `OCI_LogMessage` — level, category, thread
id, and the message text (which starts with the emitting function name) as a
pointer/length pair, without prefix or newline — so your logging system maps
levels and layout natively instead of parsing a flat line.

Always initialize **every** field of `OCI_LogConfig` — the simplest way is to
zero the struct first (`OCI_LogConfig config = { 0 };`) and then set what you
need. In particular, `handler_ctx_destroy` lets the library notify you when it
replaces or releases your context, so memory you tied to it can be freed safely
(disposal is race-free: handlers run under the same lock that performs the
disposal). Most applications pass `NULL` because their context is static.

!!! warning "Handler rules"
    The handler runs synchronously on the logging thread under the internal
    logger lock: it must be **fast**, must **never call back into OCILIB** (that
    deadlocks), and the message pointers are valid only for the duration of the
    call — copy what you forward asynchronously.

Configuration is process-wide. Environment variables seed it once when the
logger first initializes; programmatic calls then override it — and a
programmatic call made before the first environment suppresses the seeding
entirely. The configuration resets when the last environment is freed.

!!! note "C++ programs"
    The C++ API has its own mirror — `ocilib::Log::SetConfiguration()` taking a
    `ocilib::Log::Configuration` — so you never call the C function directly.
    Differences: failures throw `ocilib::Exception`, the handler is a
    `std::function`, and the delivered `Log::Message` owns its strings — they
    stay valid after the callback returns.

## Try it yourself

1. Run your connection sample with `OCILIB_LOG_LEVEL=TRACE` — follow the
   create→connect→free pairs from ENTER to LEAVE.
2. Introduce a bad password and read the `ERR` line *in context* of the calls
   around it.
3. Filter to `OCI` only and count the real Oracle calls a single connect makes —
   you'll see where the round-trips are.
4. Deliberately leak a handle and confirm `MEM` reports it at environment free.

## Common pitfalls

- **Leaving `TRACE` on in production** — it's for debugging; scope it with levels
  and categories instead of disabling it.
- **Setting the variables after startup** — they're read once at environment
  creation; export before launching.
- **Expecting output on `stdout` by default** — it goes to `stderr`; redirect or
  set `OCILIB_LOG_OUTPUT`.

## Recap

- `OCILIB_LOG_LEVEL` + `OCILIB_LOG_CAT` + `OCILIB_LOG_OUTPUT` = structured tracing
  with zero code.
- Levels stack `ERROR→TRACE`; categories pick `LIB` (API), `MEM` (memory) or `OCI`
  (raw Oracle calls); every line is `[LVL] [CAT] [ThreadId] fn: message`.

**Next:** a checklist for the classic "it doesn't even start" problems.
