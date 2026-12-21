# OCILIB v4 → v5 Migration Guide — C API

**Audience:** applications using the OCILIB **C** library (`ocilib.h`).
For the C++ layer (`ocilib.hpp`), see `migration-guide-cpp-api.md`.

**Status:** final for v5.0.0.

> **Tip for automated migration:** this guide is written so it can be fed to an agentic
> coding tool. Every change is stated as a precise find → replace rule with exact
> signatures. Compile after each step; the compiler will surface every call site
> that still needs updating.

> **How to read this guide:** changes are ordered from most impactful to least.
> Steps 1–3 touch every program (compile-time). Steps 4–5 are the dangerous ones:
> they compile silently but change runtime behaviour. Steps 6–9 are mechanical,
> compiler-flagged renames. Steps 10–16 only affect users of specific features.

> **Ownership vocabulary used in this guide:** **owned** means the recipient must
> release the object/handle; **borrowed** means a non-owning reference that must not
> be released and is valid only for a documented lifetime; **retained copy** means
> the library keeps an independent copy after the call; **retained borrowed reference**
> means the library keeps a non-owning reference and the referenced object must stay
> alive.


> **The big renaming:** v5 normalizes the entire public C API on the
> `OCI_<Type><Action>` handle model — ~460 functions, 11 handle typedefs and 12
> integer-type constants were renamed (e.g. `OCI_Execute` →
> `OCI_StatementExecutePrepared`, `OCI_Coll` → `OCI_Collection`,
> `OCI_NUM_INT` → `OCI_NUM_INT32`). `include/ocilibc/compat.h` maps every
> renamed v4 name to its new one (symbols *removed* in v5 have no alias — see
> the removals sections), so most v4 code still compiles as-is; define
> `OCI_NO_COMPAT` before including `ocilib.h` to disable the aliases and let the
> compiler flag every old name. The complete v4 → v5 table is in
> [Appendix A](#appendix-a--renamed-symbols-v4--v5).

---

## 1. Breaking changes at a glance

| # | Change | Effort |
|---|--------|--------|
| 1 | `OCI_Initialize`/`OCI_Cleanup` → `OCI_EnvironmentCreate`/`OCI_EnvironmentFree` | Low |
| 2 | Many top-level calls now take an `OCI_Environment*` first argument | Medium |
| 3 | Authentication redesign: `OCI_ConnectionCreate`/`OCI_PoolCreate` take an `OCI_AuthInfo` handle instead of `(user, pwd, mode)`; `OCI_PoolGetConnection` gained a trailing optional auth parameter | Medium (mechanical, every program) |
| 4 | All index parameters switch from 1-based to **0-based**; index lookups return `OCI_Int32` with `-1` = miss | Medium–High (runtime, not compile-time) |
| 5 | Unchanged signatures, changed behaviour (last-error scope, notifications, bind index) | Medium (runtime, not compile-time) |
| 6 | Error model split into error type + category + unified code | Low |
| 7 | `boolean` → `OCI_Boolean`; fixed-width `OCI_Int*`/`OCI_UInt*`/`OCI_Size`/`OCI_Float`/`OCI_Double` typedefs | Low (mechanical) |
| 8 | `*2` suffixes renamed `*ByName`; LOB read/write/append signatures; `OCI_CollGetElem2` removed | Low (mechanical) |
| 9 | `OCI_Bind{Type}` / `OCI_BindArrayOf{Type}` return `OCI_Bind*`, take a mandatory bind direction, and `OCI_BindSetDirection` is removed | Low–Medium |
| 10 | Subscription port moved to the environment; `OCI_SubscriptionRegister`/`OCI_SubscriptionUnregister` renamed `OCI_SubscriptionCreate`/`OCI_SubscriptionFree`; creation gained `ctx` and `mode`; `OCI_DequeueSubscribe` is now a batch call | Low–Medium |
| 11 | Threading API removed (`OCI_Mutex`/`OCI_Thread`/`OCI_ThreadKey`) | Low–High (depends on usage) |
| 12 | Raw `OCI_HandleGet*` accessors removed | Low–Medium |
| 13 | `OCI_SESSION_XA` session mode removed; explicit global transaction branches remain available | Low |
| 14 | `compat.h` recreated with v4→v5 aliases — v3-era macros are gone | Low–Medium |
| 15 | `OCI_GetAllocatedBytes` removed; use `OCI_EnvironmentGetStats(env, OCI_UST_BYTES)` | Trivial |
| 16 | New typed typedefs replace bare `unsigned int` parameters | None (source-compatible) |
| 17 | Charset build flag `OCI_CHARSET_ANSI` → `OCI_CHARSET_MBCS` (binaries `ociliba`/`ocilibm` → `ocilib` for MBCS, `ocilibw` for wide; configs `Release - ANSI` → `release-mbcs`) | Trivial (old names still work) |
| 18 | `OCI_CHARSET_WIDE` is now **Windows-only** — it is a compile-time error on Unix/macOS, and `configure --with-oracle-charset` is removed (Unix builds are always MBCS) | High if you built OCILIB wide on Unix (switch to MBCS + `NLS_LANG=…AL32UTF8`) |
| 19 | `otext` → `OCI_Char`; `OTEXT(x)` → `OCI_TEXT(x)` | Trivial (mechanical; old names still work via `compat.h`) |
| 20 | Callback typedefs renamed: `POCI_ERROR` → `OCI_ErrorHandler`, `POCI_NOTIFY` → `OCI_NotifyHandler`, `POCI_NOTIFY_AQ` → `OCI_AQNotifyHandler`, `POCI_TAF_HANDLER` → `OCI_TAFHandler`, `POCI_HA_HANDLER` → `OCI_HAHandler` | Trivial (mechanical; old names still work via `compat.h`) |
| 21 | Copy semantics: `*{Type}*Assign` value/content copies renamed `*{Type}*Copy` (date, timestamp, interval, number, object, collection) — `Assign` is now reserved for locator/reference assignment | None (source-compatible via `compat.h`) |
| 22 | All user callbacks take a leading `void *ctx`; registration calls take that context immediately after the callback | Low (compile-time) |
| 23 | `*ToText` functions use a uniform `(buffer, OCI_Size *length)` tail contract | Low–Medium |
| 24 | `OCI_ConnectionGetPassword` removed; use `OCI_ConnectionChangePassword(con, new_pwd)` on an active connection, or `OCI_DatabaseChangePassword(auth, db, new_pwd)` without one | Low |
| 25 | `OCI_StatementGetAffectedRows` and `OCI_ResultsetGetRowCount` return `OCI_UInt64` | Low |
| 26 | `OCI_ResultsetGetColl[ByName]` renamed `OCI_ResultsetGetCollection[ByName]` | Trivial (mechanical; old names aliased) |
| 27 | `OCI_StatementGetParseBindNames` returns a caller-owned `OCI_StringList*` instead of filling a library-owned array through out-parameters; inspect with `OCI_StringListGetCount`/`OCI_StringListGetItem`, release with `OCI_StringListFree` | Low (compile-time) |


### Bind-name inspection: library-owned → caller-owned snapshot

v4 filled a caller-provided `const OCI_Char***` with a pointer into memory owned
by the statement handle — valid only until the next parse or statement free:

```c
/* v4 */
OCI_UInt32 count = 0;
const OCI_Char** names = NULL;
OCI_GetParseBindNames(stmt, &count, &names);   /* library-owned: do not free, expires with the statement */
```

v5 returns an immutable self-describing snapshot you own:

```c
/* v5 */
OCI_StringList* names = OCI_StatementGetParseBindNames(stmt);

for (OCI_UInt32 i = 0; i < OCI_StringListGetCount(names); i++)
{
    const OCI_Char* name = OCI_StringListGetItem(names, i);   /* list-owned: valid until OCI_StringListFree */
}

OCI_StringListFree(names);
```

The snapshot is independent of the statement lifetime and immune to re-parsing.
The same `OCI_StringList` contract is used by the new SODA inspection APIs
(`OCI_SodaDatabaseGetCollectionNames`, `OCI_SodaCollectionListIndexes`).

> **ABI warning:** v5 is source-migration oriented, not binary compatible.
> Compatibility macros preserve many old *source* names, but a v4-built executable,
> static library, or plugin cannot use a v5 OCILIB binary without being recompiled
> and relinked against the v5 headers/library.

**Overall estimate:** a typical application (connect → statement → fetch) migrates in
**under an hour** — mostly mechanical edits caught by the compiler. Applications that
index into resultsets/collections (Step 4), use the removed threading API, XA, or
raw OCI handles need **real porting work** (see §5, §12, §13, §14).

---

## 2. Step 1 — Library lifecycle (the biggest change)

v4 had a single hidden global library state initialized once per process. v5 makes the
library state an explicit, public **`OCI_Environment`** handle. You create it, pass it
around, and free it.

### v4

```c
boolean err_handler(OCI_Error *err) { /* ... */ }

OCI_Initialize(err_handler, NULL, OCI_ENV_DEFAULT | OCI_ENV_CONTEXT);
/* ... work ... */
OCI_Cleanup();
```

### v5

```c
void err_handler(void *ctx, OCI_Error *err) { /* ... */ }

OCI_Environment *env = OCI_EnvironmentCreate(err_handler, NULL, NULL, OCI_ENV_DEFAULT);
/* ... work ... */
OCI_EnvironmentFree(env);
```

### Exact rules

| v4 | v5 |
|----|----|
| `OCI_Initialize(POCI_ERROR, const OCI_Char*, unsigned int mode)` | `OCI_Environment* OCI_EnvironmentCreate(OCI_ErrorHandler, void *err_ctx, const OCI_Char*, OCI_EnvMode mode)` — **returns a handle**, not a boolean. Check `env != NULL` instead of `== TRUE`. |
| `OCI_Cleanup(void)` | `OCI_Boolean OCI_EnvironmentFree(OCI_Environment *env)` — takes the handle. |
| `OCI_ENV_CONTEXT` flag | **Removed** — thread-local error storage is always on. Just delete the flag. |

> **Behaviour notes**
> - Most applications create one environment. Multiple independent environments are supported, but each environment must be freed exactly once and must remain alive until its dependent objects are gone.
> - `OCI_EnvironmentFree` attempts to dispose registered arrays, subscriptions,
>   connections, and pools that were not explicitly freed. Treat that as a cleanup
>   safety net, not the ownership model.
> - Standalone datatype objects (dates, timestamps, numbers, intervals, vectors,
>   LOBs, files, objects, collections, sharding keys, ...) must be freed explicitly
>   before `OCI_EnvironmentFree`.
> - Destruction order is the ownership discipline: release children before parents
>   and the environment last. Once `OCI_EnvironmentFree(env)` returns, every handle
>   belonging to `env` is invalid, including handles that cleanup internally attempted
>   to dispose.
> - A failed create returns `NULL`. A failed free returns `FALSE` — typically because
>   objects are still alive or it was called twice.
> - Error-handler signatures gain a leading user context: `void (*)(void *ctx, OCI_Error *err)`; the typedef is now named `OCI_ErrorHandler` (`POCI_ERROR` is aliased in `compat.h`). Pass the context to `OCI_EnvironmentCreate` immediately after the handler (`NULL` when unused).
> - `OCI_ENV_EVENTS` now implies `OCI_ENV_THREADED`: notification delivery is inherently concurrent, so an events environment is always threaded even if the threaded flag was not passed. No action needed — this normalizes what was already true at runtime.
> - New mode modifier `OCI_ENV_NO_MUTEX` (advanced): combined with `OCI_ENV_THREADED` it selects the externally serialized tier — neither Oracle nor OCILIB engages any mutex, valid only when the application fully serializes the environment itself (typically one environment per worker thread). It requires `OCI_ENV_THREADED` and is incompatible with `OCI_ENV_EVENTS`; invalid combinations fail creation with `OCI_ERR_INVALID_COMBINATION`.
> - New `OCI_EnvironmentGetMode(env)` returns the effective mode (after normalization). See the `concurrency` documentation page for the full threading-tier contract — sharing rules, connection domains, thread-local errors, callback threading.

---

## 3. Step 2 — Thread `OCI_Environment*` through the API

Once you hold an `env`, a large group of functions take it as their **first parameter**.
The rule of thumb:

> **Pass `env` to any function that does not already receive a "parent" handle**
> (`OCI_Connection*`, `OCI_TypeInfo*`, `OCI_Statement*`, `OCI_Pool*`, …).
> Objects that belong to another handle keep their old signature.

### 3.1 Functions that gained `OCI_Environment *env` as the first parameter

**Library-level queries and settings** (previously took no context or a different arg):

```c
OCI_UInt32     OCI_EnvironmentGetOCICompileVersion(OCI_Environment *env);
OCI_UInt32     OCI_EnvironmentGetOCIRuntimeVersion(OCI_Environment *env);
OCI_ImportMode OCI_EnvironmentGetImportMode(OCI_Environment *env);
OCI_Charset    OCI_EnvironmentGetCharset(OCI_Environment *env);
OCI_UInt64     OCI_EnvironmentGetStats(OCI_Environment *env, OCI_Stat stat); /* see §16 */
OCI_Boolean    OCI_EnvironmentEnableWarnings(OCI_Environment *env, OCI_Boolean value);
OCI_Boolean    OCI_EnvironmentSetErrorHandler(OCI_Environment *env, OCI_ErrorHandler handler, void *ctx);
OCI_Boolean    OCI_EnvironmentSetHAHandler(OCI_Environment *env, OCI_HAHandler handler, void *ctx);
const OCI_Char*   OCI_EnvironmentGetLocaleString(OCI_Environment *env, OCI_LocaleCode code);
OCI_Boolean    OCI_EnvironmentSetFormat(OCI_Environment *env, OCI_FormatType type, const OCI_Char *format);
const OCI_Char*   OCI_EnvironmentGetFormat(OCI_Environment *env, OCI_FormatType type);
OCI_Boolean    OCI_DatabaseChangePassword(OCI_AuthInfo *auth,
                                   const OCI_Char *db, const OCI_Char *new_pwd);
```

New functions that also take `env` (no v4 equivalent — see §11):

```c
OCI_Boolean OCI_EnvironmentSetSubscriptionPort(OCI_Environment *env, OCI_UInt32 port);
OCI_UInt32  OCI_EnvironmentGetSubscriptionPort(OCI_Environment *env);
```

> **Connections and pool creation/acquisition do NOT appear here.** They do not
> take an environment parameter at all in v5: they were redesigned around the
> new `OCI_AuthInfo` authentication handle, which carries the environment with
> it. That is a redesign of its own — see Step 3 (next section).

**Standalone datatype objects** (previously took `OCI_Connection *con` — now owned by
the environment, not a connection):

```c
OCI_Date*      OCI_DateCreate(OCI_Environment *env);
OCI_Date**     OCI_DateArrayCreate(OCI_Environment *env, OCI_UInt32 nbelem);

OCI_Number*    OCI_NumberCreate(OCI_Environment *env);
OCI_Number**   OCI_NumberArrayCreate(OCI_Environment *env, OCI_UInt32 nbelem);

OCI_Timestamp*   OCI_TimestampCreate(OCI_Environment *env, OCI_TimestampType type);
OCI_Timestamp**  OCI_TimestampArrayCreate(OCI_Environment *env, OCI_TimestampType type,
                                          OCI_UInt32 nbelem);

OCI_Interval*    OCI_IntervalCreate(OCI_Environment *env, OCI_IntervalType type);
OCI_Interval**   OCI_IntervalArrayCreate(OCI_Environment *env, OCI_IntervalType type,
                                         OCI_UInt32 nbelem);

OCI_Vector*      OCI_VectorCreate(OCI_Environment *env);
OCI_Vector**     OCI_VectorArrayCreate(OCI_Environment *env, OCI_UInt32 nbelem);
```

Vectors are client-side descriptor objects like the other standalone datatypes. Creating
and manipulating a vector requires only a sufficiently recent Oracle client (23.4+;
23.7+ for sparse-vector conversion). A database server supporting `VECTOR` is still
required when the vector is bound, registered, or fetched through SQL.

**Hash tables, database control:**

```c
OCI_HashTable* OCI_HashTableCreate(OCI_Environment *env, OCI_UInt32 size, OCI_HashType type);

OCI_Boolean OCI_DatabaseStartup(OCI_Environment *env, OCI_AuthInfo *auth,
                                const OCI_Char *db,
                                OCI_DatabaseStartMode start_mode,
                                OCI_DatabaseStartFlag start_flag, const OCI_Char *spfile);

OCI_Boolean OCI_DatabaseShutdown(OCI_Environment *env, OCI_AuthInfo *auth,
                                 const OCI_Char *db,
                                 OCI_DatabaseShutdownMode shut_mode,
                                 OCI_DatabaseShutdownFlag shut_flag);
```

> **Database startup/shutdown authentication changed shape.** The `user`/`pwd`/`sess_mode`
> scalar arguments are replaced by an authentication information handle, which must belong
> to the given environment and carry `OCI_SESSION_SYSDBA | OCI_SESSION_PRELIM_AUTH` or
> `OCI_SESSION_SYSOPER | OCI_SESSION_PRELIM_AUTH` — preliminary authentication is now
> supplied explicitly by the caller instead of being added internally. OCILIB normalizes
> it away for the phases where Oracle does not use it, so the same handle can drive both
> startup and shutdown. Proxy authentication, sharding keys and token material are rejected.
```

### 3.2 Functions that did NOT change their first parameter

These still take a parent handle — **do not** add `env` here:

```c
OCI_StatementCreate(OCI_Connection *con);
OCI_LobCreate / OCI_LobArrayCreate        (OCI_Connection *con, OCI_LobType, ...);
OCI_FileCreate / OCI_FileArrayCreate      (OCI_Connection *con, OCI_FileType, ...);
OCI_LongCreate                            (OCI_Statement *stmt, OCI_LongType);
OCI_CollectionCreate                            (OCI_TypeInfo *typinf);
OCI_MessageCreate                            (OCI_TypeInfo *typinf);
OCI_EnqueueCreate / OCI_DequeueCreate           (OCI_TypeInfo *typinf, const OCI_Char *name);
OCI_AgentCreate                           (OCI_Connection *con, const OCI_Char *name, const OCI_Char *address);
OCI_DirectPathCreate                         (OCI_TypeInfo *typinf, ...);
OCI_TypeInfoGet                           (OCI_Connection *con, const OCI_Char *name, OCI_TypeInfoType);
OCI_TransactionCreate                     (OCI_Connection *con, OCI_UInt32 timeout, OCI_TransactionMode mode, OCI_XID *pxid);
```

The following constructors **dropped their `OCI_Connection*` argument** — the owning
connection is now deduced from the `OCI_TypeInfo` handle itself:

```c
OCI_ObjectCreate(OCI_TypeInfo *typinf);
OCI_ObjectArrayCreate(OCI_TypeInfo *typinf, OCI_UInt32 nbelem);
OCI_ReferenceCreate(OCI_TypeInfo *typinf);
OCI_ReferenceArrayCreate(OCI_TypeInfo *typinf, OCI_UInt32 nbelem);
OCI_CollectionArrayCreate(OCI_TypeInfo *typinf, OCI_UInt32 nbelem);
```

### 3.3 Recovering an environment from a handle

If you need the environment inside a callback or deep in call stacks, use the new helper:

```c
OCI_Environment* OCI_HandleGetEnvironment(void *handle);   /* any OCILIB handle */
```

---

## 4. Step 3 — Authentication redesign: the `OCI_AuthInfo` handle

v4 passed authentication material as loose parameters of connection creation:
`user`, `pwd` and a `mode` bitfield. v5 centralizes **all** authentication and
session-routing material in a single object — the `OCI_AuthInfo` handle — which
also carries the new v5 capabilities (proxy authentication, token
authentication, sharding keys). Connection creation is reduced to two
parameters: the authentication handle and the database.

> **Why this matters for migration:** every connection and pool creation call
> in your program changes shape. The transformation is mechanical and
> compile-time checked — but it is *not* optional and there are no
> compatibility aliases for it.

### 4.1 The new model

```c
OCI_AuthInfo *auth = OCI_AuthInfoCreate(env);      /* create on your environment */
OCI_AuthInfoSetCredentials(auth, user, pwd);       /* populate — setters only    */
OCI_Connection *con = OCI_ConnectionCreate(auth, db);
OCI_AuthInfoFree(auth);                            /* release when done          */
```

Key facts:

- The handle is **write-only**: it is populated exclusively through
  `OCI_AuthInfoSet*()` setters; there are no getters.
- **Scalar values are retained copies** — memory passed to the setters only
  needs to outlive the setter call, and scalar material needed by the connection
  or pool is copied again at creation time. You may free the handle immediately
  after creation, or keep and reuse it for any number of connections and pools.
- **Object references are retained borrowed references** — proxy connections,
  sharding keys and token callback context pointers are not owned by the handle.
  They must remain valid for the lifetime documented on the corresponding
  setter or creation operation.
- `OCI_AuthInfoClone()` creates a new handle with independent retained copies of
  the scalar authentication material. Proxy connections, sharding keys and token
  callback context pointers remain retained borrowed references and must outlive
  the operations that use them.
- The **environment is derived from the handle** — `OCI_ConnectionCreate()` and
  `OCI_PoolCreate()` have *no* environment parameter at all.
- `NULL` is **not** a valid authentication handle. External (operating system)
  authentication — v4's empty/NULL user+password — is expressed by an **empty**
  handle (no `OCI_AuthInfoSetCredentials()` call).
- Invalid combinations are rejected **up front** at creation time with
  `OCI_ERR_INVALID_COMBINATION` instead of surfacing as server errors or being
  silently ignored.

### 4.2 Exact rules — `OCI_ConnectionCreate`

| v4 | v5 |
|----|----|
| `OCI_ConnectionCreate(db, user, pwd, mode)` | `OCI_ConnectionCreate(auth, db)` |

Migration recipe per call site:

1. Before the call, create the handle: `OCI_AuthInfo *auth = OCI_AuthInfoCreate(env);`
2. If `user`/`pwd` are real credentials: `OCI_AuthInfoSetCredentials(auth, user, pwd);`
   — if both are NULL or empty (external authentication), skip this call entirely.
3. If `mode` is not `OCI_SESSION_DEFAULT`: `OCI_AuthInfoSetSessionMode(auth, mode);`
   — if it is `OCI_SESSION_DEFAULT`, skip this call entirely (the zero state of
   the handle already means a default session).
4. Replace the call: `OCI_ConnectionCreate(auth, db)`.
5. After creation: `OCI_AuthInfoFree(auth);` — or keep the handle and reuse it
   for further connections/pools before freeing it.

### 4.3 Before / after examples

**Standard connection:**

```c
/* v4 */
cn = OCI_ConnectionCreate(OCI_TEXT("db"), OCI_TEXT("usr"), OCI_TEXT("pwd"), OCI_SESSION_DEFAULT);

/* v5 */
OCI_AuthInfo *auth = OCI_AuthInfoCreate(env);
OCI_AuthInfoSetCredentials(auth, OCI_TEXT("usr"), OCI_TEXT("pwd"));
cn = OCI_ConnectionCreate(auth, OCI_TEXT("db"));

/* on failure, inspect OCI_GetLastError() BEFORE the cleanup below:
   every OCILIB call, including OCI_AuthInfoFree(), resets the thread error */

OCI_AuthInfoFree(auth);
```

**Administrative connection (SYSDBA):**

```c
/* v4 */
cn = OCI_ConnectionCreate(OCI_TEXT("db"), OCI_TEXT("sys"), OCI_TEXT("pwd"), OCI_SESSION_SYSDBA);

/* v5 */
OCI_AuthInfo *auth = OCI_AuthInfoCreate(env);
OCI_AuthInfoSetCredentials(auth, OCI_TEXT("sys"), OCI_TEXT("pwd"));
OCI_AuthInfoSetSessionMode(auth, OCI_SESSION_SYSDBA);
cn = OCI_ConnectionCreate(auth, OCI_TEXT("db"));

/* on failure, inspect OCI_GetLastError() BEFORE the cleanup below:
   every OCILIB call, including OCI_AuthInfoFree(), resets the thread error */

OCI_AuthInfoFree(auth);
```

**External authentication (`connect /`, including `/ as sysdba`):**

```c
/* v4 */
cn = OCI_ConnectionCreate(OCI_TEXT("db"), OCI_TEXT(""), OCI_TEXT(""), OCI_SESSION_DEFAULT);

/* v5 — an empty handle means external authentication */
OCI_AuthInfo *auth = OCI_AuthInfoCreate(env);
cn = OCI_ConnectionCreate(auth, OCI_TEXT("db"));

/* on failure, inspect OCI_GetLastError() BEFORE the cleanup below:
   every OCILIB call, including OCI_AuthInfoFree(), resets the thread error */

OCI_AuthInfoFree(auth);

/* v5 — external + administrative mode, i.e. connect / as sysdba */
OCI_AuthInfo *auth = OCI_AuthInfoCreate(env);
OCI_AuthInfoSetSessionMode(auth, OCI_SESSION_SYSDBA);
cn = OCI_ConnectionCreate(auth, OCI_TEXT("db"));

/* on failure, inspect OCI_GetLastError() BEFORE the cleanup below:
   every OCILIB call, including OCI_AuthInfoFree(), resets the thread error */

OCI_AuthInfoFree(auth);
```

### 4.4 Exact rules — `OCI_PoolCreate`

| v4 | v5 |
|----|----|
| `OCI_PoolCreate(db, user, pwd, type, mode, min_con, max_con, incr_con)` | `OCI_PoolCreate(auth, db, type, min_con, max_con, incr_con)` |

Same recipe: user/password go into `OCI_AuthInfoSetCredentials()` and the pool
session mode into `OCI_AuthInfoSetSessionMode()` on the handle. The pool reads
its mode from the handle **at creation time** — there is no per-acquisition
mode anymore (see below).

### 4.5 Exact rules — `OCI_PoolGetConnection`

| v4 | v5 |
|----|----|
| `OCI_PoolGetConnection(pool, tag)` | `OCI_PoolGetConnection(pool, tag, auth)` |

For the common case pass `NULL` as the trailing `auth` — behaviour is unchanged.
The optional per-acquisition handle is a **new capability**, not a migration
requirement (see §4.7). If you use it, two validation rules reject silently
wrong usage up front:

- **Credential overrides are rejected on connection pools and homogeneous
  session pools** (pools created with base credentials), because Oracle silently
  ignores them there — per-acquisition identities require a session pool created
  *without* base credentials.
- **Proxy identities are rejected on homogeneous session pools** — Oracle does
  not support proxy sessions from them; pooled proxy authentication requires a
  session pool created without base credentials, with the application server
  credentials *and* the client identity supplied together per acquisition.
- **A non-default session mode is rejected** at acquisition time — the pool mode
  governs all its sessions uniformly.
- **Sharding keys and proxy identities are rejected at pool creation** — they
  are inherently per-acquisition material.

### 4.6 Session mode details

`OCI_AuthInfoSetSessionMode()` accepts the same `OCI_SESSION_*` bit values as
v4's `mode` parameter (`OCI_SESSION_SYSDBA`, `OCI_SESSION_SYSOPER`,
`OCI_SESSION_SYSASM`, `OCI_SESSION_SYSBKP`, `OCI_SESSION_SYSDGD`,
`OCI_SESSION_SYSKMT`, `OCI_SESSION_SYSRAC`, `OCI_SESSION_PRELIM_AUTH`). The
setter validates the bit combination immediately: mutually exclusive
administrative privilege bits (e.g. `SYSDBA|SYSOPER`) are rejected at setter
time, and preliminary authentication requires an administrative privilege bit.
(Reminder: `OCI_SESSION_XA` no longer exists — see §14.)

### 4.7 New authentication capabilities (no v4 equivalent — nothing to migrate)

These are **new features** you can adopt after migrating — all are setters on
the same handle:

- **Proxy authentication (n-tier middle tier)** —
  `OCI_AuthInfoSetProxyClientName()` / `OCI_AuthInfoSetProxyDistinguishedName()` /
  `OCI_AuthInfoSetProxyCertificate()` / `OCI_AuthInfoSetProxyInitialRoles()`:
  the end-user identity multiplexed through an application server session
  authenticated with its own credentials. Notes: certificate-based proxy
  authentication is deprecated by Oracle; initial client roles are only honored
  for shared sessions and are rejected otherwise. `OCI_AuthInfoSetProxyConnection()`:
  lightweight shared sessions multiplexed on the application server's physical
  connection — they cannot carry their own credentials, tokens or sharding keys,
  and the proxy connection must be a regular standalone connection. On
  heterogeneous session pools the application server credentials and the proxy
  identity are supplied together per acquisition through the
  `OCI_PoolGetConnection()` authentication handle.
- **Token authentication** — `OCI_AuthInfoSetBearerToken()` (OAuth2 / Microsoft
  Entra ID; requires Oracle client 19.16+ or 23ai+ — not supported on 21c),
  `OCI_AuthInfoSetIAMToken()` (OCI IAM proof-of-possession token plus its PEM
  private key; requires Oracle client 19.13+, 21.5+ with a limited feature set,
  or 23ai+), `OCI_AuthInfoSetTokenCallback()` (token renewal — a `void`
  callback that reports failure by leaving the renewal token unset; session
  pools only, and requires an initial token). Token authentication cannot be combined
  with password credentials; tokens and sharding keys cannot be combined with
  preliminary authentication or administrative modes other than plain SYSDBA.
- **Sharding keys** — `OCI_AuthInfoSetShardingKeys()`: shard routing directives
  for standalone connections, or per-acquisition routing on pools.

### 4.7a Choosing where authentication material belongs

| Scenario | Pool type | Material at pool creation | Material at acquisition |
|---|---|---|---|
| Same database user, many reusable sessions | `OCI_POOL_CONNECTION`, or `OCI_POOL_SESSION` when tagging/session reuse matters | base user/password | `NULL` |
| Application server proxying end users | `OCI_POOL_SESSION` created **without** base credentials | none (heterogeneous pool) | application-server credentials + proxy client identity |
| Shard-routed acquisition | supported pool type for the application topology | base credentials when identity is fixed; no sharding keys | sharding key / super-sharding key only |
| Token-authenticated pool | `OCI_POOL_SESSION` | initial token and optional renewal callback | `NULL`; token material is pool-wide |
| Different database users through one pool | `OCI_POOL_SESSION` created **without** base credentials | none (heterogeneous pool) | user/password for the acquired identity |

The rule of thumb is: **shared identity and pool-wide security material belong at
creation; routing directives and end-user identity belong at acquisition.** Supplying
material in the wrong place is rejected because it would otherwise be silently ignored
or create the wrong session shape.

### 4.8 Mechanical transformation summary (for automated migration)

```
OCI_ConnectionCreate(DB, USER, PWD, MODE)  =>
    create auth on env;
    unless USER and PWD are both NULL/empty:  OCI_AuthInfoSetCredentials(auth, USER, PWD)
    unless MODE is OCI_SESSION_DEFAULT:       OCI_AuthInfoSetSessionMode(auth, MODE)
    OCI_ConnectionCreate(auth, DB);
    OCI_AuthInfoFree(auth)   (after creation — or reuse the handle first)

OCI_PoolCreate(DB, USER, PWD, TYPE, MODE, MIN, MAX, INCR)  =>
    same auth preparation;
    OCI_PoolCreate(auth, DB, TYPE, MIN, MAX, INCR);
    OCI_AuthInfoFree(auth)

OCI_PoolGetConnection(POOL, TAG)  =>  OCI_PoolGetConnection(POOL, TAG, NULL)
```

Common pitfalls:

- **Do not** pass `env` to `OCI_ConnectionCreate` / `OCI_PoolCreate` — there is
  no environment parameter; it is derived from the handle.
- **Do not** free the handle *before* creation — only after (scalar values are
  retained copies at creation time).
- **Do not** pass `NULL` as the handle — use an empty handle for external
  authentication.
- When several connections in a row share the same credentials, prefer creating
  the handle once, using it for every creation, and freeing it once at the end.

---

## 5. Step 4 — All indexes are now 0-based (the silent trap)

In v4 every index in the C API was 1-based. In v5 **all index parameters and
index-returning functions are 0-based**, and lookups that can miss return
`OCI_Int32` with **`-1`** as the "not found / no position" sentinel instead of
`0`.

> **This is the highest-risk change in v5.** `coll[1]`, `OCI_GetString(rs, 1)`,
> `for (i = 1; i <= n; ++i)` all still compile — they just read the *wrong* element.
> The compiler will not flag a single site. Audit every literal index and every
> index loop deliberately.

### Index parameters — now 0-based

| API group | What changed |
|-----------|--------------|
| Resultset columns | `OCI_ResultsetGetColumn(rs, i)`, `OCI_Get*(rs, i)` getters (`OCI_ResultsetGetInt32`, `OCI_ResultsetGetString`, `OCI_ResultsetIsColumnNull`, `OCI_ResultsetGetRaw`, `OCI_ResultsetGetDataSize`, `OCI_ResultsetGetDataLength`, `OCI_ResultsetGetStruct`, …), `OCI_ResultsetFetchSeek(rs, OCI_SFD_ABSOLUTE, i)` |
| Type info columns | `OCI_TypeInfoGetColumn(typinf, i)` |
| Binds | `OCI_StatementGetBind(stmt, i)`; array element position `pos` of `OCI_BindSetNullAtPos`, `OCI_BindSetNotNullAtPos`, `OCI_BindIsNullAtPos`, `OCI_BindSetDataSizeAtPos`, `OCI_BindGetDataSizeAtPos` (scalar binds use position `0`) |
| Collections | `OCI_CollGetElem`, `OCI_CollSetElem`, `OCI_CollDeleteElem` |
| Direct path | `OCI_DirectPathSetColumn(dp, i,…)` and the row/column arguments of `OCI_DirectPathSetEntry`/`GetEntry`/`GetEntryCount` |

### Return values — new 0-based or `-1` semantics

| v4 | v5 |
|----|----|
| `OCI_GetColumnIndex`, `OCI_GetBindIndex` — `unsigned int`, 1-based, `0` = miss | `OCI_Int32` — **0-based** index, **`-1`** = miss |
| `OCI_GetCurrentRow` — 1-based, `0` = unfetched | `OCI_Int32` — **0-based**, **`-1`** = unfetched/empty |
| `OCI_ErrorGetRow` — 1-based array-DML row, `0` = unrelated | `OCI_Int32` — **0-based**, **`-1`** = unrelated |
| `OCI_DirPathGetErrorRow`, `OCI_DirPathGetErrorColumn` — 1-based | **0-based** (**`-1`** is the "no error" sentinel) |
| `OCI_GetSqlErrorPos` — 1-based | **0-based** character offset; `(OCI_UInt32)-1` = no parse error |

> Note: some underlying OCI primitives (`OCICollGetElem`, `OCIParamGet`, batch
> error rows, `OCI_ATTR_ROWID`-style parameters) keep their own conventions;
> OCILIB translates internally, so application code should always think
> 0-based.

---

## 6. Step 5 — Unchanged signatures, changed behaviour

> **Warning:** a migration is not only about signatures. Several functions kept
> exactly the same prototype in v5 but behave differently. The compiler will **not**
> flag these — audit them deliberately.

1. **`OCI_GetLastError(void)`** — same prototype, different semantics. In v4 it
   returned the *global* last error unless you opted into thread-local errors with
   `OCI_ENV_CONTEXT`. In v5 it **always** returns the calling thread's `OCI_Error`;
   the flag is gone and there is no global error slot. Code that read "the last error
   produced anywhere" must be reworked to read errors on the thread that produced them.
2. **`OCI_EnvironmentEnableWarnings(env, value)`** — beyond the new `env`
   parameter, warnings are now scoped per-environment; enabling them no longer
   affects other environments.
   Disabled warnings are also suppressed at emission time. In v4 they were still
   recorded internally and could invoke the error handler even though
   `OCI_GetLastError()` hid them. In v5 no `OCI_Error` is created for a disabled
   warning, the error handler is not invoked, and no warning diagnostic is logged.
   Enable warnings on the environment if the application wants warning notifications.
   The setting is evaluated when the warning is raised; toggling it later does not
   retroactively hide or reveal the diagnostic.
3. **Row-level change notifications now fire.** `OCI_SubscriptionCreate` with
   `OCI_CNT_ROWS` now actually delivers per-row events with rowids — previously they
   were silently dropped. Audit notification handlers for assumptions.
4. **AQ dequeue registration is atomic.** `OCI_DequeueSubscribe` registers all queues
   in one `OCISubscriptionRegister` call — fixes `ORA-24915` from repeated listener
   starts.
5. **`OCI_EnvironmentFree` child cleanup is only a safety net.** It attempts to
   dispose registered arrays, subscriptions, connections, and pools not explicitly
   freed; statements and other children of those objects are released through their
   parents. Standalone datatype objects (dates, timestamps, numbers, intervals,
   vectors, LOBs, files, objects, collections, sharding keys, ...) are **not**
   covered by that mechanism and must be freed first. Regardless of cleanup behavior,
   using any object after its environment has been freed is invalid.
6. **Vector errors are environment-scoped.** Because vectors no longer carry a
   connection, `OCI_ErrorGetConnection()` returns `NULL` for errors raised directly
   by vector descriptor operations. SQL errors still surface through the statement
   or connection that caused them.
7. **`OCI_StatementGetBindIndex` no longer reports registered binds.** In v4, names created
   by `OCI_StatementRegisterXxx()` leaked through the shared name map: the call returned a
   `rbinds[]` position that could not be fed back into `OCI_StatementGetBind()` (which only
   indexes `ubinds[]`). In v5 it returns **`-1`** for register names — as was always
   intended; registers are out-params, not binds. Code relying on the leaked index
   should iterate register results via `OCI_StatementExecutePrepared()` + `OCI_StatementGetResultset()`/
   `OCI_RegisterGetXxx()` instead.
8. **`OCI_TypeInfoGet` wrong-kind probes now record an error.** Probing an existing
   object with the wrong `OCI_TypeInfoType` (e.g. a view probed with `OCI_TIF_TABLE`)
   still returns `NULL`, but now records error `OCI_ERR_TYPEINFO_DATATYPE` (library
   category) retrievable with `OCI_GetLastError()`; in v4 the failure was silent —
   `NULL` with no error. Nonexistent objects are unchanged: they still surface
   `ORA-04043` from the Oracle client.
9. **`OCI_IPC_*` values were renumbered** (and thread/mutex/thread-key IDs removed).
   Never hard-code the numeric values; use the macros.
10. **`OCI_Environment` is public but opaque** — you never dereference it.
11. **One environment per application** is the documented pattern, but multiple
   environments are supported (each loads its own OCI symbol table). Two environments
   can even load *different* OCI client libraries. Object provenance is the
   application's responsibility: OCILIB does not systematically validate at runtime
   that composed objects were created from the same environment, connection, or
   statement. Do not mix independent handle hierarchies unless an API explicitly
   documents that combination as supported.
12. **New opt-in logging.** Set environment variables before `OCI_EnvironmentCreate`:
    - `OCILIB_LOG_LEVEL` — `NONE` (default), `ERROR`, `WARN`, `INFO`, `DEBUG`, `TRACE`
    - `OCILIB_LOG_CAT` — `LIB`, `MEM`, `OCI`, `ALL` (default `ALL`)
    - `OCILIB_LOG_OUTPUT` — `STDERR` (default), `STDOUT`, or a file path

    Or configure it programmatically at runtime with `OCI_LogSetConfiguration()`:
    one `OCI_LogConfig` struct covers level, categories, text output and an
    `OCI_LogHandler` callback that receives structured `OCI_LogMessage` lines —
    the bridge into application logging systems. The call atomically replaces
    the whole configuration or fails without touching it.

13. **Concurrent error diagnostics are now isolated per operation** — in threaded
    environments, operations on intrinsically shared paths (pool checkout,
    subscription processing, cross-thread break, environment-scoped scalar
    operations, ...) previously shared embedded OCI error handles across threads
    and could corrupt or misattribute each other's error state. Each operation
    now leases a private error handle for the duration of the call, so
    `OCI_GetLastError()` on a given thread always reflects that thread's own
    failure even under concurrency. This is a correctness fix, not something to
    migrate — but if you had workarounds for misattributed errors, they are no
    longer needed.

14. **Opt-in improved client multithreading mode (Oracle 21c+)** — setting the
    `OCILIB_ENABLE_THREADED_V2` environment variable before
    `OCI_EnvironmentCreate` selects the improved multithreading mode introduced
    in the Oracle 21c client (measured ~60% throughput gain on concurrent pooled
    workloads). The mode first appears in the 21.3 client release: it requires
    compiling against a 21.3+ client SDK (it compiles out silently on older
    SDKs) and a 21.3+ client at runtime. Restricted to applications that create their environment(s) once
    and never recreate one after destruction: current clients corrupt
    process-wide state when an environment using the new mode that owned a
    connection is destroyed and another environment is created afterwards
    (Oracle client defect — the recreation crashes inside the client). Default
    remains the classic threading implementation.

---

## 7. Step 6 — Error model: type, category and code are now separate

v4 conflated the **error type** (error vs warning) and the **origin** (Oracle vs
OCILIB) in the single `OCI_ErrorGetType()` result, and split the error code
across two getters. v5 exposes three independent axes:

| Axis | v4 | v5 |
|------|----|----|
| Type | `OCI_ErrorGetType()` → `OCI_ERR_WARNING` | `OCI_ErrorGetType()` → `OCI_ERR_TYPE_ERROR` / `OCI_ERR_TYPE_WARNING` |
| Origin | `OCI_ErrorGetType()` → `OCI_ERR_ORACLE` / `OCI_ERR_OCILIB` | `OCI_ErrorGetCategory()` → `OCI_ERR_CAT_LIB` / `OCI_ERR_CAT_OCI` / `OCI_ERR_CAT_JZN` |
| Code | `OCI_ErrorGetOCICode()` / `OCI_ErrorGetInternalCode()` | `OCI_ErrorGetCode()` — code in the category's namespace |

### Exact rules

| v4 | v5 |
|----|----|
| `OCI_ErrorGetType(e) == OCI_ERR_ORACLE` | `OCI_ErrorGetCategory(e) == OCI_ERR_CAT_OCI` |
| `OCI_ErrorGetType(e) == OCI_ERR_OCILIB` | `OCI_ErrorGetCategory(e) == OCI_ERR_CAT_LIB` |
| `OCI_ErrorGetType(e) == OCI_ERR_WARNING` | `OCI_ErrorGetType(e) == OCI_ERR_TYPE_WARNING` |
| `OCI_ErrorGetOCICode(e)` | `OCI_ErrorGetCode(e)` (category `OCI_ERR_CAT_OCI`) |
| `OCI_ErrorGetInternalCode(e)` | `OCI_ErrorGetCode(e)` (category `OCI_ERR_CAT_LIB`) |

- **Removed constants:** `OCI_ERR_ORACLE`, `OCI_ERR_OCILIB`, `OCI_ERR_WARNING`.
- **Removed functions:** `OCI_ErrorGetOCICode()`, `OCI_ErrorGetInternalCode()`.
- **New functions:**
  `OCI_ErrorCategory OCI_ErrorGetCategory(OCI_Error *err)`,
  `OCI_ErrorCode OCI_ErrorGetCode(OCI_Error *err)`, and
  `const OCI_Char *OCI_ErrorGetMessage(OCI_Error *err)`.
- `OCI_ErrorGetString()` keeps returning the composed diagnostic
  (`Error occurred at <location>: <source message>`). The additive
  `OCI_ErrorGetMessage()` returns only the source message emitted by the
  originating subsystem; it never returns NULL (an empty string means no active
  error message). Oracle source messages carry their native `ORA-XXXXX:` /
  `JZN-XXXXX:` prefix. OCILIB source messages now carry a uniform five-digit
  `LIB-XXXXX:` prefix derived from `OCI_ErrorGetCode()` — for example
  `LIB-00007: A null connection has been provided` — so composed library-error
  strings gain that prefix too.
- `OCI_ErrorGetType()` keeps its name but now returns an `OCI_ErrorType`
  (a `OCI_UInt32` typedef) holding only the error type: `OCI_ERR_TYPE_ERROR` or
  `OCI_ERR_TYPE_WARNING`.
- **New typedefs:** `OCI_ErrorType` (error type), `OCI_ErrorCategory` (origin),
  `OCI_ErrorCode` (unified code) — all `OCI_UInt32` aliases.
- **New category:** `OCI_ERR_CAT_JZN` — errors raised by the Oracle JSON DOM
  (JZN) layer; `OCI_ErrorGetCode()` then returns the JZN `jsonerr` code.
- `OCI_ErrorGetCode()` returns a single code whose namespace is given by the
  category: ORA-XXXXX for `OCI_ERR_CAT_OCI`, an `OCI_ERR_*` internal code for
  `OCI_ERR_CAT_LIB`, a JZN `jsonerr` for `OCI_ERR_CAT_JZN`.
- **Last-error lifetime rule:** every OCILIB call, including `*Free` cleanup calls,
  resets the calling thread's last-error slot on entry. Read or copy the error
  immediately after the failing call and before any other OCILIB call. Prefer the
  error handler callback as the primary diagnostics mechanism.

### Source handles are borrowed diagnostics

`OCI_ErrorGetConnection()` and `OCI_ErrorGetStatement()` return non-owning
source handles. They do not extend the lifetime of the underlying connection or
statement and must not be stored or used after that source object has been freed.
For deferred processing, copy the scalar/string diagnostic fields needed by the
application — type, category, code, message and row — or keep the source object
alive until error handling is complete.

### Error handler example

```c
/* v4 */
void err_handler(OCI_Error *err)
{
    if (OCI_ErrorGetType(err) == OCI_ERR_ORACLE)
        printf("ORA-%d: %s\n", OCI_ErrorGetOCICode(err), OCI_ErrorGetString(err));
    else if (OCI_ErrorGetType(err) == OCI_ERR_OCILIB)
        printf("OCILIB-%d: %s\n", OCI_ErrorGetInternalCode(err), OCI_ErrorGetString(err));
}

/* v5 */
void err_handler(void *ctx, OCI_Error *err)
{
    (void) ctx;

    if (OCI_ErrorGetType(err) == OCI_ERR_TYPE_WARNING)
        return; /* warning — OCI_ErrorGetCategory() still identifies the origin */

    if (OCI_ErrorGetCategory(err) == OCI_ERR_CAT_OCI)
        printf("ORA-%u: %s\n", OCI_ErrorGetCode(err), OCI_ErrorGetString(err));
    else
        printf("OCILIB-%u: %s\n", OCI_ErrorGetCode(err), OCI_ErrorGetString(err));
}
```

> All old type constants and both old code getters are gone, so every affected
> call site fails to compile — the compiler will find them all. Just beware
> code that hard-coded the *numeric* values (`OCI_ERR_WARNING` was `3`;
> `OCI_ERR_TYPE_WARNING` is `2`).

---

## 8. Step 7 — `boolean` → `OCI_Boolean`, new scalar typedefs

### 7.1 `boolean` is gone entirely

v4 exported `#define boolean int`, which collided with other libraries and polluted
every translation unit. v5 uses a real typedef:

```c
typedef int OCI_Boolean;
```

`TRUE`/`FALSE` are unchanged. **There is no compatibility alias** — every `boolean`
in your code fails to compile and must be renamed to `OCI_Boolean` (a straight
textual rename; watch out for `struct boolean` fields if you had any).

### 7.2 Fixed-width typedefs

v5 introduces fixed-width integer typedefs in `platform.h`:

```c
typedef short              OCI_Int16;
typedef unsigned short     OCI_UInt16;
typedef int                OCI_Int32;
typedef unsigned int       OCI_UInt32;
typedef long long          OCI_Int64;
typedef unsigned long long OCI_UInt64;
typedef size_t             OCI_Size;
typedef float              OCI_Float;
typedef double             OCI_Double;
```

`big_int` and `big_uint` remain as compatibility typedefs in `platform.h`
(`typedef OCI_Int64 big_int; typedef OCI_UInt64 big_uint;`). Rename when
convenient; do not use the old names in new code.

Notes:

- `OCI_Int64`/`OCI_UInt64` are `long long`/`unsigned long long` on **every**
  supported platform — exactly what the old `big_int`/`big_uint` typedefs resolved
  to. `printf` specifiers (`%lld`/`%llu`), `OCI_ARG_OF` `_Generic` dispatch and the
  C++ `Get<>`/`Bind<>`/`Register<>` overload sets behave exactly as before.
- The old conditional fallback (`typedef int big_int` on compilers without 64-bit
  integers) is gone — the 64-bit types now always exist.
- `OCI_Int32`/`OCI_UInt32`/`OCI_Int16`/`OCI_UInt16` are used throughout the
  public API for numeric parameters and return values. `OCI_Size` covers byte
  sizes, buffer lengths and element counts in internal code.
- `OCI_Float`/`OCI_Double` are the single/double precision floating point
  types, used for float and double parameters and return values.
- `char` and `unsigned char` remain `char`/`unsigned char` — they denote
  characters and raw bytes, not integer quantities.

### 7.3 `otext` → `OCI_Char`, `OTEXT(x)` → `OCI_TEXT(x)`

The portable character type `otext` is renamed `OCI_Char`, and the string/char
literal macro `OTEXT(x)` is renamed `OCI_TEXT(x)`:

```c
/* v4 */
otext buffer[128];
otext *p = OTEXT("some text");

/* v5 */
OCI_Char buffer[128];
OCI_Char *p = OCI_TEXT("some text");
```

Nothing else changes: `OCI_Char` still maps to `char` in `OCI_CHARSET_MBCS`
builds and to `wchar_t` in `OCI_CHARSET_WIDE` builds, and `OCI_TEXT(x)` still
expands to `x` / `L ## x` respectively. Both old names are aliased in
`include/ocilibc/compat.h` (`#define otext OCI_Char` and
`#define OTEXT(x) OCI_TEXT(x)`), so existing code keeps compiling unchanged;
define `OCI_NO_COMPAT` to disable the aliases and let the compiler flag every
remaining occurrence. Unlike the `boolean` removal, this rename is therefore
**non-breaking** — but prefer the new names in new code.

---

## 9. Step 8 — `*2` suffixed functions renamed / removed

The cryptic v4 `2` suffix is gone in v5. There were **two different meanings** —
check which group each function you use belongs to.

### By-name accessors → `*ByName`

All "by column/bind name" getters changed `Xxx2` → `XxxByName`. Purely mechanical:

```c
OCI_GetString2(rs, "name")              → OCI_ResultsetGetStringByName(rs, "name")
OCI_GetInt2(rs, "id")                   → OCI_ResultsetGetInt32ByName(rs, "id")
OCI_GetColumn2(rs, name)                → OCI_ResultsetGetColumnByName(rs, name)
OCI_GetBind2(stmt, ":n")                → OCI_StatementGetBindByName(stmt, ":n")
OCI_IsNull2(rs, "col")                  → OCI_ResultsetIsColumnNullByName(rs, "col")
OCI_GetDataSize2(rs, "col")             → OCI_ResultsetGetDataSizeByName(rs, "col")
OCI_SetStructNumericType2(rs, "c", t)   → OCI_ResultsetSetStructNumericTypeByName(rs, "c", t)
```

Applies to every `OCI_GetXxx2` resultset getter (Number, Short, UnsignedShort, Int,
UnsignedInt, BigInt, UnsignedBigInt, String, Raw, Double, Float, Date, Timestamp,
Interval, Statement, Lob, File, Object, Coll, Ref, XmlType, Vector, Long).

### LOB read/write/append — counts variant is now the only one

The legacy count-returning `OCI_LobRead`/`OCI_LobWrite`/`OCI_LobAppend` were removed
(the first two were already `[OBSOLETE]` in v4). The former `*2` variants were
promoted to the primary names:

```c
/* v4 */                                        /* v5 */
unsigned int n;                                 OCI_UInt32 cc = len, bc = 0;
n = OCI_LobWrite(lob, buf, len);            →   OCI_LobWrite(lob, buf, &cc, &bc);
n = OCI_LobRead(lob, buf, SIZE);            →   OCI_LobRead(lob, buf, &cc, &bc);
```

- Signature: `OCI_Boolean OCI_LobRead(lob, buffer, OCI_UInt32 *char_count, OCI_UInt32 *byte_count)` — counts are in/out.
- For CLOBs use `char_count`; for BLOBs use `byte_count`. Passing `0` for the unused
  count on input lets OCILIB compute it.
- Return value moved to `OCI_Boolean` — check the out counts for the amount transferred.

### `OCI_CollGetElem2` removed

`OCI_CollectionGetElementByIndex(coll, index)` keeps the v4 behavior (`OCI_Element*` return, shared
slot owned by the collection). The redundant `OCI_CollGetElem2` was simply deleted —
if you used it, call `OCI_CollectionGetElementByIndex` instead.

---

## 10. Step 9 — Bind calls return `OCI_Bind*` and take a direction

All input bind-registration functions now:

- return the created `OCI_Bind*` handle instead of a boolean (`NULL` means failure)
- take a trailing `OCI_BindDirection direction` parameter
- treat that direction as immutable for the lifetime of the bind

`OCI_BindSetDirection()` has been removed. Direction is part of the bind definition,
not a mutable property. `OCI_BindGetDirection()` remains available for introspection.
`OCI_Register*` functions are unchanged — they still return `OCI_Boolean` and are
output-only registrations.

Affected: `OCI_BindBoolean`, `OCI_Bind{Number,Short,UnsignedShort,Int,UnsignedInt,BigInt,UnsignedBigInt,String,Raw,Double,Float,Date,Timestamp,Interval,Lob,File,Object,Vector,Coll,Ref,Statement,Long}` and all `OCI_BindArrayOf{…}` variants — or, in v5 names, every `OCI_StatementBind*` factory.

```c
/* v4 — input bind */
if (!OCI_BindInt(stmt, ":empno", &empno)) { /* fail */ }

/* v5 — input bind */
if (OCI_StatementBindInt32(stmt, OCI_TEXT(":empno"), &empno, OCI_BDM_IN) == NULL) { /* fail */ }
```

If v4 code adjusted the direction after binding, fold that direction into the bind
call and delete the setter call:

```c
/* v4 */
OCI_Bind *b = OCI_BindDouble(stmt, ":new_sal", &new_sal);
OCI_BindSetDirection(b, OCI_BDM_OUT);

/* v5 */
OCI_Bind *b = OCI_StatementBindDouble(stmt, OCI_TEXT(":new_sal"), &new_sal, OCI_BDM_OUT);
```

Choose the direction from the SQL dataflow:

| Direction | Use when |
|-----------|----------|
| `OCI_BDM_IN` | the host variable is only read by the statement — the common case for SQL input values |
| `OCI_BDM_OUT` | the server writes the placeholder and the initial host value is irrelevant |
| `OCI_BDM_IN_OUT` | the server both reads and writes the placeholder |

To change a bind's direction, rebind the placeholder with the desired direction.

**Compatibility:** the v4 bind-factory aliases in `include/ocilibc/compat.h` keep the
old argument count and forward with `OCI_BDM_IN_OUT`, matching the v4 default. Ordinary
v4 bind calls therefore still compile. Code that called `OCI_BindSetDirection()` does
not compile — migrate those call sites explicitly as shown above. Because those aliases
are function-like macros, taking the address of a bind factory requires using the real
`OCI_StatementBind*` name.

---

## 11. Step 10 — Notifications / AQ changes

### 10.1 Subscription port is now per-environment

v4 passed a `port` argument on every registration. v5 configures it once on the
environment, before the first subscription:

```c
OCI_Boolean OCI_EnvironmentSetSubscriptionPort(OCI_Environment *env, OCI_UInt32 port);
OCI_UInt32  OCI_EnvironmentGetSubscriptionPort(OCI_Environment *env);
```

### 10.2 `OCI_SubscriptionCreate` lost its `port` parameter, gained `ctx` and `mode`

```c
/* v4 */
OCI_SubscriptionRegister(con, name, type, handler, port, timeout);

/* v5 */
OCI_SubscriptionCreate(con, name, type, handler, ctx, mode, timeout);
```

`mode` is an `OCI_SubscriptionMode` (typed `OCI_UInt32` typedef): `OCI_SRM_DEFAULT`
(server initiates the notification listener connection — same as v4) or
`OCI_SRM_SECURE_NOTIFICATION` (client initiates it; requires Oracle client 12c+).
Use `OCI_SRM_DEFAULT` to keep v4 behavior.

### 10.3 Teardown is `OCI_SubscriptionFree`

```c
/* v4 */
OCI_SubscriptionUnregister(sub);

/* v5 */
OCI_SubscriptionFree(sub);
```

The operation still unregisters the server-side notification before releasing the
client-side subscription handle; the name now follows the same create/free lifecycle
model as the other v5 handle types. `compat.h` aliases the v4 name unless
`OCI_NO_COMPAT` is defined.

### 10.4 `OCI_DequeueSubscribe` is now a batch call

```c
/* v4 — one dequeue, explicit port */
OCI_DequeueSubscribe(dequeue, port, timeout, callback);

/* v5 — array of dequeues from a connection */
OCI_DequeueSubscribe(con, dequeues /* OCI_Dequeue** */, count, timeout, callback, ctx);
```

Build an `OCI_Dequeue*[]` array of the queues you want notifications for and register
them in a single call. Individual dequeues can still be unsubscribed with
`OCI_DequeueUnsubscribe()`; `OCI_DequeueFree()` auto-unsubscribes.

Lifecycle rules are explicit in v5:

- all entries are validated before any dequeue subscription state is changed;
- a dequeue that is already subscribed is rejected instead of being silently
  unsubscribed and re-registered — call `OCI_DequeueUnsubscribe()` first when
  replacement is intended;
- passing the same dequeue twice in one batch is rejected;
- if registration fails, no subscription is attached to the dequeues and OCILIB
  performs a best-effort rollback of partially registered Oracle handles;
- an empty consumer string is treated as no consumer when composing
  `[schema.]queue[:consumer]`, so it no longer produces an invalid trailing
  colon.

> `OCI_ENV_EVENTS` must still be passed to `OCI_EnvironmentCreate` for notifications.
> It cannot be enabled later on an existing environment; without it, registration
> fails when attempted because the Oracle client notification machinery was never
> started.

---

## 12. Step 11 — Removed threading API

All public threading primitives are gone. OCILIB internally uses ISO C11 `<threads.h>`,
and so should you — or `std::thread`/`std::mutex` in C++, pthreads, or Win32.

| Removed v4 API | Replacement |
|----------------|-------------|
| `OCI_MutexCreate()` / `OCI_MutexFree(m)` | `mtx_t m;` `mtx_init(&m, mtx_plain)` / `mtx_destroy(&m)` |
| `OCI_MutexAcquire(m)` / `OCI_MutexRelease(m)` | `mtx_lock(&m)` / `mtx_unlock(&m)` |
| `OCI_ThreadCreate()` / `OCI_ThreadFree(t)` | `thrd_t t;` / `(void)t` |
| `OCI_ThreadRun(t, proc, arg)` | `thrd_create(&t, proc, arg)` — note `thrd_start_t` is `int (*)(void*)`, not `void (*)(OCI_Thread*, void*)` |
| `OCI_ThreadJoin(t)` | `thrd_join(t, &res)` |
| `OCI_ThreadKeyCreate(name, dtor)` / `SetValue` / `GetValue` | `tss_t key;` `tss_create(&key, dtor)` / `tss_set` / `tss_get` |

Removed types: `OCI_Mutex`, `OCI_Thread`, `OCI_ThreadKey`.
Removed callback typedefs: `POCI_THREAD`, `POCI_THREADKEYDEST`.

> **Effort:** trivial if you only used `OCI_Mutex` for a critical section; more work if
> you built worker pools on `OCI_Thread`. The `OCI_ThreadKey` name→key registry has no
> direct equivalent — use a static `tss_t` per key instead.

Note: OCILIB is still thread-safe internally (`OCI_ENV_THREADED`); this change only
removes the *public* helper wrappers. The threading tiers and object-sharing rules
are now a documented contract — see the `concurrency` documentation page: default
mode for single-threaded use, `OCI_ENV_THREADED` for shared environments, and the
new advanced `OCI_ENV_NO_MUTEX` modifier for externally serialized environments
(one per worker thread) with zero internal mutex overhead.

---

## 13. Step 12 — Raw OCI handle accessors removed

All `OCI_HandleGet<…>` getters that leaked raw OCI handles are gone. Only one survives,
with a **new meaning**:

```c
/* v4 */ const void* OCI_HandleGetEnvironment(void);                 /* returned OCIEnv*  */
/* v5 */ OCI_Environment* OCI_HandleGetEnvironment(void *handle);   /* returns env owner */
```

Removed: `OCI_HandleGetContext`, `OCI_HandleGetServer`, `OCI_HandleGetError`,
`OCI_HandleGetSession`, `OCI_HandleGetTransaction`, `OCI_HandleGetStatement`,
`OCI_HandleGetLob`, `OCI_HandleGetFile`, `OCI_HandleGetDate`, `OCI_HandleGetTimestamp`,
`OCI_HandleGetInterval`, `OCI_HandleGetObject`, `OCI_HandleGetColl`, `OCI_HandleGetRef`,
`OCI_HandleGetMutex`, `OCI_HandleGetThread`, `OCI_HandleGetThreadID`,
`OCI_HandleGetDirPathCtx`, `OCI_HandleGetDirPathColArray`, `OCI_HandleGetDirPathStream`,
`OCI_HandleGetSubscription`.

**Action:** if you passed raw OCI handles to direct OCI calls, those call sites must be
rewritten — either through OCILIB APIs or by keeping your own OCI layer. There is no
migration shim; grep your code for `OCI_HandleGet` and decide per site.

---

## 14. Step 13 — XA session mode removed

`OCI_SESSION_XA` and the associated automatic XA session integration are removed.
OCILIB still exposes Oracle transaction-branch primitives through
`OCI_TransactionCreate()` — including caller-supplied `OCI_XID` values and the
start/stop/resume/prepare/forget operations used by global transaction branches —
but it does not implement XA resource-manager session integration.

**Action:** delete `OCI_SESSION_XA` from session modes. Use explicit `OCI_Transaction`
objects for local/global transaction branches that OCILIB exposes directly. If you
need full XA resource-manager integration, manage that integration outside OCILIB
(or stay on v4 for that component).

---

## 15. Step 14 — Compatibility macros (`compat.h`)

`include/ocilibc/compat.h` has been **recreated** for the v5 naming overhaul: it
now defines every v4 API name as a macro mapping to its v5 equivalent (see
[Appendix A](#appendix-a--renamed-symbols-v4--v5)). Define `OCI_NO_COMPAT` before
including `ocilib.h` to disable the aliases.

Recommended migration policy:

1. Build first with compatibility aliases enabled so the application keeps
   compiling while call sites are migrated incrementally.
2. Migrate modules to the v5 names rather than relying on the aliases in new or
   modified code.
3. Before releasing the migrated application, compile every supported target
   and configuration with `OCI_NO_COMPAT`. Any remaining v4 name then fails at
   compile time, making the compatibility layer a migration aid rather than a
   permanent silent dependency.

The same treatment applies to the charset **build flag**: `OCI_CHARSET_ANSI` was
renamed `OCI_CHARSET_MBCS` — "ANSI" was misleading, the build covers ANSI
codepages *and* UTF-8 (whatever `NLS_LANG` configures). Mapped for you:

| v4 name | v5 name |
|---------|---------|
| `OCI_CHARSET_ANSI` (build macro) | `OCI_CHARSET_MBCS` (mapped in `platform.h`; the flag stays *defined* on MBCS builds so `#ifdef`s keep working) |
| `OCI_CHAR_ANSI` | `OCI_CHAR_MBCS` (via `compat.h`) |
| `ocilib::Environment::CharsetAnsi` | `CharsetMbcs` (no alias — update switch/case labels) |
| `--with-oracle-charset` | **removed** — Unix builds are always MBCS |
| `Release - ANSI` MSBuild config | `release-mbcs` |
| `ociliba.dll`/`.lib`, `ocilibm.dll`/`.lib` | `ocilib.dll`/`.lib` (MBCS), `ocilibw.dll`/`.lib` (wide) |

**Wide builds are Windows-only in v5.** `OCI_CHARSET_WIDE` relies on `wchar_t`
being a 2-byte UTF-16 unit, which is only true on Windows; on Unix/macOS the
build now fails at compile time with a clear `#error`. If you ran OCILIB wide
on Unix, switch to `OCI_CHARSET_MBCS` and set `NLS_LANG=….AL32UTF8` — your
`char*` strings then carry UTF-8 end to end.

The **v3-era** backward-compatibility macros that the old file contained are gone
— rename each usage to its modern equivalent:

| Removed alias | Replacement |
|---------------|-------------|
| `OCI_CreateConnection` / `OCI_FreeConnection` | `OCI_ConnectionCreate` / `OCI_ConnectionFree` |
| `OCI_CreateStatement` / `OCI_FreeStatement` | `OCI_StatementCreate` / `OCI_StatementFree` |
| `OCI_CreateTransaction` / `OCI_FreeTransaction` | `OCI_TransactionCreate` / `OCI_TransactionFree` |
| `OCI_CreateHashTable` / `OCI_FreeHashTable` | `OCI_HashTableCreate` / `OCI_HashTableFree` |
| `OCI_GetColumn*` (`Name`, `Type`, `CharsetForm`, `SQLType`, `FullSQLType`, `Size`, `Scale`, `Precision`, `FractionnalPrecision`, `LeadingPrecision`, `Nullable`, `CharUsed`) | `OCI_ColumnGet<…>` (same suffix; note `Fractionnal` → `Fractional` spelling fix) |
| `OCI_GetFormatDate(s)` / `OCI_SetFormatDate(s,f)` | `OCI_EnvironmentGetFormat(env, OCI_FMT_DATE)` / `OCI_EnvironmentSetFormat(env, OCI_FMT_DATE, f)` |
| `OCI_ERR_API` | `OCI_ERR_CAT_OCI` (tested via `OCI_ErrorGetCategory` — see §7) |
| `OCI_ERR_NOT_SUPPORTED` | `OCI_ERR_DATATYPE_NOT_SUPPORTED` |
| `OCI_SCHEMA_TABLE` / `OCI_SCHEMA_VIEW` / `OCI_SCHEMA_TYPE` | `OCI_TIF_TABLE` / `OCI_TIF_VIEW` / `OCI_TIF_TYPE` |
| `OCI_Schema`, `OCI_SchemaGet`, `OCI_SchemaFree`, `OCI_SchemaGetColumnCount`, `OCI_SchemaGetColumn`, `OCI_SchemaGetName` | `OCI_TypeInfo`, `OCI_TypeInfoGet`, `OCI_TypeInfoFree`, `OCI_TypeInfoGetColumnCount`, `OCI_TypeInfoGetColumn`, `OCI_TypeInfoGetName` |
| `OCI_SetNull`, `OCI_SetNull2`, `OCI_SetNullAtPos`, `OCI_SetNullAtPos2` | `OCI_BindSetNull(OCI_StatementGetBind(…))` / `OCI_BindSetNullAtPos(OCI_StatementGetBind(…), pos)` |
| `OCI_ConnPool*` (`Create`, `GetConnection`, `Free`, `Get/SetTimeout`, `Get/SetNoWait`, `GetBusyCount`, `GetOpenedCount`, `GetMin`, `GetMax`, `GetIncrement`) | `OCI_Pool*` equivalents |
| `OCI_ObjectGetTimeStamp` / `OCI_ElemGetTimeStamp` | `OCI_ObjectGetTimestamp` / `OCI_ElementGetTimestamp` |
| `OCI_TimestampSysTimeStamp` | `OCI_TimestampSysTimestamp` |
| `OCI_CollSetAt` / `OCI_CollGetAt` / `OCI_CollGetAt2` | `OCI_CollectionSetElementByIndex` / `OCI_CollectionGetElementByIndex` / `OCI_CollectionGetElementByIndex` |
| `OCI_GetCharsetMetaData` / `OCI_GetCharsetUserData` | `OCI_EnvironmentGetCharset(env)` |
| `OCI_8`, `OCI_9`, `OCI_10`, `OCI_11` | `OCI_8_1`, `OCI_9_0`, `OCI_10_1`, `OCI_11_1` |
| `OCI_CHAR_UNICODE` | `OCI_CHAR_WIDE` |
| `OCI_CSF_CHARSET` | `OCI_CSF_DEFAULT` |
| `OCI_SIZE_TRACE_INF0` (with a zero) | `OCI_SIZE_TRACE_INFO` |
| `MT(x)`, `DT(x)` | `OCI_TEXT(x)` |
| `mtext`, `dtext` | `OCI_Char` |
| `mts*`/`dts*` string functions (`mtsdup`, `mtscpy`, `mtsncpy`, `mtscat`, `mtsncat`, `mtslen`, `mtscmp`, `mtscasecmp`, `mtsprintf`, `mtstol`, `mtsscanf`, and `dts*` equivalents) | `o*` equivalents (`ostrdup`, `ostrcpy`, `ostrncpy`, `ostrcat`, `ostrncat`, `ostrlen`, `ostrcmp`, `ostrcasecmp`, `osprintf`, `ostrtol`, `osscanf`) |
| `OCI_STRING_FORMAT_NUM_BIN` | `OCI_STRING_FORMAT_NUM_BDOUBLE` |

> **Effort:** trivial textual renames if you used a few aliases; moderate if a codebase
> still relies on the v3 `OCI_ConnPool*`/`OCI_Schema*` layer.

---

## 16. Step 15 — Memory / resource statistics

`OCI_GetAllocatedBytes` has been replaced by the generic `OCI_GetStats` diagnostic API.

```c
/* v4 */ big_uint OCI_GetAllocatedBytes(unsigned int mem_type);   /* OCI_MEM_* */
/* v5 */ OCI_UInt64 OCI_EnvironmentGetStats(OCI_Environment *env, OCI_Stat stat);
```

The `OCI_MEM_ORACLE` / `OCI_MEM_OCILIB` / `OCI_MEM_ALL` constants are **removed**.
The new `OCI_Stat` type selects the requested counter:

| `stat` value | Meaning |
|--------------|---------|
| `OCI_UST_BYTES`      | Bytes allocated internally by OCILIB for that environment |
| `OCI_UST_HANDLES`    | OCI handles allocated for that environment |
| `OCI_UST_DESCRIPTORS`| OCI descriptors allocated for that environment |
| `OCI_UST_OBJECTS`    | OCILIB object instances allocated for that environment |

Replacement for the old byte counter:

```c
/* v4 */ OCI_GetAllocatedBytes(OCI_MEM_OCILIB);
/* v5 */ OCI_EnvironmentGetStats(env, OCI_UST_BYTES);
```

The OCI-client-side figure is no longer exposed.

---

## 17. Non-breaking changes you can ignore (or adopt)

- **Typed parameter typedefs** — `OCI_SessionMode`, `OCI_PoolType`, `OCI_LobType`,
  `OCI_FileType`, `OCI_LongType`, `OCI_TimestampType`, `OCI_IntervalType`,
  `OCI_TypeInfoType`, `OCI_SubscriptionType`, `OCI_SubscriptionMode`, `OCI_HashType`,
  `OCI_EnvMode`, `OCI_ImportMode`, `OCI_Charset`, `OCI_LocaleCode`,
  `OCI_FailoverType/Event/Code`, `OCI_HAEventSource/Type`,
  `OCI_DatabaseStartMode/Flag`, `OCI_DatabaseShutdownMode/Flag`, `OCI_SqlType`,
  `OCI_ErrorType`, `OCI_ErrorCategory`, `OCI_ErrorCode`, `OCI_Stat`, etc.
  All are `OCI_UInt32` (or `OCI_Int32`) aliases — **source-compatible**; passing
  literals or `unsigned int` still compiles. Exception: **callback typedefs must
  match exactly** — update your `OCI_TAFHandler` / `OCI_HAHandler`
  implementations to the typed signatures:

  ```c
  OCI_FailoverCode my_taf(void *ctx, OCI_Connection *con, OCI_FailoverType type, OCI_FailoverEvent event);
  void my_ha(void *ctx, OCI_Connection *con, OCI_HAEventSource src, OCI_HAEventType evt, OCI_Timestamp *time);
  ```

- **Copy-semantics renames** — value/content copies now use the `Copy` verb:
  `OCI_DateCopy`, `OCI_TimestampCopy`, `OCI_IntervalCopy`, `OCI_NumberCopy`,
  `OCI_ObjectCopy`, `OCI_CollectionCopy` (and the new `OCI_JsonCopy` /
  `OCI_JsonNodeCopy` for JSON). The old `*Assign` names still compile through
  `compat.h`. `Assign` is now reserved for locator/reference assignment:
  `OCI_LobAssign`, `OCI_FileAssign` and `OCI_ReferenceAssign` make the
  destination refer to the *same* LOB content, file or target object — they
  never copy content. This split finally matches the pre-existing
  `OCI_LobCopy` (content) vs `OCI_LobAssign` (locator) distinction.

- **New `Clone` family** — one-call duplication into a new handle:
  `OCI_DateClone`, `OCI_NumberClone`, `OCI_TimestampClone`, `OCI_IntervalClone`,
  `OCI_ObjectClone`, `OCI_CollectionClone`, `OCI_JsonClone`
  and `OCI_VectorClone` take a single source handle and return an independent
  deep copy in a newly allocated handle (free it with the matching
  `OCI_<Type>Free`). This replaces the v4 create-then-copy dance — which for
  timestamps and intervals also meant querying the subtype first:

  ```c
  /* v4 */
  OCI_Timestamp *copy = OCI_TimestampCreate(env, OCI_TimestampGetType(src));
  OCI_TimestampAssign(copy, src);

  /* v5 */
  OCI_Timestamp *copy = OCI_TimestampClone(src);
  ```

  `OCI_VectorCopy()` is also new: vector copy/clone was previously internal
  only. Note: cloning a collection array element yields a standalone
  collection. JSON nodes are deliberately excluded from the family — a node
  only exists within its document, so copy node content explicitly with
  `OCI_JsonNodeCopy()` instead.

- **New convenience helpers** (pure additions, adopt if useful):

  ```c
  OCI_Resultset *OCI_StatementExecutePreparedAndGetResultset(OCI_Statement *stmt);
  OCI_Resultset *OCI_StatementExecuteAndGetResultset(OCI_Statement *stmt, const OCI_Char *sql);
  ```

  `OCI_StatementExecutePrepared` + `OCI_StatementGetResultset` and
  `OCI_StatementExecute` + `OCI_StatementGetResultset` in one call. `NULL` = failure *or* no result set — check `OCI_GetLastError()` to
  disambiguate.

- **`OCI_ARG_OF(ptr)`** — compile-time-checked placeholder for `OCI_ConnectionImmediate` /
  `OCI_ConnectionImmediateFormat` output arguments. Expands to `tag, ptr` via C11 `_Generic`,
  so `OCI_ConnectionImmediate(con, sql, OCI_ARG_OF(&count))` replaces `OCI_ARG_INT, &count`
  and a tag/pointer mismatch becomes a compile error. `OCI_Char*` maps to
  `OCI_ARG_TEXT`, `void*`/`unsigned char*` to `OCI_ARG_RAW`; `OCI_ARG_TEXT_N`
  stays explicit (it needs the buffer capacity argument). Only defined when
  compiling as C11 or later — pre-C11 C callers keep explicit `OCI_ARG_*` tags,
  and the C++ API does not expose the variadic helpers.

- **Sparse vector support** (sparse SQL usage requires Oracle 23ai RU 23.7 client
  *and* server; local sparse descriptor conversion requires a 23.7+ client —
  `FALSE`/error on older versions):

  ```c
  OCI_Boolean OCI_VectorIsSparse(OCI_Vector *vect);
  OCI_Boolean OCI_VectorGetSparseValues(OCI_Vector *vect, OCI_UInt32 *indices,
                                        void *values, OCI_UInt32 *count);
  OCI_Boolean OCI_VectorSetSparseValues(OCI_Vector *vect, OCI_VectorFormat format,
                                        OCI_UInt32 dimensions, OCI_UInt32 count,
                                        const OCI_UInt32 *indices, const void *values);
  OCI_Boolean OCI_ColumnIsVectorSparse(OCI_Column *col);
  OCI_UInt32 OCI_VectorGetValuesSize(OCI_Vector *vect);
  ```

  Sparse vectors (`VECTOR(n, format, SPARSE)` columns) store only non-zero
  dimensions: `indices` are **0-based** dimension positions, consistent with the
  rest of the v5 API, and `count` is the buffer capacity on input / actual
  non-zero count on output. OCILIB passes sparse index arrays directly to and
  from OCI without version-dependent index conversion.
  `OCI_ColumnGetFullSqlType()` reports `VECTOR(n, format, SPARSE)` on sparse
  columns, and vector assignment (`OCI_ARG_VECTOR` output, `OCI_ConnectionImmediate`)
  now preserves sparse storage instead of de-sparsifying through a text
  round-trip. Sparse vectors support only `OCI_VEC_FLOAT32`, `OCI_VEC_FLOAT64`
  and `OCI_VEC_INT8`; `OCI_VEC_BINARY` is rejected like `OCI_VEC_FLOAT16`.

- **Dense vector buffer layout is now explicit** — allocate the `values` buffer
  for `OCI_VectorGetValues()` with `OCI_VectorGetValuesSize()`. For
  non-binary formats this is `dimensions * sizeof(element)`. `OCI_VEC_BINARY`
  vectors are packed unsigned-char bytes: eight dimensions per byte,
  most-significant bit first (dimension `n` is byte `n / 8`, bit
  `7 - (n % 8)`), so a 128-dimension binary vector occupies 16 bytes, not 128.
  `OCI_VectorSetValues()` still takes the logical dimension count, while its
  input buffer uses this packed layout. Dense `OCI_VectorGetValues()` does not
  densify sparse vectors; use `OCI_VectorGetSparseValues()` for sparse storage.

- **`OCI_VEC_FLOAT16`** — new vector element format (value 1), descriptor-only:
  usable client-side with `OCI_VectorSetValues`/`OCI_VectorFromText`, but not a
  valid column format even on 26ai (Oracle rejects `VECTOR(…, FLOAT16)` with
  `ORA-51802`). Not usable with the sparse APIs.

- **SQL `BOOLEAN` support** (pure additions; requires Oracle client **and**
  server ≥ 23ai — `FALSE`/error on older versions):

  ```c
  OCI_Boolean OCI_ResultsetGetBoolean(OCI_Resultset *rs, OCI_UInt32 index);
  OCI_Boolean OCI_ResultsetGetBooleanByName(OCI_Resultset *rs, const OCI_Char *name);
  OCI_Boolean OCI_StatementRegisterBoolean(OCI_Statement *stmt, const OCI_Char *name);
  ```

  `OCI_StatementBindBoolean`, `OCI_ElementGet/SetBoolean` and
  `OCI_ObjectGet/SetBoolean` now also apply to SQL `BOOLEAN` columns/attributes
  (they were documented "PL/SQL only" in v4 — same `SQLT_BOL` code path).

- **String-indexed associative arrays** (pure additions; `INDEX BY VARCHAR2`
  collections, requires Oracle client ≥ 23.6 — `FALSE`/error on older clients):

  ```c
  OCI_CollKeyType  OCI_CollectionGetKeyType(OCI_Collection *coll);
  OCI_Boolean      OCI_CollectionKeyExists(OCI_Collection *coll, const OCI_Char *key);
  OCI_Element    * OCI_CollectionGetElementByKey(OCI_Collection *coll, const OCI_Char *key);
  OCI_Boolean      OCI_CollectionSetElementByKey(OCI_Collection *coll, const OCI_Char *key, OCI_Element *elem);
  OCI_Boolean      OCI_CollectionDeleteElementByKey(OCI_Collection *coll, const OCI_Char *key);
  const OCI_Char   * OCI_IteratorGetCurrentKey(OCI_Iterator *it);
  ```

  `OCI_CollectionGetKeyType` itself works on **any** client version: it returns
  `OCI_CKT_NUMBER` for numeric index-by tables even pre-23.6 (detecting
  `OCI_CKT_STRING` is what needs 23.6+). Note: OCI does not preserve null
  indicators of elements stored under a string key — a null-assigned key reads
  back as NOT NULL.

---


## 18. Step 16 — Final API usability refinements

### Callback context pointers

Every user callback typedef now takes `void *ctx` as its first parameter, and the
registration function stores one opaque context pointer alongside the callback:

```c
void error_handler(void *ctx, OCI_Error *err);
void notify_handler(void *ctx, OCI_Event *event);
void aq_handler(void *ctx, OCI_Dequeue *dequeue);
OCI_FailoverCode taf_handler(void *ctx, OCI_Connection *con,
                             OCI_FailoverType type, OCI_FailoverEvent event);
void ha_handler(void *ctx, OCI_Connection *con, OCI_HAEventSource source,
                OCI_HAEventType type, OCI_Timestamp *time);
```

Add the context argument immediately after the callback:

```c
OCI_EnvironmentCreate(handler, ctx, lib_path, mode);
OCI_EnvironmentSetErrorHandler(env, handler, ctx);
OCI_EnvironmentSetHAHandler(env, handler, ctx);
OCI_ConnectionSetTAFHandler(con, handler, ctx);
OCI_SubscriptionCreate(con, name, type, handler, ctx, mode, timeout);
OCI_DequeueSubscribe(con, dequeues, count, timeout, handler, ctx);
```

Pass `NULL` when no context is needed. The context is never interpreted or owned by
OCILIB; keep pointed-to state alive until the callback is unregistered or its owner is
destroyed.

### Uniform `*ToText` buffers

`OCI_DateToText`, `OCI_NumberToText`, `OCI_TimestampToText`, `OCI_IntervalToText`,
`OCI_CollectionToText`, `OCI_ObjectToText`, `OCI_VectorToText`, `OCI_ReferenceToText`
and `OCI_JsonToText` now end with `(OCI_Char *buffer, OCI_Size *length)`.

- input: `*length` is the buffer capacity in characters, terminating NUL included;
- output: `*length` is the number of characters written or required, NUL excluded;
- `buffer == NULL` is a size query;
- a too-small buffer returns `FALSE` with `OCI_ERR_BUFFER_TOO_SMALL`.

Typical migration:

```c
OCI_Size len = 0;
OCI_NumberToText(n, fmt, NULL, &len);      /* required size */
buffer = malloc((len + 1) * sizeof(OCI_Char));
len++;
OCI_NumberToText(n, fmt, buffer, &len);    /* write */
```

### Count widening, password API and collection getter rename

- `OCI_StatementGetAffectedRows()` and `OCI_ResultsetGetRowCount()` return
  `OCI_UInt64`; update narrow receiving variables and printf formats.
- `OCI_ConnectionGetPassword()` is removed. Passwords are write-only authentication
  secrets. On an active connection, change the current user's password with:

  ```c
  OCI_ConnectionChangePassword(con, new_pwd);
  ```

  When there is no active connection — including expired-password recovery — use:

  ```c
  OCI_DatabaseChangePassword(auth, db, new_pwd);
  ```

  In the database-level form, `auth` identifies the user and carries the current
  password; it is not updated with the new password.
- `OCI_ResultsetGetColl[ByName]` is renamed
  `OCI_ResultsetGetCollection[ByName]`; compatibility aliases remain available.
- Input buffers that are only read are now `const` (`OCI_LobWrite`,
  `OCI_LobAppend`, `OCI_LongWrite`, number arithmetic inputs, vector values,
  raw element/object content, `struct tm` inputs). This is source-compatible for
  normal callers and enables passing const data.
- Default statement fetch and prefetch sizes increased from 20 to 100 rows. This
  changes client memory use and fetch batching, not API shape.

## 19. Migration checklist (agent-friendly order)

```
1. [ ] Introduce `OCI_Environment *env` at program start.
2. [ ] Replace OCI_Initialize(...)      → env = OCI_EnvironmentCreate(err, ctx, lib, mode);
3. [ ] Remove OCI_ENV_CONTEXT from mode flags.
4. [ ] Replace OCI_Cleanup()            → OCI_EnvironmentFree(env);
5. [ ] Add `env` as first arg to: OCI_DateCreate/ArrayCreate,
        OCI_NumberCreate/ArrayCreate, OCI_TimestampCreate/ArrayCreate,
        OCI_IntervalCreate/ArrayCreate, OCI_HashTableCreate,
        OCI_EnvironmentGetOCICompileVersion, OCI_EnvironmentGetOCIRuntimeVersion,
        OCI_EnvironmentGetImportMode, OCI_EnvironmentGetCharset,
        OCI_EnvironmentGetStats, OCI_EnvironmentGetLocaleString,
        OCI_EnvironmentSetFormat, OCI_EnvironmentGetFormat,
        OCI_EnvironmentEnableWarnings, OCI_EnvironmentSetErrorHandler,
        OCI_EnvironmentSetHAHandler.
6. [ ] Convert every OCI_ConnectionCreate/OCI_PoolCreate call to the
        OCI_AuthInfo model (see §4): create the handle with
        OCI_AuthInfoCreate(env), move user/pwd into OCI_AuthInfoSetCredentials
        (skip for external auth), move a non-default mode into
        OCI_AuthInfoSetSessionMode, pass the handle as first argument,
        free it after creation. Add NULL as the new trailing argument of
        OCI_PoolGetConnection calls. Convert OCI_DatabaseStartup /
        OCI_DatabaseShutdown the same way, with a session mode of
        OCI_SESSION_SYSDBA | OCI_SESSION_PRELIM_AUTH or
        OCI_SESSION_SYSOPER | OCI_SESSION_PRELIM_AUTH (preliminary
        authentication is now explicit).
7. [ ] Rename every `boolean` → `OCI_Boolean` (no compatibility alias exists).
8. [ ] Rebase every index to 0-based (see §5): resultset column indexes in
        OCI_ResultsetGet*/OCI_ResultsetGetColumn, bind indexes/positions, collection indexes,
        JSON item/field indexes, direct-path rows/columns, OCI_ResultsetFetchSeek
        absolute offsets — and every `for (i = 1; i <= n)` loop.
9. [ ] Update lookups: OCI_ResultsetGetColumnIndex / OCI_StatementGetBindIndex /
        OCI_ResultsetGetCurrentRow / OCI_ErrorGetRow are OCI_Int32 with -1 = miss;
        OCI_StatementGetSqlErrorPos is 0-based.
10. [ ] Audit silent behaviour changes (see §6): OCI_GetLastError thread
        scope, OCI_CNT_ROWS notification handlers, OCI_StatementGetBindIndex on
        register names.
11. [ ] Error handling (see §7): OCI_ERR_ORACLE/OCI_ERR_OCILIB checks →
        OCI_ErrorGetCategory() == OCI_ERR_CAT_OCI / OCI_ERR_CAT_LIB;
        OCI_ERR_WARNING checks → OCI_ErrorGetType() == OCI_ERR_TYPE_WARNING;
        OCI_ErrorGetOCICode / OCI_ErrorGetInternalCode → OCI_ErrorGetCode.
12. [ ] Rename every `Xxx2` → `XxxByName`; convert OCI_LobRead/Write/Append
        to the char_count/byte_count form; use OCI_CollectionGetElementByIndex.
13. [ ] Check OCI_Bind*/OCI_BindArrayOf* call sites: they return OCI_Bind*,
        require a direction argument, and any OCI_BindSetDirection call must be
        folded into that direction and removed.
14. [ ] Call OCI_EnvironmentSetSubscriptionPort(env, port) before subscriptions;
        drop `port` and add `ctx` in OCI_SubscriptionCreate;
        replace OCI_SubscriptionUnregister with OCI_SubscriptionFree;
        convert OCI_DequeueSubscribe to (con, array, count, timeout, cb, ctx).
15. [ ] Replace OCI_Mutex*/OCI_Thread*/OCI_ThreadKey* with <threads.h>.
16. [ ] Remove OCI_SESSION_XA; use explicit OCI_Transaction branches where applicable.
17. [ ] Remove all OCI_HandleGet* except OCI_HandleGetEnvironment(handle)
        (return type is now OCI_Environment*).
18. [ ] Replace any v3-era compat macros (OCI_ConnPool*, OCI_Schema*,
        OCI_GetColumn*, OCI_SetNull*, mts*/dts* string helpers, MT/DT, …)
        with the modern names — see §15.
19. [ ] OCI_GetAllocatedBytes(mem_type) → OCI_EnvironmentGetStats(env, OCI_UST_BYTES);
        use OCI_UST_* for other counters.
20. [ ] Update every callback signature with leading void *ctx; update TAF/HA handlers to typed params (typedefs are now `OCI_TAFHandler` / `OCI_HAHandler`).
21. [ ] Recompile; fix remaining errors (all remaining breaks are compile-time).
```

---

## 20. Worked example — before / after

```c
/* --------------------------- v4 --------------------------- */
#include "ocilib.h"

static boolean err_handler(OCI_Error *err) { /* ... */ return TRUE; }

int main(void)
{
    OCI_Connection *cn;
    OCI_Statement  *st;
    OCI_Date       *d;

    if (!OCI_Initialize(err_handler, NULL, OCI_ENV_DEFAULT | OCI_ENV_CONTEXT))
        return 1;

    cn = OCI_ConnectionCreate("db", "usr", "pwd", OCI_SESSION_DEFAULT);
    st = OCI_StatementCreate(cn);
    d  = OCI_DateCreate(cn);

    /* ... work ... */

    OCI_StatementFree(st);
    OCI_DateFree(d);
    OCI_ConnectionFree(cn);
    OCI_Cleanup();
    return 0;
}
```

```c
/* --------------------------- v5 --------------------------- */
#include "ocilib.h"

static void err_handler(void *ctx, OCI_Error *err) { (void) ctx; /* ... */ }

int main(void)
{
    OCI_Environment *env;
    OCI_Connection  *cn;
    OCI_Statement   *st;
    OCI_Date        *d;

    env = OCI_EnvironmentCreate(err_handler, NULL, NULL, OCI_ENV_DEFAULT);
    if (env == NULL)
        return 1;

    {
        OCI_AuthInfo *auth = OCI_AuthInfoCreate(env);
        OCI_AuthInfoSetCredentials(auth, OCI_TEXT("usr"), OCI_TEXT("pwd"));
        cn = OCI_ConnectionCreate(auth, OCI_TEXT("db"));

        if (cn == NULL)
        {
            OCI_Error *err = OCI_GetLastError();   /* read before any further OCILIB call */
            fprintf(stderr, "connection failed (OCILIB error %d)
", err ? (int) OCI_ErrorGetCode(err) : 0);
            OCI_AuthInfoFree(auth);
            OCI_EnvironmentFree(env);
            return 1;
        }

        OCI_AuthInfoFree(auth);             /* scalar material retained as copies — safe to free */
    }
    st = OCI_StatementCreate(cn);           /* still parented by con */
    d  = OCI_DateCreate(env);               /* now parented by env  */

    /* ... work ... */

    OCI_StatementFree(st);
    OCI_DateFree(d);
    OCI_ConnectionFree(cn);
    OCI_EnvironmentFree(env);
    return 0;
}
```

---

## Appendix A — Renamed symbols (v4 → v5)

Complete list of the ~430 public symbols renamed to normalize the API on the
`OCI_<Type><Action>` handle model. Every renamed name listed below is defined in
`include/ocilibc/compat.h` as a macro for its v5 equivalent, so existing code
keeps compiling; define `OCI_NO_COMPAT` to disable the aliases. (Symbols that
were *removed* rather than renamed in v5 are not aliased — they are covered in
the removals sections of this guide.) Tables are
grouped by the family the function belongs to.

### Handle types (typedefs)

| v4 name | v5 name |
|---------|---------|
| `OCI_Coll` | `OCI_Collection` |
| `OCI_DirPath` | `OCI_DirectPath` |
| `OCI_Elem` | `OCI_Element` |
| `OCI_Iter` | `OCI_Iterator` |
| `OCI_Msg` | `OCI_Message` |
| `OCI_Ref` | `OCI_Reference` |
| `OCI_SodaColl` | `OCI_SodaCollection` |
| `OCI_SodaCollCursor` | `OCI_SodaCollectionCursor` |
| `OCI_SodaDb` | `OCI_SodaDatabase` |
| `OCI_SodaDoc` | `OCI_SodaDocument` |
| `OCI_SodaDocCursor` | `OCI_SodaDocumentCursor` |

### Portable character type and literal macro

| v4 name | v5 name |
|---------|---------|
| `otext` | `OCI_Char` |
| `OTEXT(x)` | `OCI_TEXT(x)` |

### Callback typedefs

| v4 name | v5 name |
|---------|---------|
| `POCI_ERROR` | `OCI_ErrorHandler` |
| `POCI_NOTIFY` | `OCI_NotifyHandler` |
| `POCI_NOTIFY_AQ` | `OCI_AQNotifyHandler` |
| `POCI_TAF_HANDLER` | `OCI_TAFHandler` |
| `POCI_HA_HANDLER` | `OCI_HAHandler` |

### Integer-type constants

| v4 name | v5 name |
|---------|---------|
| `OCI_ARG_BIGINT` | `OCI_ARG_INT64` |
| `OCI_ARG_BIGUINT` | `OCI_ARG_UINT64` |
| `OCI_ARG_INT` | `OCI_ARG_INT32` |
| `OCI_ARG_SHORT` | `OCI_ARG_INT16` |
| `OCI_ARG_UINT` | `OCI_ARG_UINT32` |
| `OCI_ARG_USHORT` | `OCI_ARG_UINT16` |
| `OCI_NUM_BIGINT` | `OCI_NUM_INT64` |
| `OCI_NUM_BIGUINT` | `OCI_NUM_UINT64` |
| `OCI_NUM_INT` | `OCI_NUM_INT32` |
| `OCI_NUM_SHORT` | `OCI_NUM_INT16` |
| `OCI_NUM_UINT` | `OCI_NUM_UINT32` |
| `OCI_NUM_USHORT` | `OCI_NUM_UINT16` |

### Collection

| v4 name | v5 name |
|---------|---------|
| `OCI_CollAppend` | `OCI_CollectionAppend` |
| `OCI_CollArrayCreate` | `OCI_CollectionArrayCreate` |
| `OCI_CollArrayFree` | `OCI_CollectionArrayFree` |
| `OCI_CollAssign` | `OCI_CollectionCopy` |
| `OCI_CollClear` | `OCI_CollectionClear` |
| `OCI_CollCreate` | `OCI_CollectionCreate` |
| `OCI_CollDeleteElem` | `OCI_CollectionDeleteElementByIndex` |
| `OCI_CollFree` | `OCI_CollectionFree` |
| `OCI_CollGetCount` | `OCI_CollectionGetCount` |
| `OCI_CollGetElem` | `OCI_CollectionGetElementByIndex` |
| `OCI_CollGetMax` | `OCI_CollectionGetMax` |
| `OCI_CollGetSize` | `OCI_CollectionGetSize` |
| `OCI_CollGetType` | `OCI_CollectionGetType` |
| `OCI_CollGetTypeInfo` | `OCI_CollectionGetTypeInfo` |
| `OCI_CollSetElem` | `OCI_CollectionSetElementByIndex` |
| `OCI_CollToText` | `OCI_CollectionToText` |
| `OCI_CollTrim` | `OCI_CollectionTrim` |

### Copy-semantics renames (all types)

In v5 the verb carries the meaning: `Copy` duplicates value/content, `Assign`
assigns a locator/reference to the same target. The following v4 names are
aliased in `compat.h`:

| v4 name | v5 name |
|---------|---------|
| `OCI_DateAssign` | `OCI_DateCopy` |
| `OCI_TimestampAssign` | `OCI_TimestampCopy` |
| `OCI_IntervalAssign` | `OCI_IntervalCopy` |
| `OCI_NumberAssign` | `OCI_NumberCopy` |
| `OCI_ObjectAssign` | `OCI_ObjectCopy` |
| `OCI_CollectionAssign` | `OCI_CollectionCopy` |

`OCI_LobAssign()`, `OCI_FileAssign()` and `OCI_ReferenceAssign()` keep their
names — they were already locator/reference assignments, never content copies.

### Column

| v4 name | v5 name |
|---------|---------|
| `OCI_ColumnGetFullSQLType` | `OCI_ColumnGetFullSqlType` |
| `OCI_ColumnGetSQLType` | `OCI_ColumnGetSqlType` |

### Connection

| v4 name | v5 name |
|---------|---------|
| `OCI_Break` | `OCI_ConnectionBreak` |
| `OCI_Commit` | `OCI_ConnectionCommit` |
| `OCI_GetAutoCommit` | `OCI_ConnectionGetAutoCommit` |
| `OCI_GetDBName` | `OCI_ConnectionGetDatabaseName` |
| `OCI_GetDatabase` | `OCI_ConnectionGetConnectionString` |
| `OCI_GetDefaultLobPrefetchSize` | `OCI_ConnectionGetDefaultLobPrefetchSize` |
| `OCI_GetDomainName` | `OCI_ConnectionGetDomainName` |
| `OCI_GetInstanceName` | `OCI_ConnectionGetInstanceName` |
| `OCI_GetInstanceStartTime` | `OCI_ConnectionGetInstanceStartTime` |
| `OCI_GetMaxCursors` | `OCI_ConnectionGetMaxCursors` |
| `OCI_GetPassword` | **removed** — no password getter exists in v5 |
| `OCI_GetServerMajorVersion` | `OCI_ConnectionGetServerMajorVersion` |
| `OCI_GetServerMinorVersion` | `OCI_ConnectionGetServerMinorVersion` |
| `OCI_GetServerName` | `OCI_ConnectionGetServerName` |
| `OCI_GetServerRevisionVersion` | `OCI_ConnectionGetServerRevisionVersion` |
| `OCI_GetServiceName` | `OCI_ConnectionGetServiceName` |
| `OCI_GetSessionMode` | `OCI_ConnectionGetSessionMode` |
| `OCI_GetSessionTag` | `OCI_ConnectionGetSessionTag` |
| `OCI_GetStatementCacheSize` | `OCI_ConnectionGetStatementCacheSize` |
| `OCI_GetTimeout` | `OCI_ConnectionGetTimeout` |
| `OCI_GetTrace` | `OCI_ConnectionGetTrace` |
| `OCI_GetTransaction` | `OCI_ConnectionGetTransaction` |
| `OCI_GetUserName` | `OCI_ConnectionGetUserName` |
| `OCI_GetVersionConnection` | `OCI_ConnectionGetVersion` |
| `OCI_GetVersionServer` | `OCI_ConnectionGetServerVersionString` |
| `OCI_Immediate` | `OCI_ConnectionImmediate` |
| `OCI_ImmediateFmt` | `OCI_ConnectionImmediateFormat` |
| `OCI_IsConnected` | `OCI_ConnectionIsAlive` |
| `OCI_IsTAFCapable` | `OCI_ConnectionIsTAFCapable` |
| `OCI_Ping` | `OCI_ConnectionPing` |
| `OCI_Rollback` | `OCI_ConnectionRollback` |
| `OCI_ServerDisableOutput` | `OCI_ConnectionDisableServerOutput` |
| `OCI_ServerEnableOutput` | `OCI_ConnectionEnableServerOutput` |
| `OCI_ServerGetOutput` | `OCI_ConnectionGetServerOutput` |
| `OCI_SetAutoCommit` | `OCI_ConnectionSetAutoCommit` |
| `OCI_SetDefaultLobPrefetchSize` | `OCI_ConnectionSetDefaultLobPrefetchSize` |
| `OCI_SetPassword` | `OCI_ConnectionChangePassword` |
| `OCI_SetSessionTag` | `OCI_ConnectionSetSessionTag` |
| `OCI_SetStatementCacheSize` | `OCI_ConnectionSetStatementCacheSize` |
| `OCI_SetTAFHandler` | `OCI_ConnectionSetTAFHandler` |
| `OCI_SetTimeout` | `OCI_ConnectionSetTimeout` |
| `OCI_SetTrace` | `OCI_ConnectionSetTrace` |
| `OCI_SetTransaction` | `OCI_ConnectionSetTransaction` |

### DirectPath

| v4 name | v5 name |
|---------|---------|
| `OCI_DirPathAbort` | `OCI_DirectPathAbort` |
| `OCI_DirPathConvert` | `OCI_DirectPathConvert` |
| `OCI_DirPathCreate` | `OCI_DirectPathCreate` |
| `OCI_DirPathFinish` | `OCI_DirectPathFinish` |
| `OCI_DirPathFlushRow` | `OCI_DirectPathFlushRow` |
| `OCI_DirPathFree` | `OCI_DirectPathFree` |
| `OCI_DirPathGetAffectedRows` | `OCI_DirectPathGetAffectedRows` |
| `OCI_DirPathGetCurrentRows` | `OCI_DirectPathGetCurrentRows` |
| `OCI_DirPathGetErrorColumn` | `OCI_DirectPathGetErrorColumn` |
| `OCI_DirPathGetErrorRow` | `OCI_DirectPathGetErrorRow` |
| `OCI_DirPathGetMaxRows` | `OCI_DirectPathGetMaxRows` |
| `OCI_DirPathGetRowCount` | `OCI_DirectPathGetRowCount` |
| `OCI_DirPathLoad` | `OCI_DirectPathLoad` |
| `OCI_DirPathPrepare` | `OCI_DirectPathPrepare` |
| `OCI_DirPathReset` | `OCI_DirectPathReset` |
| `OCI_DirPathSave` | `OCI_DirectPathSave` |
| `OCI_DirPathSetBufferSize` | `OCI_DirectPathSetBufferSize` |
| `OCI_DirPathSetCacheSize` | `OCI_DirectPathSetCacheSize` |
| `OCI_DirPathSetColumn` | `OCI_DirectPathSetColumn` |
| `OCI_DirPathSetConvertMode` | `OCI_DirectPathSetConvertMode` |
| `OCI_DirPathSetCurrentRows` | `OCI_DirectPathSetCurrentRows` |
| `OCI_DirPathSetDateFormat` | `OCI_DirectPathSetDateFormat` |
| `OCI_DirPathSetEntry` | `OCI_DirectPathSetEntry` |
| `OCI_DirPathSetNoLog` | `OCI_DirectPathSetNoLog` |
| `OCI_DirPathSetParallel` | `OCI_DirectPathSetParallel` |

### Element

| v4 name | v5 name |
|---------|---------|
| `OCI_ElemCreate` | `OCI_ElementCreate` |
| `OCI_ElemFree` | `OCI_ElementFree` |
| `OCI_ElemGetBigInt` | `OCI_ElementGetInt64` |
| `OCI_ElemGetBoolean` | `OCI_ElementGetBoolean` |
| `OCI_ElemGetColl` | `OCI_ElementGetCollection` |
| `OCI_ElemGetDate` | `OCI_ElementGetDate` |
| `OCI_ElemGetDouble` | `OCI_ElementGetDouble` |
| `OCI_ElemGetFile` | `OCI_ElementGetFile` |
| `OCI_ElemGetFloat` | `OCI_ElementGetFloat` |
| `OCI_ElemGetInt` | `OCI_ElementGetInt32` |
| `OCI_ElemGetInterval` | `OCI_ElementGetInterval` |
| `OCI_ElemGetLob` | `OCI_ElementGetLob` |
| `OCI_ElemGetNumber` | `OCI_ElementGetNumber` |
| `OCI_ElemGetObject` | `OCI_ElementGetObject` |
| `OCI_ElemGetRaw` | `OCI_ElementGetRaw` |
| `OCI_ElemGetRawSize` | `OCI_ElementGetRawSize` |
| `OCI_ElemGetRef` | `OCI_ElementGetReference` |
| `OCI_ElemGetShort` | `OCI_ElementGetInt16` |
| `OCI_ElemGetString` | `OCI_ElementGetString` |
| `OCI_ElemGetTimestamp` | `OCI_ElementGetTimestamp` |
| `OCI_ElemGetUnsignedBigInt` | `OCI_ElementGetUInt64` |
| `OCI_ElemGetUnsignedInt` | `OCI_ElementGetUInt32` |
| `OCI_ElemGetUnsignedShort` | `OCI_ElementGetUInt16` |
| `OCI_ElemIsNull` | `OCI_ElementIsNull` |
| `OCI_ElemSetBigInt` | `OCI_ElementSetInt64` |
| `OCI_ElemSetBoolean` | `OCI_ElementSetBoolean` |
| `OCI_ElemSetColl` | `OCI_ElementSetCollection` |
| `OCI_ElemSetDate` | `OCI_ElementSetDate` |
| `OCI_ElemSetDouble` | `OCI_ElementSetDouble` |
| `OCI_ElemSetFile` | `OCI_ElementSetFile` |
| `OCI_ElemSetFloat` | `OCI_ElementSetFloat` |
| `OCI_ElemSetInt` | `OCI_ElementSetInt32` |
| `OCI_ElemSetInterval` | `OCI_ElementSetInterval` |
| `OCI_ElemSetLob` | `OCI_ElementSetLob` |
| `OCI_ElemSetNull` | `OCI_ElementSetNull` |
| `OCI_ElemSetNumber` | `OCI_ElementSetNumber` |
| `OCI_ElemSetObject` | `OCI_ElementSetObject` |
| `OCI_ElemSetRaw` | `OCI_ElementSetRaw` |
| `OCI_ElemSetRef` | `OCI_ElementSetReference` |
| `OCI_ElemSetShort` | `OCI_ElementSetInt16` |
| `OCI_ElemSetString` | `OCI_ElementSetString` |
| `OCI_ElemSetTimestamp` | `OCI_ElementSetTimestamp` |
| `OCI_ElemSetUnsignedBigInt` | `OCI_ElementSetUInt64` |
| `OCI_ElemSetUnsignedInt` | `OCI_ElementSetUInt32` |
| `OCI_ElemSetUnsignedShort` | `OCI_ElementSetUInt16` |

### Environment

| v4 name | v5 name |
|---------|---------|
| `OCI_EnableWarnings` | `OCI_EnvironmentEnableWarnings` |
| `OCI_GetCharset` | `OCI_EnvironmentGetCharset` |
| `OCI_GetFormat` | `OCI_EnvironmentGetFormat` |
| `OCI_GetImportMode` | `OCI_EnvironmentGetImportMode` |
| `OCI_GetLocaleString` | `OCI_EnvironmentGetLocaleString` |
| `OCI_GetOCICompileVersion` | `OCI_EnvironmentGetOCICompileVersion` |
| `OCI_GetOCIRuntimeVersion` | `OCI_EnvironmentGetOCIRuntimeVersion` |
| `OCI_GetStats` | `OCI_EnvironmentGetStats` |
| `OCI_GetSubscriptionPort` | `OCI_EnvironmentGetSubscriptionPort` |
| `OCI_SetErrorHandler` | `OCI_EnvironmentSetErrorHandler` |
| `OCI_SetFormat` | `OCI_EnvironmentSetFormat` |
| `OCI_SetHAHandler` | `OCI_EnvironmentSetHAHandler` |
| `OCI_SetSubscriptionPort` | `OCI_EnvironmentSetSubscriptionPort` |
| `OCI_SetUserPassword` | `OCI_DatabaseChangePassword` |

### Handle

| v4 name | v5 name |
|---------|---------|
| `OCI_GetUserData` | `OCI_HandleGetUserData` |
| `OCI_SetUserData` | `OCI_HandleSetUserData` |

### HashTable

| v4 name | v5 name |
|---------|---------|
| `OCI_HashAddInt` | `OCI_HashTableAddInt32` |
| `OCI_HashAddPointer` | `OCI_HashTableAddPointer` |
| `OCI_HashAddString` | `OCI_HashTableAddString` |
| `OCI_HashCreate` | `OCI_HashTableCreate` |
| `OCI_HashFree` | `OCI_HashTableFree` |
| `OCI_HashGetEntry` | `OCI_HashTableGetEntry` |
| `OCI_HashGetInt` | `OCI_HashTableGetInt32` |
| `OCI_HashGetPointer` | `OCI_HashTableGetPointer` |
| `OCI_HashGetSize` | `OCI_HashTableGetSize` |
| `OCI_HashGetString` | `OCI_HashTableGetString` |
| `OCI_HashGetType` | `OCI_HashTableGetType` |
| `OCI_HashGetValue` | `OCI_HashTableGetValue` |
| `OCI_HashLookup` | `OCI_HashTableLookup` |

### Iterator

| v4 name | v5 name |
|---------|---------|
| `OCI_IterCreate` | `OCI_IteratorCreate` |
| `OCI_IterFree` | `OCI_IteratorFree` |
| `OCI_IterGetCurrent` | `OCI_IteratorGetCurrent` |
| `OCI_IterGetNext` | `OCI_IteratorGetNext` |
| `OCI_IterGetPrev` | `OCI_IteratorGetPrev` |

### Message

| v4 name | v5 name |
|---------|---------|
| `OCI_MsgCreate` | `OCI_MessageCreate` |
| `OCI_MsgFree` | `OCI_MessageFree` |
| `OCI_MsgGetAttemptCount` | `OCI_MessageGetAttemptCount` |
| `OCI_MsgGetCorrelation` | `OCI_MessageGetCorrelation` |
| `OCI_MsgGetEnqueueDelay` | `OCI_MessageGetEnqueueDelay` |
| `OCI_MsgGetEnqueueTime` | `OCI_MessageGetEnqueueTime` |
| `OCI_MsgGetExceptionQueue` | `OCI_MessageGetExceptionQueue` |
| `OCI_MsgGetExpiration` | `OCI_MessageGetExpiration` |
| `OCI_MsgGetID` | `OCI_MessageGetID` |
| `OCI_MsgGetObject` | `OCI_MessageGetObject` |
| `OCI_MsgGetOriginalID` | `OCI_MessageGetOriginalID` |
| `OCI_MsgGetPriority` | `OCI_MessageGetPriority` |
| `OCI_MsgGetRaw` | `OCI_MessageGetRaw` |
| `OCI_MsgGetSender` | `OCI_MessageGetSender` |
| `OCI_MsgGetState` | `OCI_MessageGetState` |
| `OCI_MsgReset` | `OCI_MessageReset` |
| `OCI_MsgSetConsumers` | `OCI_MessageSetConsumers` |
| `OCI_MsgSetCorrelation` | `OCI_MessageSetCorrelation` |
| `OCI_MsgSetEnqueueDelay` | `OCI_MessageSetEnqueueDelay` |
| `OCI_MsgSetExceptionQueue` | `OCI_MessageSetExceptionQueue` |
| `OCI_MsgSetExpiration` | `OCI_MessageSetExpiration` |
| `OCI_MsgSetObject` | `OCI_MessageSetObject` |
| `OCI_MsgSetOriginalID` | `OCI_MessageSetOriginalID` |
| `OCI_MsgSetPriority` | `OCI_MessageSetPriority` |
| `OCI_MsgSetRaw` | `OCI_MessageSetRaw` |
| `OCI_MsgSetSender` | `OCI_MessageSetSender` |

### Object

| v4 name | v5 name |
|---------|---------|
| `OCI_ObjectGetBigInt` | `OCI_ObjectGetInt64` |
| `OCI_ObjectGetInt` | `OCI_ObjectGetInt32` |
| `OCI_ObjectGetRef` | `OCI_ObjectGetReference` |
| `OCI_ObjectGetSelfRef` | `OCI_ObjectGetSelfReference` |
| `OCI_ObjectGetShort` | `OCI_ObjectGetInt16` |
| `OCI_ObjectGetUnsignedBigInt` | `OCI_ObjectGetUInt64` |
| `OCI_ObjectGetUnsignedInt` | `OCI_ObjectGetUInt32` |
| `OCI_ObjectGetUnsignedShort` | `OCI_ObjectGetUInt16` |
| `OCI_ObjectSetBigInt` | `OCI_ObjectSetInt64` |
| `OCI_ObjectSetInt` | `OCI_ObjectSetInt32` |
| `OCI_ObjectSetRef` | `OCI_ObjectSetReference` |
| `OCI_ObjectSetShort` | `OCI_ObjectSetInt16` |
| `OCI_ObjectSetUnsignedBigInt` | `OCI_ObjectSetUInt64` |
| `OCI_ObjectSetUnsignedInt` | `OCI_ObjectSetUInt32` |
| `OCI_ObjectSetUnsignedShort` | `OCI_ObjectSetUInt16` |

### Reference

| v4 name | v5 name |
|---------|---------|
| `OCI_RefArrayCreate` | `OCI_ReferenceArrayCreate` |
| `OCI_RefArrayFree` | `OCI_ReferenceArrayFree` |
| `OCI_RefAssign` | `OCI_ReferenceAssign` |
| `OCI_RefCreate` | `OCI_ReferenceCreate` |
| `OCI_RefFree` | `OCI_ReferenceFree` |
| `OCI_RefGetHexSize` | `OCI_ReferenceGetHexSize` |
| `OCI_RefGetObject` | `OCI_ReferenceGetObject` |
| `OCI_RefGetTypeInfo` | `OCI_ReferenceGetTypeInfo` |
| `OCI_RefIsNull` | `OCI_ReferenceIsNull` |
| `OCI_RefSetNull` | `OCI_ReferenceSetNull` |
| `OCI_RefToText` | `OCI_ReferenceToText` |

### Resultset

| v4 name | v5 name |
|---------|---------|
| `OCI_FetchFirst` | `OCI_ResultsetFetchFirst` |
| `OCI_FetchLast` | `OCI_ResultsetFetchLast` |
| `OCI_FetchNext` | `OCI_ResultsetFetchNext` |
| `OCI_FetchPrev` | `OCI_ResultsetFetchPrev` |
| `OCI_FetchSeek` | `OCI_ResultsetFetchSeek` |
| `OCI_GetBigInt` | `OCI_ResultsetGetInt64` |
| `OCI_GetBigIntByName` | `OCI_ResultsetGetInt64ByName` |
| `OCI_GetColl` | `OCI_ResultsetGetCollection` |
| `OCI_GetCollByName` | `OCI_ResultsetGetCollectionByName` |
| `OCI_GetColumn` | `OCI_ResultsetGetColumn` |
| `OCI_GetColumnByName` | `OCI_ResultsetGetColumnByName` |
| `OCI_GetColumnCount` | `OCI_ResultsetGetColumnCount` |
| `OCI_GetColumnIndex` | `OCI_ResultsetGetColumnIndex` |
| `OCI_GetCurrentRow` | `OCI_ResultsetGetCurrentRow` |
| `OCI_GetDataLength` | `OCI_ResultsetGetDataLength` |
| `OCI_GetDataSize` | `OCI_ResultsetGetDataSize` |
| `OCI_GetDataSizeByName` | `OCI_ResultsetGetDataSizeByName` |
| `OCI_GetDate` | `OCI_ResultsetGetDate` |
| `OCI_GetDateByName` | `OCI_ResultsetGetDateByName` |
| `OCI_GetDouble` | `OCI_ResultsetGetDouble` |
| `OCI_GetDoubleByName` | `OCI_ResultsetGetDoubleByName` |
| `OCI_GetFile` | `OCI_ResultsetGetFile` |
| `OCI_GetFileByName` | `OCI_ResultsetGetFileByName` |
| `OCI_GetFloat` | `OCI_ResultsetGetFloat` |
| `OCI_GetFloatByName` | `OCI_ResultsetGetFloatByName` |
| `OCI_GetInt` | `OCI_ResultsetGetInt32` |
| `OCI_GetIntByName` | `OCI_ResultsetGetInt32ByName` |
| `OCI_GetInterval` | `OCI_ResultsetGetInterval` |
| `OCI_GetIntervalByName` | `OCI_ResultsetGetIntervalByName` |
| `OCI_GetLob` | `OCI_ResultsetGetLob` |
| `OCI_GetLobByName` | `OCI_ResultsetGetLobByName` |
| `OCI_GetLong` | `OCI_ResultsetGetLong` |
| `OCI_GetLongByName` | `OCI_ResultsetGetLongByName` |
| `OCI_GetNumber` | `OCI_ResultsetGetNumber` |
| `OCI_GetNumberByName` | `OCI_ResultsetGetNumberByName` |
| `OCI_GetObject` | `OCI_ResultsetGetObject` |
| `OCI_GetObjectByName` | `OCI_ResultsetGetObjectByName` |
| `OCI_GetRaw` | `OCI_ResultsetGetRaw` |
| `OCI_GetRawByName` | `OCI_ResultsetGetRawByName` |
| `OCI_GetRef` | `OCI_ResultsetGetReference` |
| `OCI_GetRefByName` | `OCI_ResultsetGetReferenceByName` |
| `OCI_GetRowCount` | `OCI_ResultsetGetRowCount` |
| `OCI_GetShort` | `OCI_ResultsetGetInt16` |
| `OCI_GetShortByName` | `OCI_ResultsetGetInt16ByName` |
| `OCI_GetStatement` | `OCI_ResultsetGetCursor` |
| `OCI_GetStatementByName` | `OCI_ResultsetGetCursorByName` |
| `OCI_GetString` | `OCI_ResultsetGetString` |
| `OCI_GetStringByName` | `OCI_ResultsetGetStringByName` |
| `OCI_GetStruct` | `OCI_ResultsetGetStruct` |
| `OCI_GetTimestamp` | `OCI_ResultsetGetTimestamp` |
| `OCI_GetTimestampByName` | `OCI_ResultsetGetTimestampByName` |
| `OCI_GetUnsignedBigInt` | `OCI_ResultsetGetUInt64` |
| `OCI_GetUnsignedBigIntByName` | `OCI_ResultsetGetUInt64ByName` |
| `OCI_GetUnsignedInt` | `OCI_ResultsetGetUInt32` |
| `OCI_GetUnsignedIntByName` | `OCI_ResultsetGetUInt32ByName` |
| `OCI_GetUnsignedShort` | `OCI_ResultsetGetUInt16` |
| `OCI_GetUnsignedShortByName` | `OCI_ResultsetGetUInt16ByName` |
| `OCI_GetVector` | `OCI_ResultsetGetVector` |
| `OCI_GetVectorByName` | `OCI_ResultsetGetVectorByName` |
| `OCI_GetXmlType` | `OCI_ResultsetGetXmlType` |
| `OCI_GetXmlTypeByName` | `OCI_ResultsetGetXmlTypeByName` |
| `OCI_IsNull` | `OCI_ResultsetIsColumnNull` |
| `OCI_IsNullByName` | `OCI_ResultsetIsColumnNullByName` |
| `OCI_SetStructNumericType` | `OCI_ResultsetSetStructNumericType` |
| `OCI_SetStructNumericTypeByName` | `OCI_ResultsetSetStructNumericTypeByName` |


### Statement

| v4 name | v5 name |
|---------|---------|
| `OCI_AllowRebinding` | `OCI_StatementAllowRebinding` |
| `OCI_BindArrayGetSize` | `OCI_StatementBindArrayGetSize` |
| `OCI_BindArrayOfBigInts` | `OCI_StatementBindInt64Array` |
| `OCI_BindArrayOfColls` | `OCI_StatementBindCollectionArray` |
| `OCI_BindArrayOfDates` | `OCI_StatementBindDateArray` |
| `OCI_BindArrayOfDoubles` | `OCI_StatementBindDoubleArray` |
| `OCI_BindArrayOfFiles` | `OCI_StatementBindFileArray` |
| `OCI_BindArrayOfFloats` | `OCI_StatementBindFloatArray` |
| `OCI_BindArrayOfIntervals` | `OCI_StatementBindIntervalArray` |
| `OCI_BindArrayOfInts` | `OCI_StatementBindInt32Array` |
| `OCI_BindArrayOfJsons` | `OCI_StatementBindJsonArray` |
| `OCI_BindArrayOfLobs` | `OCI_StatementBindLobArray` |
| `OCI_BindArrayOfNumbers` | `OCI_StatementBindNumberArray` |
| `OCI_BindArrayOfObjects` | `OCI_StatementBindObjectArray` |
| `OCI_BindArrayOfRaws` | `OCI_StatementBindRawArray` |
| `OCI_BindArrayOfRefs` | `OCI_StatementBindReferenceArray` |
| `OCI_BindArrayOfShorts` | `OCI_StatementBindInt16Array` |
| `OCI_BindArrayOfStrings` | `OCI_StatementBindStringArray` |
| `OCI_BindArrayOfTimestamps` | `OCI_StatementBindTimestampArray` |
| `OCI_BindArrayOfUnsignedBigInts` | `OCI_StatementBindUInt64Array` |
| `OCI_BindArrayOfUnsignedInts` | `OCI_StatementBindUInt32Array` |
| `OCI_BindArrayOfUnsignedShorts` | `OCI_StatementBindUInt16Array` |
| `OCI_BindArrayOfVectors` | `OCI_StatementBindVectorArray` |
| `OCI_BindArraySetSize` | `OCI_StatementBindArraySetSize` |
| `OCI_BindBigInt` | `OCI_StatementBindInt64` |
| `OCI_BindBoolean` | `OCI_StatementBindBoolean` |
| `OCI_BindColl` | `OCI_StatementBindCollection` |
| `OCI_BindDate` | `OCI_StatementBindDate` |
| `OCI_BindDouble` | `OCI_StatementBindDouble` |
| `OCI_BindFile` | `OCI_StatementBindFile` |
| `OCI_BindFloat` | `OCI_StatementBindFloat` |
| `OCI_BindInt` | `OCI_StatementBindInt32` |
| `OCI_BindInterval` | `OCI_StatementBindInterval` |
| `OCI_BindLob` | `OCI_StatementBindLob` |
| `OCI_BindLong` | `OCI_StatementBindLong` |
| `OCI_BindNumber` | `OCI_StatementBindNumber` |
| `OCI_BindObject` | `OCI_StatementBindObject` |
| `OCI_BindRaw` | `OCI_StatementBindRaw` |
| `OCI_BindRef` | `OCI_StatementBindReference` |
| `OCI_BindShort` | `OCI_StatementBindInt16` |
| `OCI_BindStatement` | `OCI_StatementBindCursor` |
| `OCI_BindString` | `OCI_StatementBindString` |
| `OCI_BindTimestamp` | `OCI_StatementBindTimestamp` |
| `OCI_BindUnsignedBigInt` | `OCI_StatementBindUInt64` |
| `OCI_BindUnsignedInt` | `OCI_StatementBindUInt32` |
| `OCI_BindUnsignedShort` | `OCI_StatementBindUInt16` |
| `OCI_BindVector` | `OCI_StatementBindVector` |
| `OCI_Describe` | `OCI_StatementDescribe` |
| `OCI_DescribeFmt` | `OCI_StatementDescribeFormat` |
| `OCI_Execute` | `OCI_StatementExecutePrepared` |
| `OCI_ExecuteAndGetResultset` | `OCI_StatementExecutePreparedAndGetResultset` |
| `OCI_ExecuteStmt` | `OCI_StatementExecute` |
| `OCI_ExecuteStmtAndGetResultset` | `OCI_StatementExecuteAndGetResultset` |
| `OCI_ExecuteStmtFmt` | `OCI_StatementExecuteFormat` |
| `OCI_GetAffectedRows` | `OCI_StatementGetAffectedRows` |
| `OCI_GetBatchError` | `OCI_StatementGetBatchError` |
| `OCI_GetBatchErrorCount` | `OCI_StatementGetBatchErrorCount` |
| `OCI_GetBind` | `OCI_StatementGetBind` |
| `OCI_GetBindAllocation` | `OCI_StatementGetBindAllocation` |
| `OCI_GetBindByName` | `OCI_StatementGetBindByName` |
| `OCI_GetBindCount` | `OCI_StatementGetBindCount` |
| `OCI_GetBindIndex` | `OCI_StatementGetBindIndex` |
| `OCI_GetBindMode` | `OCI_StatementGetBindMode` |
| `OCI_GetFetchMode` | `OCI_StatementGetFetchMode` |
| `OCI_GetFetchSize` | `OCI_StatementGetFetchSize` |
| `OCI_GetLongMode` | `OCI_StatementGetLongMode` |
| `OCI_GetNextResultset` | `OCI_StatementGetNextResultset` |
| `OCI_GetParseBindNames` | `OCI_StatementGetParseBindNames` |
| `OCI_GetPieceSize` | `OCI_StatementGetPieceSize` |
| `OCI_GetPrefetchMemory` | `OCI_StatementGetPrefetchMemory` |
| `OCI_GetPrefetchSize` | `OCI_StatementGetPrefetchSize` |
| `OCI_GetResultset` | `OCI_StatementGetResultset` |
| `OCI_GetSQLCommand` | `OCI_StatementGetSqlCommand` |
| `OCI_GetSQLVerb` | `OCI_StatementGetSqlVerb` |
| `OCI_GetSql` | `OCI_StatementGetSql` |
| `OCI_GetSqlErrorPos` | `OCI_StatementGetSqlErrorPos` |
| `OCI_GetSqlIdentifier` | `OCI_StatementGetSqlIdentifier` |
| `OCI_GetStatementType` | `OCI_StatementGetType` |
| `OCI_IsRebindingAllowed` | `OCI_StatementIsRebindingAllowed` |
| `OCI_Parse` | `OCI_StatementParse` |
| `OCI_ParseFmt` | `OCI_StatementParseFormat` |
| `OCI_Prepare` | `OCI_StatementPrepare` |
| `OCI_PrepareFmt` | `OCI_StatementPrepareFormat` |
| `OCI_RegisterBigInt` | `OCI_StatementRegisterInt64` |
| `OCI_RegisterDate` | `OCI_StatementRegisterDate` |
| `OCI_RegisterDouble` | `OCI_StatementRegisterDouble` |
| `OCI_RegisterFile` | `OCI_StatementRegisterFile` |
| `OCI_RegisterFloat` | `OCI_StatementRegisterFloat` |
| `OCI_RegisterInt` | `OCI_StatementRegisterInt32` |
| `OCI_RegisterInterval` | `OCI_StatementRegisterInterval` |
| `OCI_RegisterLob` | `OCI_StatementRegisterLob` |
| `OCI_RegisterNumber` | `OCI_StatementRegisterNumber` |
| `OCI_RegisterObject` | `OCI_StatementRegisterObject` |
| `OCI_RegisterRaw` | `OCI_StatementRegisterRaw` |
| `OCI_RegisterRef` | `OCI_StatementRegisterReference` |
| `OCI_RegisterShort` | `OCI_StatementRegisterInt16` |
| `OCI_RegisterString` | `OCI_StatementRegisterString` |
| `OCI_RegisterTimestamp` | `OCI_StatementRegisterTimestamp` |
| `OCI_RegisterUnsignedBigInt` | `OCI_StatementRegisterUInt64` |
| `OCI_RegisterUnsignedInt` | `OCI_StatementRegisterUInt32` |
| `OCI_RegisterUnsignedShort` | `OCI_StatementRegisterUInt16` |
| `OCI_RegisterVector` | `OCI_StatementRegisterVector` |
| `OCI_ReleaseResultsets` | `OCI_StatementReleaseResultsets` |
| `OCI_SetBindAllocation` | `OCI_StatementSetBindAllocation` |
| `OCI_SetBindMode` | `OCI_StatementSetBindMode` |
| `OCI_SetFetchMode` | `OCI_StatementSetFetchMode` |
| `OCI_SetFetchSize` | `OCI_StatementSetFetchSize` |
| `OCI_SetLongMode` | `OCI_StatementSetLongMode` |
| `OCI_SetPieceSize` | `OCI_StatementSetPieceSize` |
| `OCI_SetPrefetchMemory` | `OCI_StatementSetPrefetchMemory` |
| `OCI_SetPrefetchSize` | `OCI_StatementSetPrefetchSize` |

### Subscription

| v4 name | v5 name |
|---------|---------|
| `OCI_SubscriptionRegister` | `OCI_SubscriptionCreate` |
| `OCI_SubscriptionUnregister` | `OCI_SubscriptionFree` |

---

*Last reviewed against `develop-v5.0.0`. Update this file whenever the public API changes before release.*
