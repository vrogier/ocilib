# OCILIB v4 → v5 Migration Guide — C++ API

**Audience:** applications using the OCILIB **C++** header-only API (`ocilib.hpp`,
namespace `ocilib`).
For the C layer (`ocilib.h`), see `migration-guide-c-api.md`.

**Status:** final for v5.0.0.

> **Tip for automated migration:** this guide is written so it can be fed to an agentic
> coding tool. Every change is stated as a precise find → replace rule with exact
> signatures. Compile after each step; the compiler will surface every call site
> that still needs updating.

> **How to read this guide:** changes are ordered from most impactful to least.
> Steps 1–4 touch every program (compile-time). Step 5 is the dangerous one:
> it compiles silently but changes runtime behaviour. Steps 6–10 are mechanical or
> feature-scoped. Steps 11–12 only affect users of specific features.

> **Ownership vocabulary used in this guide:** **owned** means the recipient must
> release the object/handle; **borrowed** means a non-owning reference that must not
> be released and is valid only for a documented lifetime; **retained copy** means
> the library keeps an independent copy after the call; **retained borrowed reference**
> means the library keeps a non-owning reference and the referenced object must stay
> alive; **shared** means C++ wrappers share one underlying handle until the last
> wrapper release.


> **The big renaming:** v5 normalizes the entire public **C** API on the
> `OCI_<Type><Action>` handle model (~460 functions, 11 typedefs, 12 constants —
> see `migration-guide-c-api.md`, Appendix A). On the **C++** side, class and
> method names are essentially unchanged, with one clarity rename:
> `Connection::GetDatabase()` → `Connection::GetDatabaseName()`. If your code
> mixes `ocilib` wrappers with raw `OCI_*` calls, check the C guide for the
> functions you call directly.

---

## 1. Breaking changes at a glance

| # | Change | Effort |
|---|--------|--------|
| 1 | `Environment::Initialize()`/`Cleanup()` statics → `ocilib::Environment` object | Low–Medium |
| 2 | `Environment` static accessors → instance methods | Low (mechanical) |
| 3 | Value-type constructors take `const Environment&` (Number, Date, Interval, Timestamp, Vector) | Medium |
| 4 | Authentication redesign: `Connection`/`Pool` constructors and `Open()` take an `AuthInfo` object instead of `(db, user, pwd, sessionFlags)`; user/password convenience overloads removed | Medium (mechanical, every program) |
| 5 | **All** indexes switch from 1-based to **0-based**: `coll[i]`/`node[i]`, iterators, and every index-taking method; index lookups return `Int32` with `-1` = miss | Medium–High (runtime, not compile-time) |
| 6 | `Exception` model split: `GetType()` = error type, new `GetCategory()`, code getters → `GetCode()` | Low |
| 7 | Subscription port moved to `Environment::SetSubscriptionPort`; `Subscription` is constructor-based shared RAII (`Register`/`Unregister` removed); `Dequeue::Subscribe` is now a static batch call | Low–Medium |
| 8 | `Statement::Bind*` returns `BindInfo` instead of `void`; bind direction is immutable (`Register*` unchanged) | None (source-compatible) |
| 9 | `ocilib::Mutex`, `ocilib::Thread`, `ocilib::ThreadKey` removed | Low–High |
| 10 | `Environment::SessionXA` removed; explicit transaction branches remain available | Low |
| 11 | `Environment::GetAllocatedBytes(type)` removed; use `GetStats(Environment::StatBytes)` | Trivial |
| 12 | C++17 baseline required | None–Low |
| 13 | New views `rs.Rows()`, `rs.Columns()`, `ti.Columns()` — `Row`-based access + column descriptors | None (additive) |
| 14 | `OTEXT(x)` → `OCI_TEXT(x)`; underlying `otext` type → `OCI_Char` | Trivial (mechanical; old names still work via `compat.h`) |
| 15 | C callback typedefs renamed (`POCI_ERROR` → `OCI_ErrorHandler`, `POCI_NOTIFY` → `OCI_NotifyHandler`, `POCI_NOTIFY_AQ` → `OCI_AQNotifyHandler`, `POCI_TAF_HANDLER` → `OCI_TAFHandler`, `POCI_HA_HANDLER` → `OCI_HAHandler`) | Trivial (mechanical; old names still work via `compat.h`) |
| 16 | `Timestamp::Substract()` returns the `Interval` by value (interval type passed as argument) instead of filling a pre-allocated out-param | Trivial |
| 17 | `Lob`/`File`/`Reference::Clone()` removed — use construct + `Assign()` | Low (compile-time) |
| 18 | `Connection::GetDatabase()` renamed `Connection::GetDatabaseName()` | Trivial (mechanical) |
| 19 | Public `Set*` methods return their enclosing object reference (`T&`) instead of `void`, enabling chained configuration | None (source-compatible) |
| 20 | `Connection::GetPassword()` removed; use `Connection::ChangePassword(newPwd)` on an active connection, or `Environment::ChangePassword(auth, db, newPwd)` without one | Low |
| 21 | `GetSQLCommand()`/`GetSQLVerb()` renamed `GetSqlCommand()`/`GetSqlVerb()`; `Resultset::GetCount()` renamed `GetRowCount()` | Trivial (compile-time) |
| 22 | Legacy boolean-fetch `Resultset::operator++/--/+=/-=` removed; use `Next()`/`Prev()`/`Seek()` or `Rows()` | Low |
| 23 | Most input string parameters accept `StringArg` (`const OCI_Char*` or `const String&`) | None (source-compatible) |
| 24 | `Transaction` no longer exposes a caller-supplied `OCI_XID`; use the C API when one is required | Low |
| 25 | `Exception::GetMessage()` now returns only the source error message; the previous composed diagnostic moved to `Exception::ToString()` | Medium (silent semantic change) |
| 26 | `Connection::GetUserData()` / `Connection::SetUserData()` removed; the C handle `usrdata` mechanism is reserved by the C++ lifetime implementation | Low |

> **ABI warning:** v5 is source-migration oriented, not binary compatible.
> Compatibility macros preserve many old *source* names, but a v4-built executable,
> static library, or plugin cannot use a v5 OCILIB binary without being recompiled
> and relinked against the v5 headers/library.

**Overall estimate:** a typical app migrates in **under an hour**; the work is
mechanical and compiler-driven. The real risk is **Step 5 (0-based indexes)** —
it is a silent runtime change. Heavy users of `ocilib::Thread`/`Mutex` also need
a bit more care (see §11).

---

## 2. Step 1 — `Environment` is now a real object

v4 modelled the library state as a singleton accessed through `static` methods. v5
makes `ocilib::Environment` a **normal RAII object**: constructing it initializes the
library, destroying it frees it.

### v4

```cpp
#include "ocilib.hpp"

using namespace ocilib;

int main()
{
    Environment::Initialize(Environment::Threaded);
    /* ... work ... */
    Environment::Cleanup();
}
```

### v5

```cpp
#include "ocilib.hpp"

using namespace ocilib;

int main()
{
    Environment env(Environment::Threaded);
    /* ... work ... */
}   // env destructor performs the cleanup — no explicit call needed
```

### Exact rules

| v4 (static) | v5 (instance) |
|-------------|---------------|
| `Environment::Initialize(flags, libpath)` | `Environment env(flags, libpath)` — ctor throws `ocilib::Exception` on failure |
| `Environment::Cleanup()` | `env` destructor |
| `Environment::Initialized()` | no longer needed — a constructed `Environment` is always initialized |
| `Environment::GetInstance()` | `Environment::GetInstance(OCI_Environment* env)` — internal-ish; wraps an existing C handle |

The flag enum gains one value in v5: `Environment::Default`, `Environment::Threaded`,
`Environment::Events` are unchanged, and the new advanced `Environment::NoMutex`
modifier (combined with `Threaded`) selects the externally serialized tier — neither
Oracle nor OCILIB engages any mutex, valid only when the application fully serializes
the environment itself (typically one environment per worker thread). It requires
`Threaded` and is incompatible with `Events`; invalid combinations throw at
construction. Note also that `Events` now implies `Threaded` — an events environment
is always created threaded, since notification delivery is inherently concurrent.
See the `concurrency` documentation page for the full threading-tier contract.

> **Note:** v5 supports multiple `Environment` instances (each owns its OCI symbol
> table and handle store). The singleton/global-state assumption is gone — keep a
> reference to `env` and pass it to factories that need it.
>
> Object provenance is the application's responsibility: OCILIB does not
> systematically validate at runtime that composed objects were created from the
> same environment, connection, or statement. Do not mix independent handle
> hierarchies unless an API explicitly documents that combination as supported.
>
> **Lifetime ordering is contractual.** `env` must be constructed before and
> destroyed after every object belonging to it. For local objects, declare `env`
> first and rely on reverse destruction order:
>
> ```cpp
> {
>     Environment env;        // destroyed last
>     Connection con(...);    // destroyed before env
>     Statement st(con);      // destroyed before con
> }
> ```
>
> Do not store dependent objects in locations that outlive `env` (members, static
> objects, shared ownership captured elsewhere) unless their lifetimes are explicitly
> ended first.

---

## 3. Step 2 — `Environment` statics became instance methods

Every former `static` accessor is now called on your `env` object. Mechanical rename:

