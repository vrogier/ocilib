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
OCI_AuthInfo *auth = OCI_AuthInfoCreate(env);
OCI_AuthInfoSetCredentials(auth, usr, pwd);
OCI_AuthInfoSetSessionMode(auth, OCI_SESSION_SYSDBA | OCI_SESSION_PRELIM_AUTH);

OCI_DatabaseStartup(env, auth, db,
                    OCI_DB_SPM_FULL,      /* startup mode           */
                    OCI_DB_SPF_FORCE,     /* startup flags          */
                    NULL);                /* client pfile (optional) */

OCI_DatabaseShutdown(env, auth, db,
                     OCI_DB_SDM_FULL,     /* shutdown mode          */
                     OCI_DB_SDF_ABORT);   /* shutdown flag          */

OCI_AuthInfoFree(auth);
```

```cpp
AuthInfo auth(env);
auth.SetCredentials(usr, pwd);
auth.SetSessionMode(Environment::SessionSysDba | Environment::SessionPreAuth);

env.StartDatabase(auth, db,
                  Environment::StartForce,     /* startup flags */
                  Environment::StartFull);     /* startup mode  */

env.ShutdownDatabase(auth, db,
                     Environment::ShutdownAbort,  /* shutdown flag */
                     Environment::ShutdownFull);  /* shutdown mode */
```
:::

Credentials, session mode and routing material now travel in an `OCI_AuthInfo` authentication handle, exactly like regular connections. The same handle can drive both startup and shutdown. Note the different ordering of the remaining arguments: the C API takes mode, then flags; the C++ methods take flags before mode.

## Modes & flags

| Stage | C constants | C++ constants |
|-------|-------------|---------------|
| Startup modes | `OCI_DB_SPM_START`, `MOUNT`, `OPEN`, `FULL` | `Environment::StartOnly`, `StartMount`, `StartOpen`, `StartFull` |
| Startup flags | `OCI_DB_SPF_DEFAULT`, `FORCE`, `RESTRICT` | `Environment::StartDefault`, `StartForce`, `StartRestrict` |
| Shutdown modes | `OCI_DB_SDM_SHUTDOWN`, `CLOSE`, `DISMOUNT`, `FULL` | `Environment::ShutdownOnly`, `ShutdownClose`, `ShutdownDismount`, `ShutdownFull` |
| Shutdown flags | `OCI_DB_SDF_DEFAULT`, `TRANS`, `TRANS_LOCAL`, `IMMEDIATE`, `ABORT` | `Environment::ShutdowntDefault` *(sic)*, `ShutdowTrans` *(sic)*, `ShutdownTransLocal`, `ShutdownImmediate`, `ShutdownAbort` |

Modes can be combined for staged startup/shutdown. Shutdown flags are mutually exclusive. `FULL` performs the complete sequence rather than requiring you to issue the individual stages.

The only accepted session modes are `OCI_SESSION_SYSDBA | OCI_SESSION_PRELIM_AUTH` and `OCI_SESSION_SYSOPER | OCI_SESSION_PRELIM_AUTH`: preliminary authentication must be supplied **explicitly** in the authentication handle. OCILIB then normalizes it internally — the startup connection uses it, while the mount/open and shutdown connections are established without it because Oracle does not use preliminary authentication for those phases. Proxy authentication, sharding keys and token authentication material are rejected for database administration.

## When you need it

- DBA tooling, instance management utilities, test rigs that bounce a disposable database.
- Requires a privileged `sys` account with `OCI_SESSION_SYSDBA` or `OCI_SESSION_SYSOPER` combined with `OCI_SESSION_PRELIM_AUTH`.
- External credentials are supported by not setting any user/password credentials on the authentication handle; a null/empty service name means the default local database.
- If the optional client-side parameter file is omitted, startup uses the server-side spfile.
- Instance inspection is separate and non-administrative: `OCI_ConnectionGetInstanceName`, `OCI_ConnectionGetInstanceStartTime`, `OCI_ConnectionGetServerVersionString` (see [connection attributes](connection-attrs.html)).

!!! warning "You can really shut down production"
    `OCI_DB_SDF_ABORT` / `Environment::ShutdownAbort` does not roll back uncommitted transactions and can make the next startup perform instance recovery. Gate these calls behind admin workflows and never use a production service name in exercises.

## Putting it together — the typical sequence

DBA work in OCILIB is privileged session creation plus staged control:

1. **Build the authentication handle** — credentials (or none for external authentication) plus SYSDBA or SYSOPER combined with preliminary authentication.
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
- Authentication uses the same `OCI_AuthInfo` handle as regular connections; the mode must combine SYSDBA or SYSOPER with explicit preliminary authentication, which OCILIB normalizes internally per phase.

**Next:** `OCI_HashTable` — a handy public helper container.
