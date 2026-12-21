---
title: Multithreading and the concurrency model
navtitle: Multithreading
part: 5
level: advanced
demos: [abort.c]
---

# Multithreading and the concurrency model

**Objectives** — by the end of this page you will be able to:

- choose among the three environment threading tiers
- state the object-sharing rules across threads, and what a connection domain is
- use per-thread error reporting correctly
- know the one designed cross-thread exception, and the rules for callbacks

## Concepts

Oracle's client library is thread-capable, but you must *tell* it how your
program uses threads.

The choice happens once, at environment creation, and it cannot change for the
lifetime of that environment.

It is not one flag but a *tier* decision, and each tier trades guarantees
against synchronization cost.

| Tier | C flags | C++ flags | What it means |
|------|---------|-----------|---------------|
| Non-threaded | `OCI_ENV_DEFAULT` | `Environment::Default` | single-threaded use — fastest, no synchronization at all |
| Serialized threaded | `OCI_ENV_THREADED` \| `OCI_ENV_NO_MUTEX` | *(advanced — see note)* | cross-thread use valid only under your own full serialization |
| Shared threaded | `OCI_ENV_THREADED` | `Environment::Threaded` | independent objects may be used concurrently — the general answer |

The default tier is the right choice for single-threaded applications: OCI is
created without threading support and OCILIB engages no locking.

Using such an environment from multiple threads is outside the supported
contract — even if you believe you are serializing every call yourself.

If a multithreaded program wants supported cross-thread use, it creates a
threaded environment.

The serialized tier is for advanced designs — typically one environment per
worker thread — where the whole environment (and everything derived from it)
is externally serialized, so Oracle mutexes nothing.

Events are incompatible with that tier, because Oracle's own callback threads
would violate the serialization — creating an environment with the events
flag implies shared threaded mode, even without the threaded flag.

The effective mode of an environment — after this normalization — can be read
back with `OCI_EnvironmentGetMode()` — C++: `Environment::GetMode()`.

Oracle 21c introduced an improved client multithreading mode with significantly
lower client-side CPU cost under concurrency. Setting the
`OCILIB_ENABLE_THREADED_V2` environment variable opts into it (measured gain:
up to ~60% throughput on heavily concurrent pooled workloads). Most
multithreaded production applications should enable it — the typical shape
(create the environment once at startup, destroy at process exit) is fully
safe. The one exclusion: applications that destroy an environment and create
another one afterwards, even sequentially — current Oracle clients crash on
recreation after a teardown in the new mode (see the concurrency contract
page).

:::sample
```c
OCI_Environment *env = OCI_EnvironmentCreate(
    err_handler, NULL, NULL,
    OCI_ENV_THREADED);          /* shared threaded tier */
```

```cpp
ocilib::Environment env(Environment::Threaded);
/* combine: Environment::Threaded | Environment::Events */
```
:::

One more Oracle rule worth knowing: threading is process-wide inside the OCI
client — once any environment in the process is threaded, the Oracle client
operates in threaded mode everywhere.

## The sharing rules

Two definitions carry the whole model.

A **connection domain** is one connection plus everything derived from it or
tied to its server session: statements, resultsets, transactions, LOBs, type
information, objects, collections, AQ and direct-path objects, subscriptions
created from it.

**Independent objects** are objects that share no connection domain and are
not copies or wrappers of the same underlying object — two distinct
connections, or two distinct environment-created values, are independent.

| Object | Share across threads? | Concurrent use? |
|--------|-----------------------|-----------------|
| environment | ✓ — it *is* the synchronization root | yes, as the root of independent work |
| pool | ✓ — built for it | concurrent checkout/return of distinct connections |
| connection domain | handoff only | ✗ — one thread at a time |
| distinct environment values (dates, timestamps, intervals, numbers, vectors, JSON) | ✓ | yes — distinct objects are fully concurrent |

The rule behind the table: the same mutable object must never be used
concurrently, even for operations that look read-only — Oracle handles are
opaque and OCILIB objects carry cached state.

Passing an object from one thread to another is fine when the transfer is
synchronized — a mutex, a queue, a thread join — so that everything the first
thread did is visible to the second.

Pool checkout/return is the idiomatic form of that handoff: it already
contains the synchronization you need.

So the canonical threaded design: **one threaded environment + one pool + a
connection per worker thread** — each worker runs its own statements on its
own connection.

:::sample
```c
/* worker */
OCI_Connection *cn = OCI_PoolGetConnection(pool, NULL, NULL);   /* my own session */
OCI_Statement  *st = OCI_StatementCreate(cn);
OCI_StatementExecute(st, OCI_TEXT("update …"));
OCI_StatementFree(st);
OCI_ConnectionFree(cn);                                    /* back to pool */
```

```cpp
/* worker */
auto cn = pool.GetConnection();            /* my own session */
Statement st(cn);
st.Execute("update …");
/* scope exit → statement + connection released back to the pool */
```
:::

## One connection, one thread at a time

Why so strict? A database session is not a socket — it carries transaction
state, session state, failover state and statement cache state.