```cpp
/* v4 */                              /* v5 */
Environment::GetMode();          →    env.GetMode();  (see semantic note below)
Environment::GetImportMode();    →    env.GetImportMode();
Environment::GetCharset();       →    env.GetCharset();
Environment::GetCharMaxSize();   →    env.GetCharMaxSize();
Environment::GetCompileVersion();→    env.GetCompileVersion();
Environment::GetRuntimeVersion();→    env.GetRuntimeVersion();
Environment::EnableWarnings(b);  →    env.EnableWarnings(b);
Environment::SetFormat(t, f);    →    env.SetFormat(t, f);
Environment::GetFormat(t);       →    env.GetFormat(t);
Environment::GetLocaleString(c); →    env.GetLocaleString(c);
Environment::StartDatabase(...); →    env.StartDatabase(...);
Environment::ShutdownDatabase(..);→   env.ShutdownDatabase(...);
Environment::ChangeUserPassword(.);→  env.ChangePassword(auth, db, newPwd);
Environment::SetHAHandler(h);    →    env.SetHAHandler(h);
```

`GetCompileMajorVersion`/`GetCompileMinorVersion`/`GetCompileRevisionVersion` and the
runtime equivalents follow the same rule.

> **`GetMode()` semantic change.** In v4 it returned the flag value passed at
> initialization. In v5 it returns the *effective* mode read back from the C layer:
> an environment constructed with `Environment::Events` alone reports `Threaded` as
> well (events imply threaded mode), and the `NoMutex` modifier is reflected when
> used. Code comparing the mode against the exact constructor flags should compare
> with bitwise tests instead.

> **Warning delivery migration note.** `env.EnableWarnings(false)` now suppresses
> Oracle warnings at emission time. In v4 a disabled warning was still recorded
> internally and could invoke the C error handler even though `OCI_GetLastError()`
> hid it. In v5 no error object is created for a disabled warning, the error handler
> is not invoked, no warning diagnostic is logged, and no C++ exception is thrown.
> Enabled warnings remain `Exception::Warning` diagnostics. The setting is evaluated
> when the warning is raised; toggling it later does not retroactively hide or reveal
> the diagnostic.

### Memory / resource statistics

`Environment::GetAllocatedBytes` has been replaced by `Environment::GetStats`.

```cpp
/* v4 */ Environment::GetAllocatedBytes(Environment::AllocatedBytesAll);
/* v5 */ env.GetStats(Environment::StatBytes);
```

`Environment::AllocatedBytesFlags` (`AllocatedBytesOracle`, `AllocatedBytesOCILIB`,
`AllocatedBytesAll`) is **removed**. The new method takes an `OCI_Stat` value:

| `stat` value | Meaning |
|--------------|---------|
| `Environment::StatBytes` | Bytes allocated internally by OCILIB for that environment |
| `OCI_UST_HANDLES`    | OCI handles allocated for that environment |
| `OCI_UST_DESCRIPTORS`| OCI descriptors allocated for that environment |
| `OCI_UST_OBJECTS`    | OCILIB object instances allocated for that environment |

```cpp
OCI_UInt64 bytes = env.GetStats(Environment::StatBytes);
```

---

## 4. Step 3 — Constructors now take `const Environment&`

Standalone value objects that used to rely on the implicit global environment now take
your `env` explicitly. This is the widest-reaching change.

### Connections and pools — NOT here

`Connection` and `Pool` constructors/`Open()` do **not** take an environment
argument in v5: they were redesigned around the new `ocilib::AuthInfo` class,
which carries the environment with it. That is a redesign of its own — see
Step 4 (next but one section).

### Value types: `Number`, `Date`, `Interval`, `Timestamp`, `Vector`

Every constructor/allocator that previously defaulted to the global environment now
takes `const Environment&`:

```cpp
/* v4 */                              /* v5 */
Number n(true /*create*/);        →    Number n(env);        // valid number, initialized to 0
Number n(false);                  →    Number n;             // null — see note below
Number n(value);                  →    Number n(env, value);
Number n(str, format);            →    Number n(env, str, format);

Date d(true);                     →    Date d(env, true);
Date d(str, format);              →    Date d(env, str, format);
Date::SysDate();                  →    Date::SysDate(env);

Interval i(Interval::DaySecond);  →    Interval i(env, Interval::DaySecond);
Interval i(type, data);           →    Interval i(env, type, data);

Timestamp t(Timestamp::WithTimeZone);→ Timestamp t(env, Timestamp::WithTimeZone);
Timestamp t(type, data);          →    Timestamp t(env, type, data);
Timestamp::SysTimestamp(type);    →    Timestamp::SysTimestamp(env, type);
Vector v(con);                    →    Vector v(env);
```

Vectors are client-side descriptor objects. Construction and local manipulation depend
only on the Oracle client version (23.4+; 23.7+ for sparse-vector conversion). Using a
vector in SQL still requires a connection to a server supporting the `VECTOR` type.
Consequently, `Exception::GetConnection()` is empty for errors raised directly by local
vector operations; SQL errors still surface through their statement/connection context.

> **Note:** there is no public `Allocate()` escape hatch anymore — the internal
> `Allocate(OCI_Environment*, core::Handle*)` is private. Always construct value
> types through the `const Environment&` constructors (or `SysDate`/`SysTimestamp`).

> **Note — `Number` construction and null semantics changed:** in v4, a
> default-constructed `Number n;` (or `Number n(false)`) was null but *lazy* —
> assigning a scalar (`n = 1.0`) silently allocated it through the global
> environment, so the pattern worked. In v5 there is no global environment:
> assigning a scalar into a null `Number` **throws**. Use `Number n(env)` — it
> creates a valid number initialized to `0`, ready for assignment and arithmetic.
> The v4-style boolean constructor `Number(env, true/false)` does not exist
> anymore and fails to compile: pass a numeric initial value instead, or none
> for zero. Side benefit: in v4, `Number n(true)` held an *uninitialized* value
> (garbage, and `ToString()` raised `OCI-22060`) until first assignment; in v5
> `Number n(env)` is a defined zero from the start.


### Objects owned by parents: unchanged (no `env` needed)

Objects created from a `Connection`, `Statement` or `TypeInfo` do **not** take
`env` — the environment is deduced from the parent handle:

```cpp
Statement stmt(con);                 // con carries the environment
Object obj(typeInfo);                // typeInfo carries it
Reference ref(typeInfo);
Collection<T> coll(typeInfo);
Lob<Clob>/Clob lob(con);
File file(con);                      // and File(con, dir, name)
Long<Clong>/Clong lg(stmt);
Message msg(typeInfo);
Agent agent(con, name, address);
Enqueue eq(typeInfo, queueName);
Dequeue dq(typeInfo, queueName);
DirectPath dp(typeInfo, nbCols, nbRows, partition);
TypeInfo ti(con, name, type);
Transaction tr(con, timeout, flags); // caller-supplied XID: C API only
```

> **Why:** in v5, every `OCI_*` handle embeds its owning `OCI_Environment*`
> (`OCI_HandleGetEnvironment` on the C side). Internally,
> `HandleHolder::AcquireAllocated/AcquireTransient` no longer take an explicit
> `OCI_Environment*` — the environment is resolved from the parent or the handle
> itself.

`Subscription`, `Resultset`, `XmlType`, `Queue`, `QueueTable`, `Column`,
`Event`, `BindInfo` are unchanged.

---

## 5. Step 4 — Authentication redesign: the `ocilib::AuthInfo` class

v4 passed authentication material as constructor parameters: `user`, `pwd` and a
`sessionFlags` bitfield. v5 centralizes **all** authentication and
session-routing material in a single object — `ocilib::AuthInfo`, a thin RAII
wrapper over the C `OCI_AuthInfo` handle — which also carries the new v5
capabilities (proxy authentication, token authentication, sharding keys).

> **Why this matters for migration:** every `Connection`/`Pool` construction and
> every `Open()` call in your program changes shape. The transformation is
> mechanical and compile-time checked — the old overloads are *removed*, so the
> compiler flags every call site.

### 5.1 The new model

```cpp
Environment env(Environment::Threaded);

AuthInfo auth(env, OCI_TEXT("usr"), OCI_TEXT("pwd"));   // credentials ctor
Connection con(auth, OCI_TEXT("db"));
// auth may go out of scope here — scalar material is a retained copy
```

Key facts:

- `AuthInfo` is a small RAII handle object. It is **write-only**: populated
  exclusively through fluent setters that return `AuthInfo&`.
- **Scalar values are retained copies** — the connection or pool copies the
  scalar material it needs at creation time. The `AuthInfo` object may be a
  temporary or go out of scope right after creation; it can also be reused for
  any number of connections and pools.
- Copy construction, copy assignment and `Clone()` create independent retained
  copies of the scalar authentication material: mutating the copy does not
  mutate the source. Proxy connections and sharding keys remain retained
  borrowed references owned by the application. The token renewal callback
  function pointer is copied as a scalar value.
- The **environment is derived from the handle** — `Connection`/`Pool`
  constructors have *no* `const Environment&` parameter.
- An **empty** `AuthInfo` (no credentials set) means external (operating system)
  authentication — v4's empty user/password case.

### 5.2 Exact rules — `Connection`

