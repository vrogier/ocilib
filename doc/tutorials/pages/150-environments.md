---
title: Working with environments — ownership & lifecycle rules
navtitle: Environments in depth
part: 1
level: intermediate
---

# Working with environments — ownership & lifecycle rules

**Objectives** — by the end of this page you will be able to:

- explain exactly which object owns which
- decide when (and whether) to use more than one environment
- avoid the classic use-after-free ordering bugs

## The ownership contract

Every OCILIB call takes place **inside** an environment. The rules, restated now that
you have seen the moving parts:

1. Create the environment **before** any other call; free it **after** all object
   lifetimes belonging to it have ended, normally through explicit leaf→root release.
2. A handle created *from* an object belongs to that object's ownership hierarchy —
   a connection belongs to its environment, a statement to its connection.
3. Destruction should follow leaf→root order. `OCI_EnvironmentFree()` attempts to
   dispose remaining registered arrays, subscriptions, connections, and pools as a
   safety net, but standalone datatype objects (dates, lobs, vectors, sharding keys,
   objects, collections, …) must be freed explicitly beforehand.
4. **Borrowed handles are never freed directly** — resultsets handed out by statements,
   columns handed out by resultsets, connections checked out of pools: their
   lifetime belongs to the parent, but they must not be used after the parent or
   environment is gone.

```text
OCI_EnvironmentFree(env)        /* last — after the objects below       */
├── OCI_ConnectionFree(cn)
│   ├── OCI_StatementFree(st)   /* its resultset + binds die with it    */
│   └── OCI_TransactionFree(tx)
├── OCI_PoolFree(pool)
└── OCI_DateFree(date)          /* standalone datatype — explicit free  */
```

## One environment or several?

v5 allows **multiple environments** in one process — each carries its own error
handler, settings, and per-environment OCI symbol table. Sensible reasons to create a
second one:

- a plugin/library that must not disturb the host app's handler;
- isolating a component that needs different flags (`OCI_ENV_EVENTS`).

And the hard rule that comes with it:

!!! important "Handles never cross environments"
    A connection created on `env1` must not be composed with objects created under
    `env2`. OCILIB does **not** systematically validate cross-environment,
    cross-connection, or cross-statement composition at runtime — doing so everywhere
    would be too costly — so provenance is the application's responsibility. When in
    doubt, ask any handle which environment it belongs to (`OCI_HandleGetEnvironment` —
    see [library introspection](library-info.html)).

## Environment flags are fixed at creation

Mode flags are not merely runtime preferences: they select client machinery that
Oracle starts while the environment is created. In particular,
`OCI_ENV_EVENTS` / `Environment::Events` starts the notification machinery used
by:

- AQ asynchronous dequeue subscriptions;
- database change/query notifications;
- HA/FAN event notifications.

The flag **cannot be enabled later** on an existing environment. If it is
missing, the objects can often be created but registration fails when the
subscription or notification is actually registered. Design rule:

- pass the flag upfront if the application may use any notification feature;
- or create a second environment with the flag for the notification component;
- do not assume an existing non-events environment can be upgraded in place.

This upfront requirement is why examples using asynchronous features always
create their environment with the events flag.

## The C++ view

`ocilib::Environment` is the RAII mirror; `Connection`, `Statement`, … capture their
environment from the handle they're built on (via `OCI_HandleGetEnvironment`). Passing
an `Environment` object to constructors keeps the ownership explicit:

```cpp
Environment env;
Connection con(AuthInfo(env, usr, pwd), db);      // owned by env
Statement st(con);                      // owned by con
Resultset rs = st.GetResultset();       // borrowed — releases automatically
```

Local objects are destroyed in reverse declaration order: `rs`, `st`, `con`, then
`env`. That order is not incidental — `env` must outlive every object belonging to
it. If dependent objects are members, statics, or captured elsewhere, end those
lifetimes explicitly before the `Environment` is destroyed.

## Putting it together — the typical sequence

Environment setup happens once, at process start, before anything else:

1. **Create the environment** — `OCI_EnvironmentCreate(handler, NULL, NULL, flags)`:
   the error handler callback goes here, the mode flags (threaded, events)
   lock in the OCILIB feature set.
2. **Register the error handler** — the C API reports via return codes; the
   callback is where you log *why*.
3. **Everything else is scoped to it**: connections, datatypes, pools all live
   under the environment — creating them without one doesn't exist.
4. **Free it last** — release children first, then call `OCI_EnvironmentFree`; its internal child cleanup is only a safety net.

!!! tip "Hints"
    The environment is the *root* of the ownership tree — it must outlive its
    children, so order matters; pass `OCI_ENV_THREADED` whenever more than
    one thread will touch the API — it enables OCI-level thread safety (the old
    v4 `OCI_Thread*` helper API was removed in v5: use C11 `<threads.h>` or
    C++ `<thread>` instead); and the error handler is C-only — C++ translates the
    same failures into `ocilib::Exception` throws.

## Try it yourself

1. Deliberately free a connection *after* its environment — observe the error path.
2. Create two environments, connect on each, and try to use env2's statement with
   env1's connection — see it rejected.

## Recap

- Environment first, environment last; release children before parents, including standalone datatypes.
- Borrowed handles (resultsets, pool connections, columns) are never freed.
- Multiple environments are legal in v5 but handles stay inside their own.

**Checkpoint:** you now own every connection concept. Part 3 puts them to work — SQL
execution, fetching, and binding.