Oracle's own answer to two threads sharing one service context is to serialize
or block them, not to run them in parallel — so even if it were safe, there is
no parallelism to gain.

Parallel server work requires parallel sessions; that is what the pool is for.

Configuration follows the same ownership logic: object properties may be
changed by the thread that currently owns the domain.

Environment-wide and pool settings are configuration — establish them before
the worker threads start.

And destroying any object must never overlap a use of that object or its
domain — quiesce first, then destroy.

There is exactly one designed exception: the connection break.

A thread blocked in a long-running call can be interrupted from another
thread — in shared threaded mode only — because that is what the break
primitive exists for.

## Environment-created values

Dates, timestamps, intervals, numbers, vectors and JSON values created from
the environment belong to no connection domain.

Distinct value objects may be created, used and destroyed fully concurrently
in shared threaded mode — this is what makes it safe for worker threads to
manipulate scalar values without any locking of their own.

Environment format slots are the one refinement: distinct format slots are
independent storage and may be set concurrently.

But one slot is an ordinary mutable object — and a pointer returned by the
format getter is borrowed, invalid as soon as that slot is changed.

## Errors per thread

Error reporting is thread-local by design — each thread has its own
last-error object, and reading it never reports another thread's error.

The error object pointer you get back is borrowed: do not keep it, do not pass
it to another thread.

A registered error handler callback fires synchronously on the thread that
raised the error — so the handler always sees the failing thread's context.

Behind the scenes, OCILIB gives every concurrent operation its own Oracle
error handle for the duration of the call, which is exactly why concurrent
operations cannot overwrite each other's diagnostics.

## Callbacks and threads

Notification, AQ, high-availability and token-renewal callbacks are concurrent
contexts: Oracle may invoke them on its own listener threads or on arbitrary
threads acquiring objects — never on a thread you choose.

Keep them short, and never assume anything about the thread they run on.

Transient objects handed to a callback are valid only for the documented
callback lifetime.

The connection rule applies inside callbacks exactly as everywhere else: if
callback work needs the parent connection (an AQ dequeue, say), no other
thread may be using that domain at the same time — the practical designs are a
connection reserved for asynchronous work, or an independent connection for
the callback.

The user context pointer you pass to a callback is yours: its lifetime and its
synchronization are your responsibility — quiesce the callback stream before
freeing what it points at.

## C++ notes

The C++ API inherits exactly the same rules — one connection domain, one
thread at a time.

The automatic lifetime machinery is thread-aware: distinct wrapper objects
sharing one control block may be copied and destroyed concurrently at the
*ownership* level, the way `shared_ptr` copies can.

But that is ownership bookkeeping, not operations: concurrent member calls on
the same underlying object remain invalid, and copies wrapping one C handle
count as the same object.

!!! important "Concurrent connection use is unsupported"
    Even where OCI serializes individual calls on a service context, an OCILIB
    connection also carries statement, transaction and error state. Concurrent
    use can interleave that state and is not a supported thread-safety contract.
    Parallel work needs parallel connections (the pool).

## Putting it together — the typical sequence

Threads + OCI is mostly about what's safe to share:

1. **Create the environment threaded** — `OCI_ENV_THREADED` at
   `EnvironmentCreate` is non-negotiable for multi-threaded use.
2. **One connection per thread** — connections are *not* thread-safe;
   share a pool, not a session.
3. **Use standard threading primitives** — v5 removed the v4 `OCI_Thread*` /
   `OCI_Mutex*` / `OCI_ThreadKey*` helpers: use ISO C11 `<threads.h>`
   (`thrd_create`/`thrd_join`, `mtx_lock`/`mtx_unlock`) or C++ `<thread>` +
   `<mutex>`. The OCI side doesn't care *how* you thread — only that the
   environment was created threaded.

!!! tip "Hints"
    Sharing a connection across threads is unsupported — one per thread,
    always; `OCI_ENV_THREADED` is checked at environment creation —
    forgetting it is the classic crash-under-load bug. Any standard threading
    library works — `std::mutex` in C++, C11 `mtx_t`, or `pthread` directly —
    the OCI side only cares about the environment flag. If you need events,
    pass the events flag upfront: it implies threaded mode and cannot be
    enabled later.

## Try it yourself

1. Spawn 4 workers each checking out a pool connection and inserting — verify row
   count and no interleaved corruption.
2. Compare 4 workers on separate pooled connections with 4 sequential runs — observe where parallelism helps.
3. Create the env **without** `OCI_ENV_THREADED` under contention — flaky errors.

## Common pitfalls

- **Forgetting the threaded flag** — intermittent corruption/crashes, worst kind.
- **Sharing statements across threads** — race on the cursor state.
- **Reading last-error on the wrong thread** — you see *that* thread's error.
- **Using the parent connection inside a notification callback** — same-domain concurrency, just less visible.
- **Enabling events late** — impossible by design; events must be decided at creation.

## Recap

- Threaded environment upfront; env/pool shared, connections-per-worker, statements
  never shared.
- Distinct environment-created values are fully concurrent; errors are per-thread;
  the connection break is the one designed cross-thread exception.

**Checkpoint:** next page — put pool + threads + statements together.