| v4 | v5 |
|----|----|
| `Connection con(db, user, pwd, sessionFlags)` | `Connection con(auth, db)` |
| `con.Open(db, user, pwd, sessionFlags)` | `con.Open(auth, db)` |

Migration recipe per call site:

1. Construct the auth object: `AuthInfo auth(env, user, pwd);` — the
   convenience constructor covers the credentials case. For external
   authentication (v4 empty user/password) use `AuthInfo auth(env);` instead.
2. If `sessionFlags` is not `Environment::SessionDefault`:
   `auth.SetSessionMode(sessionFlags);` — the `Environment::SessionFlags` enum
   is unchanged (`SessionSysDba`, `SessionSysOper`, ...). If it is
   `SessionDefault`, nothing to do (default state).
3. Replace the construction: `Connection con(auth, db);` or `con.Open(auth, db);`

Inline form is fine too, because scalar material is retained as a copy at creation:

```cpp
Connection con(AuthInfo(env, OCI_TEXT("usr"), OCI_TEXT("pwd")), OCI_TEXT("db"));
```

### 5.3 Before / after examples

**Standard connection:**

```cpp
/* v4 */
Connection con(OCI_TEXT("db"), OCI_TEXT("usr"), OCI_TEXT("pwd"));

/* v5 */
Connection con(AuthInfo(env, OCI_TEXT("usr"), OCI_TEXT("pwd")), OCI_TEXT("db"));
```

**Administrative connection (SYSDBA):**

```cpp
/* v4 */
Connection con(OCI_TEXT("db"), OCI_TEXT("sys"), OCI_TEXT("pwd"), Environment::SessionSysDba);

/* v5 */
AuthInfo auth(env, OCI_TEXT("sys"), OCI_TEXT("pwd"));
auth.SetSessionMode(Environment::SessionSysDba);
Connection con(auth, OCI_TEXT("db"));
```

**External authentication (`connect /`, including `/ as sysdba`):**

```cpp
/* v4 */
Connection con(OCI_TEXT("db"), OCI_TEXT(""), OCI_TEXT(""));

/* v5 — an empty AuthInfo means external authentication */
Connection con(AuthInfo(env), OCI_TEXT("db"));

/* v5 — external + administrative mode, i.e. connect / as sysdba */
AuthInfo auth(env);
auth.SetSessionMode(Environment::SessionSysDba);
Connection con(auth, OCI_TEXT("db"));
```

**Default-constructed connection + Open():**

```cpp
/* v4 */
Connection con;
con.Open(db, user, pwd, Environment::SessionDefault);

/* v5 */
Connection con;
con.Open(AuthInfo(env, user, pwd), db);
```

### 5.4 Exact rules — `Pool`

| v4 | v5 |
|----|----|
| `Pool pool(db, user, pwd, poolType, sessionFlags, min, max, incr)` | `Pool pool(auth, db, poolType, min, max, incr)` |
| `pool.Open(db, user, pwd, poolType, sessionFlags, min, max, incr)` | `pool.Open(auth, db, poolType, min, max, incr)` |

Same recipe: credentials go into the `AuthInfo` constructor, the session flags
into `SetSessionMode()`. Note the trailing `incr` parameter now defaults to `1`.
The pool reads its mode from the handle **at creation time** — there is no
per-acquisition mode anymore.

### 5.5 Exact rules — `Pool::GetConnection`

`Pool::GetConnection(tag)` is unchanged for the common case. A new overload
`Pool::GetConnection(tag, auth)` takes a per-acquisition `AuthInfo` — a **new
capability**, not a migration requirement (see §5.7). Validation rejects
silently wrong usage up front:

- **Credential overrides throw on connection pools and homogeneous session
  pools** (pools created with base credentials), because Oracle silently ignores
  them there — per-acquisition identities require a session pool created
  *without* base credentials.
- **Proxy identities throw on homogeneous session pools** — Oracle does not
  support proxy sessions from them; pooled proxy authentication requires a
  session pool created without base credentials, with the application server
  credentials *and* the client identity supplied together per acquisition.
- **A non-default session mode throws** at acquisition time — the pool mode
  governs all its sessions uniformly.
- **Sharding keys and proxy identities throw at pool creation** — they are
  inherently per-acquisition material.

### 5.6 Session mode details

`AuthInfo::SetSessionMode()` accepts the unchanged `Environment::SessionFlags`
values (`SessionSysDba`, `SessionSysOper`, `SessionSysAsm`, `SessionSysBkp`,
`SessionSysDgD`, `SessionSysKmt`, `SessionSysRac`, `SessionPreAuth`). The
setter validates the combination immediately: mutually exclusive administrative
privilege bits throw, and preliminary authentication requires an administrative
privilege bit. (`Environment::SessionXA` no longer exists — see §12.)

### 5.7 New authentication capabilities (no v4 equivalent — nothing to migrate)

These are **new features** you can adopt after migrating — all are fluent
setters on `AuthInfo`:

- **Proxy authentication (n-tier middle tier)** — `SetProxyClientName()` /
  `SetProxyDistinguishedName()` / `SetProxyCertificate()` /
  `SetProxyInitialRoles()`: the end-user identity multiplexed through an
  application server session authenticated with its own credentials. Notes:
  certificate-based proxy authentication is deprecated by Oracle; initial client
  roles are only honored for shared sessions and throw otherwise.
  `SetProxyConnection()`: lightweight shared sessions multiplexed on the
  application server's physical connection — they cannot carry their own
  credentials, tokens or sharding keys, and the proxy connection must be a
  regular standalone connection. On heterogeneous session pools the application
  server credentials and the proxy identity are supplied together per
  acquisition through the `Pool::GetConnection(tag, auth)` overload.
- **Token authentication** — `SetBearerToken()` (OAuth2 / Microsoft Entra ID;
  requires Oracle client 19.16+ or 23ai+ — not supported on 21c), `SetIAMToken()`
  (OCI IAM proof-of-possession token plus its PEM private key; requires Oracle
  client 19.13+, 21.5+ with a limited feature set, or 23ai+),
  `SetTokenCallback()` (token renewal — a
  `std::function<void (TokenRenewal&)>`, session pools only, requires an
  initial token). Capturing lambdas, bound member functions and stateful
  function objects are supported. The callback has no user-context parameter:
  lambda captures are the idiomatic way to reach application state (static/global
  state or another mechanism owned by the application also works). The callback is invoked through a C/Oracle callback
  boundary and must never throw: OCILIB does not catch exceptions escaping the
  callback, and letting one cross the boundary is undefined behavior. Catch all
  exceptions inside it and leave the token unset if renewal cannot be performed.
  Token authentication cannot be combined with password
  credentials; tokens and sharding keys cannot be combined with preliminary
  authentication or administrative modes other than plain SYSDBA.
- **Sharding keys** — `SetShardingKeys(skey)` / `SetShardingKeys(skey, sskey)`:
  shard routing directives for standalone connections, or per-acquisition
  routing on pools.

### 5.7a Choosing where authentication material belongs

| Scenario | Pool type | Material at pool creation | Material at acquisition |
|---|---|---|---|
| Same database user, many reusable sessions | `Pool::ConnectionPool`, or `Pool::SessionPool` when tagging/session reuse matters | base user/password | omitted |
| Application server proxying end users | `Pool::SessionPool` created **without** base credentials | none (heterogeneous pool) | application-server credentials + proxy client identity |
| Shard-routed acquisition | supported pool type for the application topology | base credentials when identity is fixed; no sharding keys | sharding key / super-sharding key only |
| Token-authenticated pool | `Pool::SessionPool` | initial token and optional renewal callback | omitted; token material is pool-wide |
| Different database users through one pool | `Pool::SessionPool` created **without** base credentials | none (heterogeneous pool) | user/password for the acquired identity |

The rule of thumb is: **shared identity and pool-wide security material belong at
creation; routing directives and end-user identity belong at acquisition.** Supplying
material in the wrong place throws because it would otherwise be silently ignored
or create the wrong session shape.

### 5.8 Mechanical transformation summary (for automated migration)

```
Connection(DB, USER, PWD, FLAGS)  =>
    AuthInfo auth(env, USER, PWD)         [or AuthInfo auth(env) if USER/PWD empty]
    if FLAGS != Environment::SessionDefault: auth.SetSessionMode(FLAGS)
    Connection(auth, DB)

con.Open(DB, USER, PWD, FLAGS)      =>  con.Open(<same auth preparation>, DB)
Pool(DB, USER, PWD, TYPE, FLAGS, MIN, MAX, INCR) =>
    Pool(<same auth preparation>, DB, TYPE, MIN, MAX, INCR)
pool.Open(DB, USER, PWD, TYPE, FLAGS, MIN, MAX, INCR) =>
    pool.Open(<same auth preparation>, DB, TYPE, MIN, MAX, INCR)

Pool::GetConnection(TAG)  — unchanged
```

Common pitfalls:

- **Do not** pass `env` to `Connection`/`Pool` constructors — there is no
  environment parameter; it is derived from the `AuthInfo`.
- **Do not** look for the removed `(db, user, pwd, flags)` convenience
  overloads — they are gone by design so the compiler surfaces every call site.
- Make sure the `AuthInfo` is constructed on the **same** `Environment` you
  intend the connection to belong to — the environment of the auth object
  *is* the environment of the connection.
