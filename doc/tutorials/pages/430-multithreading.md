---
title: Multithreading
part: 5
level: advanced
demos: [abort.c]
---

# Multithreading

**Objectives** — by the end of this page you will be able to:

- create a thread-safe environment (`OCI_ENV_THREADED`)
- state the object-sharing rules across threads
- use per-thread error contexts correctly

## Concepts

Oracle's client library is thread-capable, but you must *tell* the library your
program uses threads — the environment's threaded flag engages the internal
synchronization:

:::sample
```c
OCI_Environment *env = OCI_EnvironmentCreate(
    err_handler, NULL, NULL,
    OCI_ENV_THREADED);     /* enables internal synchronization */
```

```cpp
ocilib::Environment env(Environment::Threaded);
/* combine: Environment::Threaded | Environment::Events */
```
:::

| C enum | C++ enum | Meaning |
|--------|----------|---------|
| `OCI_ENV_DEFAULT` | `Environment::Default` | single-threaded app — no sync overhead |
| `OCI_ENV_THREADED` | `Environment::Threaded` | threads will call the API — mutexes engaged |
| `OCI_ENV_EVENTS` | `Environment::Events` | notification/event work (Part 7) |

## The sharing rules

| Object | Safe to share across threads? |
|--------|-------------------------------|
| environment | ✓ — it *is* the synchronization root |
| connection | ✗ — one per thread; hand it off with synchronization, don't use it concurrently |
| statement / resultset | ✗ — one thread at a time; hand it off, don't share |
| pool | ✓ — built for concurrent checkouts (this is what it's for) |

So the canonical threaded design: **one threaded environment + one pool + a
connection per worker thread** — each worker runs its own statements on its own
connection.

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

## Errors per thread

The narrow exception to the no-concurrent-connection rule is
`OCI_ConnectionBreak()` / `Connection::Break()`: it is specifically designed to
be called from another thread to interrupt a blocking call on that connection.

Last-error is **thread-local** — each thread sees its own.

The error handler callback also fires on the calling thread.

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
    the OCI side only cares about the environment flag.

## Try it yourself

1. Spawn 4 workers each checking out a pool connection and inserting — verify row
   count and no interleaved corruption.
2. Compare 4 workers on separate pooled connections with 4 sequential runs — observe where parallelism helps.
3. Create the env **without** `OCI_ENV_THREADED` under contention — flaky errors.

## Common pitfalls

- **Forgetting the threaded flag** — intermittent corruption/crashes, worst kind.
- **Sharing statements across threads** — race on the cursor state.
- **Reading last-error on the wrong thread** — you see *that* thread's error.

## Recap

- Threaded environment upfront; env/pool shared, connections-per-worker, statements
  never shared.

**Checkpoint:** next page — put pool + threads + statements together.
