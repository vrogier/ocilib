---
title: Database administration — startup & shutdown
navtitle: Database admin
part: 8
level: advanced
demos: [instance.c]
---

# Database administration — startup & shutdown

**Objectives** — by the end of this page you will be able to:

- start and stop a database instance with `OCI_DatabaseStartup`/`OCI_DatabaseShutdown`
- pick the right mode and flag constants
- use privileged session modes correctly (`SYSDBA`, `SYSOPER`)

## Concepts

These calls mirror `STARTUP`/`SHUTDOWN` in SQL*Plus. They take the environment rather than an existing connection — the database may not even be up yet — and internally create the privileged connections needed for each stage. The feature requires an Oracle 10gR2-or-newer client runtime.

:::sample
```c
OCI_DatabaseStartup(env, db, usr, pwd,
                    OCI_SESSION_SYSDBA,   /* admin session          */
                    OCI_DB_SPM_FULL,      /* startup mode           */
                    OCI_DB_SPF_FORCE,     /* startup flags          */
                    NULL);                /* client pfile (optional) */

OCI_DatabaseShutdown(env, db, usr, pwd,
                     OCI_SESSION_SYSDBA,
                     OCI_DB_SDM_FULL,     /* shutdown mode          */
                     OCI_DB_SDF_ABORT);   /* shutdown flag          */
```

```cpp
env.StartDatabase(db, usr, pwd,
                  Environment::StartForce,     /* startup flags */
                  Environment::StartFull,      /* startup mode  */
                  Environment::SessionSysDba);

env.ShutdownDatabase(db, usr, pwd,
                     Environment::ShutdownAbort,  /* shutdown flag */
                     Environment::ShutdownFull,   /* shutdown mode */
                     Environment::SessionSysDba);
```
:::

Note the different ordering: the C API takes session mode, then mode, then flags; the C++ methods take flags before mode.

## Modes & flags

| Stage | C constants | C++ constants |
|-------|-------------|---------------|
| Startup modes | `OCI_DB_SPM_START`, `MOUNT`, `OPEN`, `FULL` | `Environment::StartOnly`, `StartMount`, `StartOpen`, `StartFull` |
| Startup flags | `OCI_DB_SPF_DEFAULT`, `FORCE`, `RESTRICT` | `Environment::StartDefault`, `StartForce`, `StartRestrict` |
| Shutdown modes | `OCI_DB_SDM_SHUTDOWN`, `CLOSE`, `DISMOUNT`, `FULL` | `Environment::ShutdownOnly`, `ShutdownClose`, `ShutdownDismount`, `ShutdownFull` |
| Shutdown flags | `OCI_DB_SDF_DEFAULT`, `TRANS`, `TRANS_LOCAL`, `IMMEDIATE`, `ABORT` | `Environment::ShutdowntDefault` *(sic)*, `ShutdowTrans` *(sic)*, `ShutdownTransLocal`, `ShutdownImmediate`, `ShutdownAbort` |

Modes can be combined for staged startup/shutdown. Shutdown flags are mutually exclusive. `FULL` performs the complete sequence rather than requiring you to issue the individual stages.

For the startup stage, OCILIB adds Oracle's preliminary-authentication mode internally, then reconnects normally for mount/open. You do **not** pass `OCI_SESSION_PRELIM_AUTH` yourself; the documented session modes for these APIs are only `OCI_SESSION_SYSDBA` and `OCI_SESSION_SYSOPER`.

## When you need it

- DBA tooling, instance management utilities, test rigs that bounce a disposable database.
- Requires a privileged `sys` account with `OCI_SESSION_SYSDBA` or `OCI_SESSION_SYSOPER`.
- External credentials are supported by passing null/empty user and password values; a null/empty service name means the default local database.
- If the optional client-side parameter file is omitted, startup uses the server-side spfile.
- Instance inspection is separate and non-administrative: `OCI_ConnectionGetInstanceName`, `OCI_ConnectionGetInstanceStartTime`, `OCI_ConnectionGetServerVersionString` (see [connection attributes](connection-attrs.html)).

!!! warning "You can really shut down production"
    `OCI_DB_SDF_ABORT` / `Environment::ShutdownAbort` does not roll back uncommitted transactions and can make the next startup perform instance recovery. Gate these calls behind admin workflows and never use a production service name in exercises.

## Putting it together — the typical sequence

DBA work in OCILIB is privileged session creation plus staged control:

1. **Choose credentials and session mode** — SYSDBA or SYSOPER.
2. **Start the instance** — optionally force and/or restrict it, optionally with a client pfile.
3. **Mount/open or close/dismount selectively** — use the individual modes when `FULL` is too coarse.
4. **Reconnect normally afterward** — startup/shutdown connections are managed inside the admin calls.

!!! tip "Hints"
    `OCI_DB_SPM_START` means “start the instance”; it does not select the parameter file — the separate `spfile` argument does. Use `RESTRICT` when maintenance should be limited to users with RESTRICTED SESSION, and prefer `IMMEDIATE` over `ABORT` when a fast but cleaner shutdown is acceptable.

## Try it yourself

1. On a disposable XE/container database: shutdown with `IMMEDIATE`, then startup with `FULL` and reconnect.
2. Start in `RESTRICT` mode and check `V$INSTANCE.LOGINS`.
3. Compare the staged `CLOSE`/`DISMOUNT`/`SHUTDOWN` sequence with `ShutdownFull` on a test instance.

## Recap

- `OCI_DatabaseStartup`/`OCI_DatabaseShutdown` are programmatic SQL*Plus-style admin operations.
- C++ exposes them as `Environment::StartDatabase`/`ShutdownDatabase` with flags before modes.
- Use SYSDBA/SYSOPER credentials; preliminary authentication is an internal implementation detail.

**Next:** `OCI_HashTable` — a handy public helper container.