- When several connections share the same credentials, build one `AuthInfo`
  and reuse it.

---

### 5.9 Database administration — `StartDatabase` / `ShutdownDatabase`

Both methods keep being called on the `env` object but their authentication
arguments are replaced by an `AuthInfo` object, mirroring the C API change:

| v4 | v5 |
|----|----|
| `env.StartDatabase(db, user, pwd, startFlags, startMode, sessionFlags, spfile)` | `env.StartDatabase(auth, db, startFlags, startMode, spfile)` |
| `env.ShutdownDatabase(db, user, pwd, shutdownFlags, shutdownMode, sessionFlags)` | `env.ShutdownDatabase(auth, db, shutdownFlags, shutdownMode)` |

```cpp
AuthInfo auth(env, OCI_TEXT("sys_usr"), OCI_TEXT("sys_pwd"));
auth.SetSessionMode(Environment::SessionSysDba | Environment::SessionPreAuth);

env.StartDatabase(auth, db, Environment::StartForce, Environment::StartFull);
env.ShutdownDatabase(auth, db, Environment::ShutdownAbort, Environment::ShutdownFull);
```

The session mode must be `SessionSysDba | SessionPreAuth` or
`SessionSysOper | SessionPreAuth` — preliminary authentication is now supplied
**explicitly** instead of being added internally, and OCILIB normalizes it away
for the phases where Oracle does not use it. The same `AuthInfo` can therefore
drive both operations. Proxy authentication, sharding keys and token material
are rejected for database administration.

## 6. Step 5 — `[]` and iterators switch to 0-based (the silent trap); new `Rows()`/`Columns()` views

### 5.1 Breaking — all indexes switch to 0-based

In v4, every index in the C++ API was 1-based, like the C API. In v5, **all
indexes are 0-based uniformly** — `operator[]`, iterators, and every
index-taking method (`Get`, `GetItem`, `GetFieldByIndex`, `GetColumn`, `Seek`,
`SetEntry`, …). Name-lookup and position accessors that can miss now return
`Int32` with `-1` meaning "not found / no position" instead of `0`.

> **This is the highest-risk change in v5.** `coll[1]`, `rs.Get<String>(1)`,
> `for (i = 1; i <= n; ++i)` all still compile — they just read the *wrong*
> element. Audit every literal index and every index loop deliberately.

```cpp
/* ---- v4 ---- */
for (OCI_UInt32 i = 1, n = coll.GetSize(); i <= n; ++i)
    process(coll[i]);                     // coll[1] = first element
auto it = coll.begin();                   // position 1
for (; it != coll.end(); ++it) { /* ... */ }

/* ---- v5 ---- */
for (OCI_UInt32 i = 0, n = coll.GetSize(); i < n; ++i)
    process(coll[i]);                     // coll[0] = first element
auto it = coll.begin();                   // position 0 — end() is now GetCount()
for (; it != coll.end(); ++it) { /* ... */ }  // unchanged — iterators self-adjust
```

### Exact rules

| v4 | v5 |
|----|----|
| `coll[i]`, `node[i]` — `i` 1-based | same syntax, `i` **0-based** |
| `Collection<T>::begin()`/`end()` — positions 1 / `count+1` | positions **0** / `count` |
| `coll[i]`/`node[i]` loops written `i = 1; i <= n` | rewrite `i = 0; i < n` — or better, a range-for |
| `coll.GetElem(i)`, `coll.IsElementNull(i)`, `row.Get(i)`, `rs.GetColumn(i)`, `rs.Seek(SeekAbsolute, i)`, `ti.GetColumn(i)` — `i` 1-based | same methods — `i` now **0-based** (absolute seeks take the row index directly) |
| `stmt.GetBind(i)`, `stmt.BindToResultSet`, `BindInfo` array positions (`SetNullAtPos`, `SetDataSizeAtPos`, `GetDataSizeAtPos`, `IsNullAtPos`), `dp.SetColumn(i,…)`, `dp.SetEntry(row,col,…)` — 1-based | same — all **0-based** |
| `rs.GetColumnIndex(name)`, `ti.GetColumnIndex(name)`, `stmt.GetBindIndex(name)` — 1-based, `0` = not found | `Int32` result — **0-based** index, **`-1`** = not found |
| `rs.GetCurrentRow()` — 1-based, `0` = not fetched | `Int32` result — **0-based** row, **`-1`** if not fetched/empty |
| `ex.GetRow()` — 1-based array-DML row, `0` = N/A | `Int32` result — **0-based** row, **`-1`** if unrelated |

### 5.2 Additive — `rs.Rows()`, `rs.Columns()`, `ti.Columns()` and `Row`-based access

v4's `rs.Next()`/`rs.Get<T>(i)` still compiles and works —
`Resultset` keeps its navigation methods and direct getters. The legacy
boolean-fetch `operator++`/`--`/`+=`/`-=` on `Resultset` itself was removed; use
`Next()`/`Prev()`/`Seek()` or the `Rows()` view. v5 *adds* a
`Row` view + column views; the new idiom keeps data access on `row`:

```cpp
/* v4 idiom — index updated to 0-based */
while (rs++)
    ocout << rs.Get<String>(0) << oendl;

/* v5 idiom — row-based access */
for (auto&& row : rs.Rows())
    ocout << row.Get<String>(0) << oendl;

rows.FetchedCount();                      // rows fetched so far
Row  r   = rs.Rows()[2];                  // 0-based absolute seek — scrollable
                                          // only; throws OCI-10002 forward-only.
                                          // transient proxy — use it before the
                                          // next cursor movement

auto cols = rs.Columns();                 // ResultsetColumns — descriptor view
cols.Size();                              // column count
Column c = cols[0];                       // 0-based — first column (== GetColumn(0))
Column n = cols["ENAME"];
cols.At(0); cols.Contains("ENAME"); cols.IndexOf("ENAME"); // 0-based / -1
for (auto&& col : cols) { /* ColumnIterator — random access, 0-based */ }

TypeInfo ti(con, "EMP", TypeInfo::Table);
for (auto&& col : ti.Columns()) { /* TypeInfoColumns — same surface */ }
```

| New member | Purpose |
|------------|---------|
| `rs.Rows()` → `ResultsetRows` | `begin()`/`end()` (`RowIterator`), `FetchedCount()`, `rows[i]` (0-based seek) |
| `rs.Columns()` → `ResultsetColumns` | `begin()`/`end()` (`ColumnIterator`), `Size()`, `[i]`/`["name"]` (0-based), `At`, `Contains`, `IndexOf` (−1 miss) |
| `ti.Columns()` → `TypeInfoColumns` | same view on type columns |
| `ti.GetColumnIndex(name)` | 0-based column index, -1 = not found |
| `Row` | proxy for the current row — `Get<T>(i)`/`Get<T>(name)`/`GetOptional<T>`/`As<T...>()` |

#### The `Row` proxy

`Row` is a lightweight proxy bound to the resultset's *current* row — it owns
no data and is cheap to copy. It is produced by dereferencing a `RowIterator`
(`*it`) or by `rows[i]`. **Treat it as transient:** any subsequent fetch, seek,
or iterator movement changes the underlying row and invalidates the proxy. Copy
out the column values you need with `Get<T>()`; do not store `Row` objects.

```cpp
for (auto&& row : rs.Rows())
{
    String name       = row.Get<String>(0);            // 0-based column index
    int    salary     = row.Get<int>(OCI_TEXT("SAL"));    // by column name
    auto   comm       = row.GetOptional<int>(OCI_TEXT("COMM")); // std::optional —
                                                  // std::nullopt on SQL NULL
}
```

| `Row` member | Notes |
|--------------|-------|
| `Get<T>(UInt32 index)` | column value by 0-based index — same typed getters as `Resultset::Get<T>` |
| `Get<T>(StringArg name)` | column value by name |
| `GetOptional<T>(index)` / `GetOptional<T>(name)` | `std::optional<T>`; `std::nullopt` on SQL NULL |
| `As<T...>()` | tuple of the first columns, starting at index 0; use `std::optional<U>` elements for nullable columns |

Typed tuple extraction is the concise form for fixed SELECT lists:

```cpp
for (auto [id, name, salary] : rs.Rows().As<int, String, std::optional<double>>())
{
    /* id/name/salary are copied values for the current row */
}
```

Column positions are 0-based. `row.As<T...>()` reads columns `0..sizeof...(T)-1`;
`rs.Rows().As<T...>()` is a typed single-pass view yielding `std::tuple<T...>`.

#### `ResultsetRows` / `RowIterator`

- `rs.Rows()` is a **view**, not a copy — iterating it fetches rows through the
  underlying `Resultset`, which must outlive the view.
- `begin()` performs the first `Next()`; `end()` is the past-the-end sentinel.
  `RowIterator` is a single-pass input iterator: `*it` → `Row`, `++` → `Next()`.
- Iterator copies do **not** have independent positions. `auto it2 = it` still
  points at the same resultset cursor; advancing either copy advances both.
  Use one active traversal per resultset.
- Scrollable resultsets also get `--`, `+=`, `-=` on the iterator and
  `rows[i]` absolute seek (0-based). These are cursor-movement operations, not
  independent random access: they mutate the resultset position and invalidate
  previously returned `Row` proxies. All seek operations throw `Exception`
  (OCI-10002) on forward-only resultsets.
- `rows.FetchedCount()` = number of rows fetched so far (`GetCurrentRow()+1`), i.e.
  the rows already consumed — not a total count for forward-only resultsets.

#### `ColumnView` / `ColumnIterator` — `rs.Columns()` and `ti.Columns()`

`rs.Columns()` (`ResultsetColumns`) and `ti.Columns()` (`TypeInfoColumns`)
share the same `ColumnView<T>` surface over `Column` descriptors:

- `Size()` — column count
- `cols[i]` / `cols.At(i)` — column by 0-based index (`At` bounds-checks)
- `cols["name"]` — column by name (throws if absent — check `Contains` first)
- `Contains(name)` → `bool`; `IndexOf(name)` → 0-based index or `-1`
- `begin()`/`end()` → `ColumnIterator` (random access, 0-based), yielding
  `Column` objects with the usual `GetName`/`GetType`/`GetSQLType`/size/precision/
  scale/nullable accessors

---

## 7. Step 6 — `Exception`: type, category and unified error code

v4's `Exception::ExceptionType` conflated the **error type** (error vs warning)
with the **origin** (Oracle vs OCILIB) in a single enum, and split the error code
across two getters. v5 separates the three axes:

| Axis | v4 | v5 |
|------|----|----|
| Type | `GetType()` → `Exception::OracleWarning` | `GetType()` → `Exception::Error` / `Exception::Warning` |
| Origin | `GetType()` → `Exception::OracleError` / `Exception::OcilibError` | `GetCategory()` → `Exception::OracleError` / `Exception::OcilibError` / `Exception::JsonError` |
| Code | `GetOracleErrorCode()` / `GetInternalErrorCode()` | `GetCode()` — code in the category's namespace |

### Exact rules

| v4 | v5 |
|----|----|
| `e.GetType() == Exception::OracleError` | `e.GetCategory() == Exception::OracleError` |
| `e.GetType() == Exception::OcilibError` | `e.GetCategory() == Exception::OcilibError` |
| `e.GetType() == Exception::OracleWarning` | `e.GetType() == Exception::Warning` |
| `e.GetOracleErrorCode()` | `e.GetCode()` |
| `e.GetInternalErrorCode()` | `e.GetCode()` |

- `Exception::GetType()` keeps its name but now returns the **error type** only —
  an `ExceptionType` (`Exception::Error` = `OCI_ERR_TYPE_ERROR`,
  `Exception::Warning` = `OCI_ERR_TYPE_WARNING`).
- **New** `Exception::GetCategory()` returns an `ExceptionCategory` — which
  subsystem raised the error: `Exception::OracleError` (`OCI_ERR_CAT_OCI`),
  `Exception::OcilibError` (`OCI_ERR_CAT_LIB`), `Exception::JsonError`
  (`OCI_ERR_CAT_JZN`).
- **Removed** `Exception::GetOracleErrorCode()` and
  `Exception::GetInternalErrorCode()` — use `UInt32 Exception::GetCode()`,
  whose namespace is given by `GetCategory()` (ORA-XXXXX for `OracleError`,
  an `OCI_ERR_*` code for `OcilibError`, a JZN `jsonerr` for `JsonError`).
- The underlying C thread-error slot is reset on entry to every OCILIB call,
  including cleanup calls. C++ exceptions copy the diagnostic fields before they
  propagate, but mixed C/C++ code must read `OCI_GetLastError()` before invoking
  any further OCILIB function.
- `Exception::OracleError` / `Exception::OcilibError` keep their names but moved
  from `ExceptionTypeValues` to `ExceptionCategoryValues`; `OracleWarning` was
  replaced by the type value `Exception::Warning`. Comparing `GetType()`
  against a category value no longer compiles (`core::Enum` only compares
  against its own enum type) — the compiler catches every stale site.

### `GetMessage()` / `ToString()` semantic split — silent breaking change

In v4 (and early v5 development), `Exception::GetMessage()` returned the
**composed** diagnostic:

```text
Error occurred at OcilibStatementExecuteInternal: ORA-00942: table or view does not exist
```

In final v5, `Exception::GetMessage()` returns only the **source** message
emitted by the originating subsystem — `ORA-00942: ...` for an Oracle error or
`LIB-00007: ...` for an OCILIB error. The composed diagnostic moved to the new
`Exception::ToString()` method. `what()` still returns the composed diagnostic.

**Exact migration rule:**

```cpp
/* to preserve v4 behavior exactly */
<exception-object>.GetMessage()  →  <exception-object>.ToString()
```

Apply that replacement at logging, display, test-assertion and message-storage
call sites that expect the leading `Error occurred at <location>:` part. Keep
(or deliberately adopt) `GetMessage()` only where the raw source message is
wanted. Unlike the accessor split above, this change is **not** compile-time
detected: the method still exists with the same signature but different content.
Audit every `GetMessage()` call on `ocilib::Exception` manually.

OCILIB-category source messages also gain a uniform five-digit prefix in v5:
`LIB-00007: A null connection has been provided`, mirroring Oracle's
`ORA-00955: ...` token shape. Because the prefix is part of the source message,
it appears in both `GetMessage()` and the composed `ToString()`/`what()` text
for library errors. Oracle-category composed strings are byte-identical apart
from the accessor split.

### Source objects are null once destroyed

`Exception::GetConnection()` and `Exception::GetStatement()` return the object the
error was raised on **only if it still exists**; otherwise they return a null object
(`IsNull()` is true). An exception never keeps its source statement or connection
alive.

Stack unwinding completes before a `catch` block runs, so a statement or connection
declared *inside* the `try` block is already destroyed when the exception is
inspected. Using the accessors in that situation is now well defined — the result is a
null object instead of a wrapper around a freed handle. Always test the result before
using it.

To have the source object available in the handler:

- declare the `Statement` and its `Connection` outside the `try` block that surrounds
  the failing call (the usual layout), or
- catch the exception inside the scope of those objects, or
- copy what the handler needs (for instance the SQL text) into variables declared
  outside the `try` block before executing.

The durable exception data are the copied scalar/string fields — type, category,
code, message and row. They never depend on the source objects and survive copies,
storage and rethrow on another thread. A non-null source object shares ownership with
the original: do not store it beyond error handling, as it would keep the statement or
session open.

`Exception::what()` no longer returns a null pointer: it returns an empty string when
no message is available. In Unicode builds the wide composed text is converted to
narrow characters with the current C locale: error text that cannot be represented in
that locale (for example accented characters under the default `"C"` locale) converts
to an empty string. This conversion behavior is unchanged from v4 — only the textual
content is affected, never `GetMessage()` or `ToString()`, which stay in the native
character type. Applications relying on `what()` for non-ASCII messages should set a
UTF-8 locale (for example `setlocale(LC_CTYPE, ".UTF8")`).

```cpp
/* v4 */
catch (Exception& e)
{
    if (e.GetType() == Exception::OracleError)
        cout << "ORA-" << e.GetOracleErrorCode() << ": " << e.GetMessage();
}

/* v5 */
catch (Exception& e)
{
    if (e.GetCategory() == Exception::OracleError)
        cout << e.ToString();   /* composed diagnostic; GetMessage() is source-only */
}
```

---

## 8. Step 7 — Behavioural changes with unchanged signatures

Do not rely on the compiler alone — these compile fine but behave differently:

1. **Errors are always per-thread.** The C layer no longer needs an opt-in flag for
   thread-local errors; `ocilib::Exception` reflects the calling thread's error. No
   code change needed — just be aware the behavior is uniform now.
2. **`Environment` is not a singleton.** Code that assumed "one global environment"
   (e.g. helper functions creating `Connection`s without parameters) now needs the
   `env` passed in explicitly — this is the main source of call-site churn.
3. **Row-level notifications now fire.** If you subscribe with `ChangeType::Row`
   (`OCI_CNT_ROWS`), you now actually receive per-row events with rowids. Audit
   handlers that assumed rows were never delivered.
4. **AQ dequeue registration is transactional at the OCILIB level.**
   `Dequeue::Subscribe` validates the batch before changing state, registers all
   queues in one OCI call, and rolls back callback registration/partial Oracle
   registrations on failure — while also fixing `ORA-24915` listener-restart
   failures.
5. **`Statement::GetBindIndex` no longer reports registered binds.** In v4, names
   created by `RegisterXxx()` leaked through the shared name map, returning an
   internal position that could not be used with `GetBind()`. In v5 it returns
   **`-1`** for register names — registers are out-params, not binds.
6. **Copy semantics use shared ownership backed by `std::shared_ptr` — for
   resource handles.** Wrappers such as `Environment`, `Connection`, `Statement`,
   `Resultset`, `Pool` or `Transaction` behave as reference-counted smart
   handles — copying shares the underlying handle, released when the last
   wrapper dies. The old manual reference-list internals are gone; no source
   change expected. **Value types are the deliberate exception**: `Date`,
   `Number`, `Timestamp`, `Interval`, `Vector`, `Object`, `Collection<T>`,
   `Json` and `AuthInfo` perform deep copies on copy construction and copy
   assignment (see step 13).
7. **`TypeInfo` wrong-kind probes now throw consistently.** Constructing a `TypeInfo`
   for an existing object with the wrong `TypeInfo::Type` (e.g. a view probed as
   `TypeInfo::Table`) now throws through the normal error channel, because the C
   layer records `OCI_ERR_TYPEINFO_DATATYPE` in that case; in v4 the underlying
   `NULL` came back with no error recorded. Nonexistent objects are unchanged —
   they still surface `ORA-04043`.
8. **Library error text gains the `LIB-XXXXX` prefix.** Composed diagnostics for
   OCILIB-category errors change from `Error occurred at <location>: A null ...`
   to `Error occurred at <location>: LIB-00007: A null ...` (with the actual
   five-digit error code). Oracle-category diagnostics are unchanged.
9. **New opt-in logging** (process-wide): `OCILIB_LOG_LEVEL`,
   `OCILIB_LOG_CAT`, `OCILIB_LOG_OUTPUT` — set before constructing
   `Environment` — or configured at runtime through `ocilib::Log::SetConfiguration()`,
   whose `std::function` handler receives `Log::Message` lines with zero-copy
   `StringView` text (valid for the duration of the call) for bridging into
   application logging systems. Useful for debugging a migration.

---

## 9. Step 8 — Notifications and AQ

### 8.1 Port is configured on the environment

```cpp
/* v4 — port passed at each registration */
sub.Register(con, name, changes, handler, port, timeout);

/* v5 — configure once on the environment */
env.SetSubscriptionPort(port);
unsigned int port = env.GetSubscriptionPort();   // read back / auto-assigned
```

### 8.2 `Subscription` is constructor-based shared RAII

```cpp
/* v4 */
Subscription sub;
sub.Register(con, name, changes, handler, port, timeout);
/* ... */
sub.Unregister();

/* v5 */
env.SetSubscriptionPort(port);              // once, before the first subscription
Subscription sub(con, name, changes, handler,
                 Subscription::ModeDefault, timeout);
/* ... — no Unregister(): the last owning wrapper release unregisters and frees it */
```

`Subscription::Register()` and `Subscription::Unregister()` are removed. Creation is
the constructor, whose signature is:

```cpp
Subscription(const Connection& connection, StringArg name, ChangeTypes changeTypes,
             NotifyHandlerProc handler,
             SubscriptionMode mode = Subscription::ModeDefault,
             UInt32 timeout = 0);
```

`mode` is a `Subscription::SubscriptionMode` enum (`Subscription::ModeDefault` /
`Subscription::ModeSecureNotification`, i.e. `OCI_SRM_*`). Keep the default to
preserve v4 behavior; `ModeSecureNotification` requires Oracle client 12c+.

Like `Connection` and `Pool`, subscription wrappers share ownership of the same
underlying handle: copies do not duplicate the server registration. The callback
registration is removed automatically and the subscription is unregistered/freed when
the last owning wrapper is released. The default constructor still creates a null
subscription, which is useful as a movable/assignable member or out-of-scope target;
assigning a null subscription is the explicit way to release one ownership reference
early:

```cpp
Subscription sub;
{
    Subscription registered(con, name, changes, handler);
    sub = registered;       // shared ownership — no second server registration
}                           // registered releases one reference; sub remains valid

sub = Subscription();       // release this reference; teardown occurs with the last owner
```

The `Environment` destructor remains the safety net for subscriptions still owned at
environment shutdown, but depending on that order is not the intended lifecycle.

### 8.3 `Dequeue::Subscribe` is now a static batch call

```cpp
/* v4 — instance method, one dequeue, explicit port */
dequeue.Subscribe(port, timeout, handler);

/* v5 — static, registers all dequeues at once */
std::vector<Dequeue> queues = { dq1, dq2, dq3 };
Dequeue::Subscribe(con, queues, timeout, handler);
```

`Environment::Events` must still be passed to the `Environment` constructor for
notifications to work. It cannot be enabled later on an existing environment;
without it, registration fails when attempted because the Oracle client
notification machinery was never started.

Lifecycle rules are explicit in v5:

- all entries are validated before any dequeue subscription state is changed;
- a dequeue that is already subscribed is rejected instead of being silently
  unsubscribed and re-registered — call `Unsubscribe()` first when replacement
  is intended;
- passing the same dequeue twice in one batch is rejected;
- if registration throws, no subscription is attached to the dequeues and OCILIB
  performs a best-effort rollback of partially registered Oracle handles and of
  the C++ callback registry;
- an empty consumer string is treated as no consumer when composing
  `[schema.]queue[:consumer]`, so it no longer produces an invalid trailing
  colon.

---

## 10. Step 9 — `Bind` returns `BindInfo`; direction is immutable

All `Statement::Bind<…>(...)` overloads return a `BindInfo` object wrapping the
created `OCI_Bind` handle instead of `void` — **`Statement::Register<…>` is
unchanged** and still returns `void`:

```cpp
/* v4 */ st.Bind<int>(":n", n, BindInfo::In);
/* v5 */ BindInfo b = st.Bind<int>(":n", n, BindInfo::In);
```

Ignoring the return value is legal, so existing call sites remain source-compatible.
`Statement::GetBind()` still exists for retrieval by index/name. On failure an
`ocilib::Exception` is thrown as before.

Bind direction is specified directly in the `Statement::Bind` call and is immutable
for the lifetime of the bind. There is no `BindInfo::SetDirection` method:

```cpp
st.Bind(":empno",   empno,   BindInfo::In);
st.Bind(":new_sal", new_sal, BindInfo::Out);
st.Bind(":factor",  factor,  BindInfo::InOut);
```

> **Naming note:** the `OCI_Bind` wrapper class remains `BindInfo`, not `Bind` —
> `Statement` already declares member functions named `Bind(...)`, so inside
> `Statement`'s scope the identifier `Bind` would resolve to the member function and
> collide with the type name. `BindInfo` stays.

---

## 11. Step 10 — Removed `ocilib::Mutex` / `ocilib::Thread` / `ocilib::ThreadKey`

All three classes are deleted along with the underlying C API. Replace with standard
C++ facilities:

| v4 | v5 (standard C++) |
|----|-------------------|
| `ocilib::Mutex m; m.Acquire(); m.Release();` | `std::mutex m; { std::lock_guard<std::mutex> lk(m); ... }` |
| `ocilib::Thread t; t.Run(func, arg); t.Join();` | `std::thread t(func, arg); t.join();` |
| `ocilib::ThreadKey::Create(name, dtor); SetValue/GetValue` | `thread_local` variables, or `std::map<std::thread::id, T>` |

> **Effort:** trivial for a couple of mutexes; more work if you built abstractions on
> `ocilib::Thread`. `ocilib::ThreadKey`'s name-keyed global registry has no standard
> equivalent — most uses translate to `thread_local`.

The library itself is still thread-safe — pass `Environment::Threaded` to the
`Environment` constructor as before. The threading tiers and object-sharing rules
are now a documented contract (see the `concurrency` documentation page): default
mode for single-threaded use, `Threaded` for shared environments, and the new
advanced `NoMutex` modifier for externally serialized environments. In non-shared
tiers the C++ object-lifetime bookkeeping skips its internal locking entirely,
reducing per-operation overhead.

---

## 12. Step 11 — XA session mode removal

`Environment::SessionXA` / `OCI_SESSION_XA` is gone. Remove it from session flags.
This was the automatic XA session integration mode; it is not the same thing as the
explicit transaction-branch API. `Transaction` objects still expose Oracle local and
global branch operations, but the v5 C++ constructor always passes a null XID to the
C API. Use `OCI_TransactionCreate()` directly when a caller-supplied `OCI_XID` is
required. Full XA resource-manager integration remains outside OCILIB.

---

## 13. Step 12 — `Timestamp::Substract` returns the interval

The static subtraction helper no longer writes into a caller-allocated `Interval`:
it allocates the result internally and returns it by value. The interval type —
which the out-param implicitly carried — is now an explicit parameter.

### v4

```cpp
Interval diff(env, Interval::DaySecond);
Timestamp::Substract(ts1, ts2, diff);
```

### v5

```cpp
Interval diff = Timestamp::Substract(ts1, ts2, Interval::DaySecond);
```

### Exact rule

| v4 | v5 |
|----|----|
| `static void Substract(const Timestamp& lsh, const Timestamp& rsh, Interval& result)` | `static Interval Substract(const Timestamp& lsh, const Timestamp& rsh, IntervalType type)` |

Pick `Interval::DaySecond` to keep full precision (days, hours, minutes, seconds);
`Interval::YearMonth` discards the days/time part. Returning by value is cheap:
`Interval` is a reference-counted handle wrapper.

---

## 14. Step 13 — Copy semantics: shallow `Clone()` methods removed

In v4, `Lob::Clone()`, `File::Clone()` and `Reference::Clone()` suggested a deep
copy but duplicated only the locator/reference — both instances kept addressing
the **same** LOB content, file, or target object. In v5 these methods are
**removed** and replaced by an explicit `Assign()` method whose name says what
it does:

### v4

```cpp
Blob copy = lob.Clone();      // looks deep — actually shares the LOB content
File copy = file.Clone();     // same file locator
Reference copy = ref.Clone(); // same target object
```

### v5

```cpp
Blob copy(con);               // construct a destination first
copy.Assign(lob);             // locator assignment — same LOB content

File copy2;                   // or default-construct:
copy2.Assign(file);           // Assign allocates the locator for null wrappers
```

### Exact rules

| v4 | v5 |
|----|----|
| `Lob<T,U>::Clone()` | removed — construct + `Lob::Assign(const Lob&)` |
| `File::Clone()` | removed — construct + `File::Assign(const File&)` |
| `Reference::Clone()` | removed — construct + `Reference::Assign(const Reference&)` |

`Assign()` allocates the destination handle first when called on a
default-constructed (null) wrapper, using the source connection/type
information — so `Blob b; b.Assign(src);` works.

Value/content types are unaffected: `Date`, `Timestamp`, `Interval`, `Number`,
`Object`, `Collection<T>` and `Json` keep their `Clone()` methods,
which genuinely return independent copies. `JsonNode` has no `Clone()` — a node
only exists within its document; use `CopyFrom()` to copy node content into an
existing node, including across documents. Internally they now delegate to the
new one-call C clones (`OCI_DateClone()` and siblings), so the create-then-copy
dance no longer appears in the wrapper implementations.

`Vector` joins the value-type family in v5: it gains a copy constructor, copy
assignment and `Clone()`, all performing deep copies of the vector content (in
v4 vectors could not be copied at all).

**`Object`, `Collection<T>` and `Json` become full value types**: they gain
copy construction and copy assignment performing deep copies through the same
mechanism (in v4 both operations shared the underlying handle through reference
counting). Code that relied on copy-construction aliasing for these three types
must now share a single wrapper instance explicitly (by pointer or reference)
instead of copying it.

All value types (`Date`, `Number`, `Timestamp`, `Interval`, `Vector`, `Object`,
`Collection<T>`, `Json`) also gain **move construction and move assignment**:
assigning or constructing from a temporary transfers the handle instead of
deep-copying it — so fixture-style sequences like `json = Json(con);` remain
cheap handle transfers, exactly as in v4.

Deep copies are independent in **content**, with type-dependent wrapper
lifetimes. A copy or clone is never parented to the transient statement or
resultset chain it may have been fetched through. Scalar environment-backed
types (`Date`, `Number`, `Timestamp`, `Interval`, `Vector`) adopt their owning
environment's lifetime and can therefore outlive the connection they were
fetched through, subject to the normal rule that the environment outlives all its
objects. `Object`, `Collection<T>` and `Json` remain connection-scoped because
they depend on connection-owned metadata or use the connection in their
operations; they survive statement teardown but are invalidated when their
owning connection is released. The same connection scope applies to distinct
locator handles allocated by `Lob::Assign()`, `File::Assign()` and
`Reference::Assign()`.

Null-source copies are uniform in v5: copy-constructing or copy-assigning from a null wrapper nulls the target for all value types instead of throwing (this supersedes the v4 throw-on-null-copy behavior of the scalar types).

One edge case is worth knowing: a `Json` document created with `Json(con)`
and never populated is *empty* — it has no content yet. Copying or cloning an
empty document yields a valid empty copy rather than failing; copying an empty
source into a populated destination resets the destination to the empty state
(the same applies to `Vector` — see `OCI_JsonCopy()` and `OCI_VectorCopy()`
for the exact contract, including destinations that do not own their content).

---


## 15. Step 14 — Final API usability refinements

### Passwords are write-only

`Connection::GetPassword()` is removed. Do not read back authentication secrets;
keep them in application-owned secure storage when needed. On an active connection,
change the current user's password with:

```cpp
con.ChangePassword(newPwd);
```

When there is no active connection — including expired-password recovery — use the
environment-level operation:

```cpp
env.ChangePassword(auth, db, newPwd);
```

In the environment-level form, `auth` identifies the user and carries the current
password; it is not updated with the new password.

### C handle `usrdata` is reserved on C++ environments

`Connection::GetUserData()` and `Connection::SetUserData()` are removed. Beyond
the ownership ambiguity of an owning wrapper mutating user-visible state on a
shared handle, the C++ layer reserves the handle `usrdata` mechanism for its
lifetime implementation: the environment handle carries the binding through
which every C++ wrapper resolves its ownership store, and handles must be
treated uniformly since the reservation is an implementation contract, not a
guarantee about which handle types currently use the slot.

Therefore, on handles belonging to an `ocilib::Environment`:

- do not call `OCI_HandleSetUserData()` or rely on `OCI_HandleGetUserData()`;
- do not wrap a C-created environment's handles in C++ wrappers.

Those functions remain available for pure C environments and for higher-level
language bindings that own the whole environment.

### Naming and row-count cleanup

| v4/early-v5 spelling | v5 spelling |
|---|---|
| `Statement::GetSQLCommand()` | `Statement::GetSqlCommand()` |
| `Statement::GetSQLVerb()` | `Statement::GetSqlVerb()` |
| `Resultset::GetCount()` | `Resultset::GetRowCount()` |
| `Environment::GetStats(OCI_UST_BYTES)` | `Environment::GetStats(Environment::StatBytes)` |

`Statement::GetSqlCommand()` now returns the typed SQL command enum rather than a
raw integer-like value. `Statement::GetBatchErrors()` returns `std::vector<Exception>`
by value; consume the vector directly instead of using an output parameter.

### Resultset navigation operators removed

The legacy boolean-fetch operators on `Resultset` (`operator++`, `operator--`,
`operator+=`, `operator-=`) are removed because they hid fetches inside boolean
conversion and were easy to confuse with ordinary iterator arithmetic. Use explicit
navigation:

```cpp
while (rs.Next()) { /* ... */ }
```

or the row view:

```cpp
for (auto&& row : rs.Rows()) { /* ... */ }
```

`RowIterator` retains iterator arithmetic because it is explicitly an iterator type.

### `StringArg` input parameters

Most input string parameters now use the lightweight non-owning `StringArg` type.
It accepts both `const OCI_Char*` and `const String&` without copying:

```cpp
stmt.Execute(OCI_TEXT("select 1 from dual"));   // no temporary String required
stmt.Execute(sql_string);                        // unchanged call site
```

This is source-compatible for normal callers. Strings that are stored by the library
still use ownership-appropriate types internally.

### Defaults

The default statement fetch and prefetch sizes increased from 20 to 100 rows. This
can reduce server round-trips while increasing client-side row-buffer memory.

## 16. Non-breaking details

- **`ocilib::Exception`** still derives from `std::exception` and is thrown on C API
  failures — `try`/`catch` structure is unchanged, but the error accessors were
  reworked (`GetType`/`GetCategory`/`GetCode` — see §7). `what()` continues to
  expose the composed diagnostic; `ToString()` is its `String` form, while
  `GetMessage()` is now the source-only message.
- **Stack-object / RAII model unchanged** — objects are still created on the stack,
  handles freed by the last reference going out of scope.
- **`IsNull()` / default-constructed objects** — same contract.
- **New `Statement` helpers** (pure additions):

  ```cpp
  Resultset rs = stmt.ExecuteAndGetResultset();          // ExecutePrepared() + GetResultset()
  Resultset rs = stmt.ExecuteAndGetResultset(sql);       // Execute(sql) + GetResultset()
  ```
- **Fluent configuration setters** (source-compatible signature change) — public
  `Set*` methods now return their enclosing object reference (`T&`) instead of
  `void`, so related settings can be chained:

  ```cpp
  Statement stmt(con);
  stmt.SetFetchMode(Statement::FetchScrollable)
      .SetFetchSize(1000)
      .SetPrefetchSize(500);

  conn.SetAutoCommit(false)
      .SetStatementCacheSize(64);
  ```

  Existing v4-style calls such as `stmt.SetFetchSize(1000);` continue to compile:
  the returned reference is simply discarded. Only internal/private setter helpers
  keep `void` because they are not part of the public chaining API.
- **Fluent in-place mutators** (same source-compatible signature change) — public
  methods that mutate the object in place now also return `T&` and can be chained:
  `Collection<T>::Append`/`Clear`/`Truncate`, `JsonNode::AppendItem`/`InsertItem`/
  `RemoveItem`/`RemoveField`/`Clear`, `Date::AddDays`/`AddMonths`,
  `Lob<>::Append`/`Truncate`/`Assign`, `File::Assign`, `Reference::Assign`,
  `Message::Reset`, `DirectPath::Reset`, `ShardingKey::AddColumn`/`Reset` and
  `Environment::SetFormat` (which returned `bool` in v4 — failures are reported
  through exceptions like everywhere else):

  ```cpp
  coll.Append(1).Append(2).Truncate(1);

  env.SetFormat(FormatDate, OCI_TEXT("YYYYMMDD"))
     .SetFormat(FormatTimestamp, OCI_TEXT("YYYY-MM-DD HH24:MI:SS"));
  ```

  Lifecycle actions (`Open`, `Close`, `Commit`, `Rollback`, `Execute*`, ...)
  intentionally remain non-fluent.
- **Lob read/write unchanged at the C++ level** — the underlying C calls
  (`OCI_LobRead`/`OCI_LobWrite`/`OCI_LobAppend`) now take char/byte count out-params, but the
  `Lob<>::Read`/`Write`/`Append` method signatures are unchanged.
- **`Collection<T>` accessors unchanged** — the early C `OCI_CollectionGetElement` by-reference variant was removed
  (`OCI_CollectionGetElementByIndex` is the remaining indexed accessor); `Collection<T>::Get/Set/IsElementNull/
  SetElementNull` signatures and semantics are unchanged.
- **Short scalar aliases added** (pure additions) — `ocilib::Int16`, `UInt16`,
  `Int32`, `UInt32`, `Int64`, `UInt64`, `Float`, `Double`, `Size` alias the C
  API types `OCI_Int16` … `OCI_Size`. Both spellings are the same type:
  `rs.Get<ocilib::Int64>` and `rs.Get<OCI_Int64>` are identical.
- **`ocilib::String` / `ocilib::StringView` added** — `ocilib::String` is the new
  canonical name for the string type (`ostring` remains as an alias);
  `StringView` is `std::basic_string_view<OCI_Char>`.
- **`otext` → `OCI_Char`, `OTEXT(x)` → `OCI_TEXT(x)`** — the underlying C character
  type and literal macro were renamed. `ocilib::String` is now
  `std::basic_string<OCI_Char>` (same type as before, new spelling) and string
  literals passed to the API are written `OCI_TEXT("...")`. The old names remain
  available through `include/ocilibc/compat.h` (unless `OCI_NO_COMPAT` is defined),
  so existing code compiles unchanged — but prefer the new names in new code.
  Use the aliases only as a transition aid: once migration is complete, compile
  all configurations with `OCI_NO_COMPAT` so any remaining old C spelling fails
  at compile time.
- **C callback typedefs renamed** — `POCI_ERROR` → `OCI_ErrorHandler`,
  `POCI_NOTIFY` → `OCI_NotifyHandler`, `POCI_NOTIFY_AQ` → `OCI_AQNotifyHandler`,
  `POCI_TAF_HANDLER` → `OCI_TAFHandler`, `POCI_HA_HANDLER` → `OCI_HAHandler`. This
  is invisible to pure C++ consumers unless you reference the C typedefs directly;
  the old names are aliased in `compat.h`.
- **Sparse vector additions** (sparse SQL usage requires Oracle 23ai RU 23.7
  client *and* server; local sparse descriptor conversion requires a 23.7+ client):

  ```cpp
  bool sparse = v.IsSparse();
  v.SetSparse(indices, values, dims);     // std::vector<UInt32> indices (0-based), std::vector<T> values
  v.GetSparse(indices_out, values_out);   // resized to the actual non-zero count
  bool sparseCol = col.IsVectorSparse();  // VECTOR(n, fmt, SPARSE) column
  ```

  Sparse vectors support only `Float32`, `Float64` and `Int8`; `Binary` is not
  supported by Oracle sparse storage. As in the C API, attempting to use it fails
  at runtime through the normal OCILIB error path rather than through a distinct
  C++ exception type. `indices` and `values` are positional pairs and must have
  the same size. Passing different sizes is a usage error; only their common
  prefix is consumed.

  Dense binary vectors use packed bytes: eight dimensions per byte,
  most-significant bit first. `Vector::Set(std::vector<unsigned char>)` and
  `Vector::Get<unsigned char>()` therefore use `dimensions / 8` bytes rather
  than one byte per dimension, and `Get<unsigned char>()` returns exactly the
  packed byte count. Dense `Get<T>()` does not densify sparse vectors; use
  `GetSparse<T>()` for sparse storage.

  `Vector::Float16` is also new — a client-side descriptor format only, not a
  valid column format (and not usable with `SetSparse`).

- **SQL `BOOLEAN` additions** (pure additions, require Oracle 23ai client *and*
  server): `Resultset::Get<bool>(index)` and `Resultset::Get<bool>(name)` now
  fetch SQL `BOOLEAN` columns, and `Statement::Register<bool>(name)` registers
  a `BOOLEAN` `RETURNING` output.
- **String-indexed associative arrays** (pure additions, `INDEX BY VARCHAR2`,
  require Oracle client ≥ 23.6) — `Collection<T>` gains a key API:

  ```cpp
  Collection<int>::KeyType kt = coll.GetKeyType();   // KeyTypeString / KeyTypeNumber / KeyTypeUnknown
  bool ok = coll.KeyExists(key);
  coll.Set(key, value);
  T v = coll.Get(key);
  coll.Delete(key);
  coll.IsElementNull(key); coll.SetElementNull(key);
  ```
- **`Environment::CharsetAnsi` → `Environment::CharsetMbcs`** — the `OCI_CHARSET_ANSI`
  build flag is now `OCI_CHARSET_MBCS` (multibyte: ANSI codepages *or* UTF-8).
  `OCI_CHAR_ANSI` maps to `OCI_CHAR_MBCS` via `compat.h`. Windows binaries are
  `ocilib`/`ocilibw` (wide is Windows-only — `OCI_CHARSET_WIDE` is a compile-time
  error elsewhere) and MSBuild configs are `release-mbcs` / `release-wide`.
- **Internal header layout changed** (`detail/core/*`, `detail/support/*` reorganized,
  some files removed: `Mutex.hpp`, `Thread.hpp`, `ThreadKey.hpp`, `ManagedBuffer.hpp`,
  `Synchronizable.hpp`, `ConcurrentList.hpp`, `ConcurrentMap.hpp`,
  `SynchronizationGuard.hpp`, `HandleStoreResolver.hpp`). Only `#include "ocilib.hpp"`
  — never include `detail/` headers directly.

---

## 17. Migration checklist (agent-friendly order)

```
1. [ ] Create `ocilib::Environment env(flags)` at program start; store it
        where it outlives all OCILIB objects.
2. [ ] Delete Environment::Initialize / Cleanup / Initialized calls.
3. [ ] Change Environment::StaticMethod() → env.Method() for all accessors
        (GetMode, GetImportMode, GetCharset, GetCharMaxSize, version getters,
        EnableWarnings, SetFormat, GetFormat, GetLocaleString, StartDatabase,
        ShutdownDatabase, ChangeUserPassword, SetHAHandler).
4. [ ] GetAllocatedBytes(type) → env.GetStats(Environment::StatBytes); drop AllocatedBytesFlags and use the other Environment::Stat* values for other counters.
5. [ ] Convert every Connection/Pool constructor and Open() call to the
        AuthInfo model (see §5): build an AuthInfo (or use the
        AuthInfo(env, user, pwd) constructor), move a non-default session
        flag into AuthInfo::SetSessionMode(), pass it as first argument.
6. [ ] Add `env` to Number/Date/Interval/Timestamp ctors and to
        Date::SysDate / Timestamp::SysTimestamp calls.
7. [ ] Rebase all index code to 0-based (see §6): coll[i]/node[i] loops
        (i=1;i<=n → i=0;i<n), plus Get/GetItem/GetElem/GetFieldByIndex/
        GetFieldName/GetColumn/GetBind/Seek/SetItem/InsertItem/RemoveItem/
        SetColumn/SetEntry and BindInfo *AtPos calls; lookups now return
        Int32 with -1 = miss (GetColumnIndex/GetBindIndex/GetCurrentRow/
        ex.GetRow()); optionally move row access to rs.Rows()/row.Get.
8. [ ] Audit silent behaviour changes (see §8): ChangeType::Row
        notification handlers, Statement::GetBindIndex on register names.
9. [ ] Exception handling (see §7): GetType() comparisons against
        OracleError/OcilibError → GetCategory(); OracleWarning →
        GetType() == Exception::Warning; GetOracleErrorCode() /
        GetInternalErrorCode() → GetCode(); audit every Exception::GetMessage()
        call and replace it with ToString() wherever the v4 composed diagnostic
        is expected.
10. [ ] env.SetSubscriptionPort(port) before subscriptions; replace default-construct
        + Subscription::Register with the Subscription constructor; remove every
        Subscription::Unregister call and rely on shared RAII teardown; convert
        Dequeue::Subscribe to the static batch form.
11. [ ] Replace ocilib::Mutex/Thread/ThreadKey with <mutex>/<thread>/thread_local.
12. [ ] Remove Environment::SessionXA; use explicit Transaction/OCI_Transaction branches where applicable.
13. [ ] Timestamp::Substract(lsh, rsh, result) → result = Timestamp::Substract(lsh, rsh, type).
14. [ ] Remove Connection::GetUserData/SetUserData calls; usrdata is reserved by the C++ implementation.
15. [ ] Recompile with C++17+; fix remaining errors.
```

---

## 18. Worked example — before / after

```cpp
/* --------------------------- v4 --------------------------- */
#include "ocilib.hpp"
using namespace ocilib;

int main()
{
    Environment::Initialize(Environment::Threaded);

    Connection con("db", "usr", "pwd");
    Statement  st(con);
    Date       d = Date::SysDate();

    /* ... work ... */

    Environment::Cleanup();
    return 0;
}
```

```cpp
/* --------------------------- v5 --------------------------- */
#include "ocilib.hpp"
using namespace ocilib;

int main()
{
    Environment env(Environment::Threaded);   // RAII — freed at scope exit

    Connection con(AuthInfo(env, OCI_TEXT("usr"), OCI_TEXT("pwd")), OCI_TEXT("db"));
    Statement  st(con);                        // unchanged — parented by con
    Date       d = Date::SysDate(env);

    /* ... work ... */

    return 0;   // no explicit cleanup needed
}
```


---

*Last reviewed against `develop-v5.0.0`. Update this file whenever the public API changes before release.*
