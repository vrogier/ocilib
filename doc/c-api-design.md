# OCILIB C API Design

This document presents the architecture and design of the OCILIB C API from the perspective of a developer using the library. It explains the mental model behind the API, the main object relationships, the error and threading contracts, and the key design decisions that shape everyday code.

The final section, **Implementation reference**, summarizes selected implementation choices. That section is informational only: it explains why the implementation looks the way it does, not how application code should be written.

---

## 1. Design intent

The C API is a strongly typed, object-oriented interface to Oracle OCI, expressed in portable ISO C.

Its design goals are:

- **Expose Oracle as objects, not as OCI plumbing.** Applications work with environments, connections, statements, resultsets, columns, values, transactions, pools, queues, JSON documents, and other domain objects.
- **Make ownership explicit.** Every object has a documented lifetime and a documented owner.
- **Keep the API regular.** Once the naming and ownership rules are known, most of the API can be predicted without memorizing special cases.
- **Provide typed access to Oracle data.** SQL values are not reduced to strings or generic byte buffers; dates, numbers, LOBs, objects, collections, JSON, vectors, XML, and other types have dedicated APIs.
- **Support old and new Oracle clients with one source base.** Features are gated by the Oracle client version available at compile time and runtime.
- **Stay ABI- and FFI-friendly.** Public types are opaque handles, fixed-width scalar typedefs, plain structs where appropriate, function pointers, and `#define` constants rather than C enums.
- **Fail explicitly.** Calls report success or failure, and the failing thread can inspect a structured error object.
- **Scale to threaded applications without making objects falsely thread-safe.** The concurrency contract is explicit instead of pretending that all handles can be shared.

The API is therefore not a thin one-to-one transcription of OCI. It is a coherent object model layered above OCI.

---

## 2. The central mental model: object-oriented C

Almost every public object is an opaque handle named `OCI_<Type>`. The following names are examples only, not the complete inventory:

```c
OCI_Environment
OCI_Connection
OCI_Statement
OCI_Resultset
OCI_Column
OCI_Date
OCI_Number
OCI_Lob
OCI_Json
```

The full inventory is much larger — roughly forty opaque handle families covering execution, transactions, pooling, scalar and temporal values, LOBs and files, Oracle objects and collections, AQ, notifications, direct-path loading, sharding, JSON, SODA, and utility objects. The authoritative list is in `include/ocilibc/types.h`.

The concrete layout of these types is private. Application code stores pointers to them and passes those pointers back to API functions.

The receiver object is normally the first argument:

```c
OCI_StatementExecute(stmt, sql);
OCI_ResultsetFetchNext(rs);
OCI_DateAddDays(date, 1);
OCI_ConnectionCommit(con);
```

Factories are the main exception: their first argument is the parent object, because the parent is needed to construct the child:

```c
OCI_Connection *con = OCI_ConnectionCreate(auth, db);
OCI_Statement  *st  = OCI_StatementCreate(con);
OCI_Date       *dt  = OCI_DateCreate(env);
```

This gives the API a consistent object-oriented reading:

| C form | Object-oriented reading |
|---|---|
| `OCI_<Type>Create...(parent, ...)` | construct a `<Type>` under `parent` |
| `OCI_<Type>Free(object)` | destroy `object` |
| `OCI_<Type><Action>(object, ...)` | invoke `<Action>` on `object` |
| `OCI_<Type>Get<Property>(object)` | read a property |
| `OCI_<Type>Set<Property>(object, value)` | mutate a property |

The regularity is intentional. If you know which object owns an operation, you can usually infer the function name.

### Naming rules

Public names follow these conventions:

- types use compact PascalCase words: `OCI_Connection`, `OCI_Resultset`, `OCI_Timestamp`, `OCI_TypeInfo`;
- functions are `OCI_<Type><Action>`;
- acronyms such as `OCI`, `ID`, `TAF`, `HA`, and `DB` remain uppercase;
- `Sql` is written as a word rather than as `SQL` inside mixed-case function names;
- integer words are sized: `Int16`, `UInt32`, `Int64`, `UInt64`, never ambiguous words such as `Short`, `Int`, or `BigInt` in new API names;
- bit-mask and scalar constants use uppercase `OCI_*` names.

Version 5 normalized historical names into this model. Compatibility aliases may exist in `compat.h`, but new code should use the normalized names.

### No public C enums

The C API deliberately does not expose enumerated parameters as C `enum` types. Instead it uses typed scalar typedefs plus constants:

```c
typedef OCI_UInt32 OCI_SessionMode;

#define OCI_SESSION_DEFAULT ...
#define OCI_SESSION_SYSDBA  ...
```

This is a design choice, not an omission. It keeps the ABI independent from compiler-specific enum sizes and signedness, makes the interface easier to consume from non-C languages, and allows bitmask-like values to evolve without enum type friction.

For application code the practical rule is simple: pass the documented constants, not arbitrary integers.

---

## 3. The environment is the root object

`OCI_Environment` is the root of an OCILIB application object tree. It represents one initialized Oracle client environment and owns process-facing Oracle state such as:

- the OCI environment handle;
- the selected threading mode;
- the compile-time and runtime Oracle client versions;
- charset behavior;
- default conversion formats;
- error-handler configuration;
- connection, pool, subscription, and array tracking;
- statistics and diagnostic state.

A program creates it explicitly and destroys it last:

```c
OCI_Environment *env = OCI_EnvironmentCreate(err_handler, NULL, NULL, OCI_ENV_DEFAULT);
/* ... use the environment ... */
OCI_EnvironmentFree(env);
```

The environment is no longer hidden global library state. It is a first-class object. Multiple environments can exist when an application genuinely needs separate Oracle environments, although most applications need only one.

The optional `lib_path` argument selects the Oracle client library in runtime-import builds. In linkage builds it is ignored and the Oracle client is resolved by the normal platform linker/loader rules.

The root rule is strict:

> Everything derived from an environment must be released before that environment is released.

OCILIB tracks selected object families internally and can clean up some leftovers as a safety net, but that cleanup is not universal. Correct application design releases every owned object explicitly and does not rely on the safety net.

### Authentication is separate from connection establishment

Authentication material is represented by `OCI_AuthInfo`, not by a long list of positional connection arguments.

An `OCI_AuthInfo` handle can describe combinations such as:

- user/password credentials;
- external credentials;
- administrative session modes;
- proxy client identity;
- sharding keys;
- token-based authentication and renewal callbacks.

A connection factory consumes that description:

```c
OCI_AuthInfo *auth = OCI_AuthInfoCreate(env);
OCI_AuthInfoSetCredentials(auth, user, password);

OCI_Connection *con = OCI_ConnectionCreate(auth, service);

OCI_AuthInfoFree(auth);
```

This separation has three benefits:

1. the connection API stays stable as Oracle adds authentication mechanisms;
2. invalid authentication combinations can be validated in one place;
3. the same authentication description can be reused for connections, pools, and administrative operations.

Scalar authentication values are copied into the handle. Some advanced references — proxy connections, sharding keys, callback contexts — are retained borrowed references and must obey the documented lifetimes.

---

## 4. Ownership: the most important API contract

OCILIB's object relationships form a tree. The most important part is:

```text
environment
├── authentication info
├── scalar values: date, timestamp, interval, number, vector, ...
├── connection
│   ├── transaction
│   ├── type information
│   ├── objects, collections, JSON values, LOBs, files, references
│   └── statement
│       ├── binds
│       ├── longs
│       └── resultset
│           └── columns
└── pool
    └── pooled connections
```

Actual applications do not need to memorize every node. They need to understand the vocabulary.

### Owned handles

An **owned** handle is created explicitly or returned as owned by a factory. The caller must release it with the matching `OCI_<Type>Free()` before the parent dies.

Examples:

```c
OCI_Date *date = OCI_DateCreate(env);
OCI_DateFree(date);

OCI_Statement *stmt = OCI_StatementCreate(con);
OCI_StatementFree(stmt);
```

### Borrowed handles

A **borrowed** handle belongs to another object. It must not be independently destroyed and remains valid only for the documented owner lifetime.

Typical examples:

- `OCI_Resultset` belongs to its `OCI_Statement`;
- `OCI_Column` belongs to its resultset or describing object;
- `OCI_Bind` belongs to its statement;
- strings returned by getters often belong to the object that produced them.

For example:

```c
OCI_Resultset *rs = OCI_StatementGetResultset(stmt);
/* use rs, but do not call OCI_ResultsetFree(rs) */
```

A pooled connection is the deliberate special case. The session remains logically owned by the pool, but the release operation is still spelled `OCI_ConnectionFree()`:

```c
OCI_Connection *cn = OCI_PoolGetConnection(pool, NULL, NULL);
/* use cn */
OCI_ConnectionFree(cn);   /* returns the session to the pool; does not close it */
```

Calling `OCI_ConnectionFree()` on a pooled connection is therefore not ownership confusion: it is the documented checkout/return operation. It differs from freeing a standalone connection, which really closes that session.

### Retained copies and retained borrowed references

Some input data is copied by OCILIB during a setter call; the caller's memory only has to survive the call. Other input data is intentionally retained by reference. The API documentation labels these cases because they affect object lifetime.

The general reading is:

- **retained copy** — OCILIB now owns an independent copy;
- **retained borrowed reference** — the caller must keep the referenced object alive for the documented duration.

### Why ownership is explicit

OCI resources are not interchangeable memory allocations. They point to server sessions, cursors, descriptors, locators, caches, and sometimes transient row buffers. Correct destruction order matters.

The ownership tree makes that order predictable: release children before parents, and never release objects you merely borrowed.

---

## 5. The execution model

### Connections

An `OCI_Connection` represents one database session. It owns session state, transaction state, statement state, type metadata, connection-dependent values, traces, and server-output configuration.

Connections are normally used in one of three ways:

- standalone connections created through `OCI_ConnectionCreate`;
- pooled connections checked out through `OCI_PoolGetConnection`;
- lightweight/proxy or token-authenticated sessions described by `OCI_AuthInfo`.

A connection is a session boundary. It is not just a transport handle.

### Statements

An `OCI_Statement` represents SQL or PL/SQL work on one connection. The normal lifecycle is:

```text
create statement
prepare SQL, or execute directly
bind input values and register output values
execute
inspect rows affected, resultsets, output binds, batch errors, or implicit resultsets
release resultsets when done
free statement
```

A simple query has the canonical shape:

```c
OCI_Statement *st = OCI_StatementCreate(con);

if (OCI_StatementExecute(st, OCI_TEXT("select empno, ename from emp")))
{
    OCI_Resultset *rs = OCI_StatementGetResultset(st);

    while (rs && OCI_ResultsetFetchNext(rs))
    {
        OCI_Int32 id = OCI_ResultsetGetInt32(rs, 0);
        const OCI_Char *name = OCI_ResultsetGetString(rs, 1);
        /* consume values for the current row */
    }
}

OCI_StatementFree(st);
```

Prepared statements can be executed repeatedly. Binding by name or position is explicit, and array binding supports bulk operations.

Scalar and buffer binds are **by reference**: the statement retains the caller-provided address rather than copying the value at bind time. The bound variable or buffer must remain alive and writable/readable as appropriate until the last execution that uses it. Re-executing a prepared statement reads the variable's current contents, so changing the variable is the intended way to reuse the same bind without binding again.

### Resultsets and rows

A resultset is a cursor owned by a statement. Fetch calls move the cursor. Getters read the current row.

Important consequences:

- row access is positional and temporary;
- values must be consumed before advancing;
- strings and object values can point into memory reused by the next fetch;
- object handles returned by getters are volatile views, not independent retained objects.

Indexes are **0-based** throughout the API.

Scalar C getters return values directly. Object getters return borrowed handles or views whose lifetime is tied to the resultset/collection owner. To retain a copyable object value beyond its row or element scope, copy or clone it while the view is valid; for locator/reference types, use the documented assign operation instead. XMLType, long, and cursor-like values have narrower or no snapshot-retention support and are normally consumed within their row scope.

### Columns and metadata

`OCI_Column` describes resultset or type metadata: SQL type, size, precision, scale, nullability, charset form, type information, JSON schema constraints, vector storage, and related properties.

Column objects are borrowed from their owner. Their descriptive metadata generally remains stable while the owner lives, but the row data accessed through the resultset remains volatile.

### Transactions

Transaction control is connection-scoped:

- commit and rollback;
- auto-commit configuration;
- explicit local or global transaction objects when needed.

`OCI_Transaction` exists for advanced transaction control, including distributed transaction use cases. Simple applications normally use connection-level commit and rollback.

### Pools

An `OCI_Pool` owns a group of reusable sessions or connections. Pool checkout is the preferred way to assign independent sessions to worker threads.

A pooled connection still obeys the connection rules: one thread at a time, released back to the pool after use.

### Synchronous calls, explicit concurrency

Ordinary OCILIB calls are synchronous: they block the calling thread until the Oracle client operation completes. The API does not expose futures, promises, or a hidden asynchronous execution engine.

Concurrency is explicit: use multiple threads, normally with one independent connection domain per thread. Server-initiated notifications and Oracle callbacks can arrive on separate threads, but those are event delivery mechanisms rather than asynchronous versions of ordinary calls. The connection-break facility is the controlled way to interrupt a blocked call from another thread in shared threaded mode.

---

## 6. The error model

The C API does not use exceptions. Functions report failure through their return values:

- boolean functions return `FALSE` on failure;
- object factories return `NULL` on failure;
- scalar getters return a documented neutral value on failure.

The failing thread can then inspect the last error:

```c
if (!OCI_StatementExecute(st, sql))
{
    OCI_Error *err = OCI_GetLastError();

    if (err)
    {
        /* inspect the error */
    }
}
```

`OCI_GetLastError()` returns a borrowed, thread-local error object. Do not free it and do not pass it to another thread.

### One thread, one current diagnostic

Error state is per thread. A failure on thread A cannot overwrite the diagnostic read on thread B.

Every operational public API call — including cleanup and free calls — resets the calling thread's error slot on entry. `OCI_GetLastError()` and the `OCI_ErrorGet*()` accessors are the deliberate inspection exceptions and do not reset it. Therefore the correct pattern is:

1. detect failure from the return value;
2. inspect or copy the error immediately;
3. only then make further operational OCILIB calls.

This is not a sticky global error variable. It is the current diagnostic channel for the calling thread.

### Structured error information

An `OCI_Error` is more than a string. It exposes:

- severity/type: error or warning;
- category: OCILIB library, Oracle OCI, or Oracle JSON domain;
- numeric code in the category's namespace;
- row offset for array DML when applicable;
- the source connection or statement when available;
- the OCILIB location that raised the error;
- the full composed diagnostic;
- the source message alone.

The full diagnostic includes the location and source message. The source message is self-describing:

- Oracle errors carry prefixes such as `ORA-00955:`;
- JSON-domain errors carry their Oracle `JZN` prefix;
- OCILIB library errors carry a uniform five-digit `LIB-00007`-style prefix.

This lets applications use both forms:

- full text for logs and human diagnostics;
- structured fields and source messages for programmatic handling.

### Error handler callback

An environment can have an error handler. It is invoked synchronously on the thread that raises the error.

The callback is a notification mechanism, not a recovery mechanism. It must be fast, must not mutate unrelated library state unpredictably, and must respect the threading rules of any objects it touches.

### Batch errors

Array DML can produce multiple row-specific errors. Those batch errors are exposed through the statement as a sequence of `OCI_Error` objects. They are separate from the single thread-local last-error object.

---

## 7. Strings, charsets, and portable text

All public API strings use the portable type `OCI_Char` and the literal macro `OCI_TEXT()`.

There are two build flavors:

| Flavor | `OCI_Char` | Meaning |
|---|---|---|
| MBCS | `char` | Oracle client multibyte charset; can be ANSI codepage or UTF-8 depending on `NLS_LANG` |
| Wide | `wchar_t` | Windows-only flavor; OCI runs in UTF-16 mode |

The API surface is identical in both flavors. Portable source code routes literals through `OCI_TEXT()` and does not assume `char` or `wchar_t` directly.

The practical modern choice is:

- UTF-8-oriented applications use the MBCS build with an appropriate UTF-8 Oracle client configuration;
- native Windows `wchar_t` applications may use the wide build.

The chosen flavor is a binary property. The application and the OCILIB binary must agree.

---

## 8. Oracle data types as first-class objects

The API is organized around Oracle's data model rather than around a lowest-common-denominator SQL subset.

### Scalar and temporal types

Dedicated objects represent values that cannot be modeled correctly as primitive C types:

- `OCI_Number` — exact Oracle NUMBER arithmetic and conversion;
- `OCI_Date` — Oracle DATE;
- `OCI_Timestamp` — timestamp variants, including time-zone-aware forms;
- `OCI_Interval` — year/month and day/second intervals;
- `OCI_Vector` — Oracle 23ai vector values.

Fixed-width C typedefs (`OCI_Int16`, `OCI_UInt32`, `OCI_Int64`, `OCI_Double`, and so on) are used for ordinary numeric conversion and binding.

### Large and external values

- `OCI_Lob` represents BLOB/CLOB/NCLOB locators;
- `OCI_File` represents BFILE/CFILE locators;
- `OCI_Long` supports LONG and LONG RAW access patterns.

Locator types require care: copying a locator is not copying the server-side content it points to.

### Objects, collections, and references

Oracle object types are represented by:

- `OCI_TypeInfo` — metadata about a table, view, object type, or collection type;
- `OCI_Object` — object instances and attribute access;
- `OCI_Collection` — varrays and nested tables;
- `OCI_Element` and `OCI_Iterator` — element access and traversal;
- `OCI_Reference` — REF values.

These types preserve Oracle object semantics, including nullness, attribute type information, pinning, flushing, and locator/reference behavior.

### JSON and SODA

Oracle JSON support is exposed at two levels:

- `OCI_Json` and `OCI_JsonNode` for JSON documents and DOM-like navigation;
- SODA objects such as `OCI_SodaDatabase`, `OCI_SodaCollection`, `OCI_SodaDocument`, cursors, and options for document-store workflows.

### Copy, clone, and assign are different operations

The API distinguishes three ideas that are often incorrectly called “copy”:

- `Copy` copies value or structured content into an existing destination;
- `Clone` creates a new independent copy in one operation;
- `Assign` duplicates a locator or reference handle while still pointing to the same target.

Examples:

- copying a `OCI_Date` duplicates the date value;
- cloning a `OCI_Json` duplicates the document content;
- assigning a `OCI_Lob` duplicates only the locator, not the LOB bytes on the server.

This vocabulary is deliberate and prevents false assumptions about deep copying.

---

## 9. Feature areas beyond SQL fetching

The object model extends across the major Oracle client feature families:

- schema description and type metadata;
- PL/SQL blocks, output parameters, tables, records, boolean parameters, and implicit resultsets;
- transactions and distributed transactions;
- connection/session pooling and statement caching;
- Advanced Queuing: queues, agents, messages, enqueue/dequeue, asynchronous notification;
- database change notification and high-availability events;
- direct-path loading;
- sharding keys;
- database administration operations such as startup, shutdown, and password changes;
- server output;
- ROWID and RETURNING support;
- JSON, XMLType, vectors, LOBs, objects, collections, and references;
- process-wide structured logging.

The result is a database client API, not merely a query API.

---

## 10. Threading and concurrency design

The threading model is selected once when the environment is created.

### The three tiers

| Tier | Flags | Contract |
|---|---|---|
| Non-threaded | `OCI_ENV_DEFAULT` | single-threaded use only; no synchronization cost |
| Shared threaded | `OCI_ENV_THREADED` | independent objects may be used concurrently |
| Serialized threaded | `OCI_ENV_THREADED \| OCI_ENV_NO_MUTEX` | all use inside the environment is externally serialized by the application |

The shared threaded tier is the normal answer for multithreaded applications.

The serialized tier is advanced. It removes internal synchronization where the application guarantees full serialization itself. It is incompatible with events because Oracle-owned callback threads would violate that guarantee.

Creating an environment with events implies threaded shared behavior even if the threaded flag was not explicitly supplied. Event capability is fixed at environment creation and cannot be enabled later. The effective mode can be read back with `OCI_EnvironmentGetMode()`.

### Oracle client threading implementation

On supported Oracle 21.3+ clients, setting the process environment variable `OCILIB_ENABLE_THREADED_V2` opts into Oracle's lower-overhead threaded-client implementation for shared threaded environments. It does not change the OCILIB concurrency contract. Because current Oracle clients corrupt process state if a V2 environment that owned connections is destroyed and environments are later recreated, the opt-in is appropriate only for applications that create their environment once and do not recreate environments after teardown.

### Connection domains

A **connection domain** is a connection plus everything derived from it or tied to its session:

- statements;
- resultsets;
- transactions;
- connection-dependent LOBs, files, type information, objects, collections, JSON, AQ, and direct-path objects.

The fundamental concurrency rule is:

> One connection domain may be used by only one thread at a time.

Passing a connection domain between threads is allowed if the handoff is externally synchronized. Concurrent use is not.

Independent connections are independent domains. This is why the standard scalable design is:

```text
one threaded environment
+ one shared pool
+ one checked-out connection per worker thread
```

### Environment-created values

Distinct environment-created scalar values — dates, timestamps, intervals, numbers, vectors, and similar objects — are independent and can be manipulated concurrently in shared threaded mode, as long as each individual object is used by one thread at a time.

### The designed cross-thread exception

A long-running call blocked on a connection may be interrupted from another thread through the connection-break facility in shared threaded mode. That is the deliberate exception to the one-domain-one-thread rule.

### Callback threads

Oracle notification, AQ, HA, and token-renewal callbacks may run on Oracle-owned or otherwise arbitrary threads. They are concurrent contexts and must obey the same domain rules. In particular, callback code must not use a connection domain that another thread is using.

---

## 11. Oracle version compatibility

OCILIB separates two versions:

- **compile-time client version** — the Oracle headers/SDKs the library was built against;
- **runtime client version** — the Oracle client library actually loaded and used.

Both can be queried from the environment.

Version-dependent functionality is gated. A feature can be unavailable because:

1. the library was compiled against too old an Oracle SDK;
2. the runtime Oracle client is too old;
3. the server does not support the feature.

Application design should therefore distinguish client version from server version and check both when necessary.

The practical benefit is that one OCILIB binary can drive a broad range of Oracle clients. Features above the runtime client's level are not accidentally invoked.

---

## 12. Utility and diagnostic design

### User data

Most handles support an application-defined user-data pointer. This is a controlled extension point for associating application state with OCILIB objects without modifying the object model.

User data remains application-owned: lifetime and synchronization are the application's responsibility.

### Formats and locale-aware rendering

The environment owns default conversion formats for values such as dates, timestamps, intervals, and numbers. This makes rendering behavior explicit and configurable instead of scattering format decisions through every getter.

### Statistics and warnings

The environment exposes allocation and resource statistics and can enable warning reporting. These are diagnostic features; they are not a substitute for correct ownership.

### Logging

Logging is process-wide below the language APIs. It supports severity levels, categories, thread identifiers, call tracing, memory diagnostics, and raw OCI call tracing. It can be configured through environment variables or programmatically.

Logging is intentionally orthogonal to error handling:

- errors are per-thread control-flow/diagnostic objects;
- logs are a process-wide diagnostic stream.

### Generic utilities

The API includes utility objects such as hash tables and immutable string-list inspection handles where they support library-level workflows. They are not the core database object model, but they follow the same opaque-handle and ownership rules.

---

## 13. What correct C API code looks like

Correct application code tends to have a predictable shape. To keep the structure readable, this example collapses some intermediate creation-error branches; operational code checks every failure-significant call with the same return-value pattern:

```c
const OCI_Char *user     = OCI_TEXT("user");
const OCI_Char *password = OCI_TEXT("password");
const OCI_Char *db       = OCI_TEXT("localhost/XEPDB1");

OCI_Environment *env = OCI_EnvironmentCreate(NULL, NULL, NULL, OCI_ENV_THREADED);
if (!env)
{
    return EXIT_FAILURE;   /* startup failed; do not continue without an environment */
}

OCI_AuthInfo *auth = OCI_AuthInfoCreate(env);
OCI_AuthInfoSetCredentials(auth, user, password);

OCI_Connection *con = OCI_ConnectionCreate(auth, db);
OCI_Statement *st = OCI_StatementCreate(con);

if (OCI_StatementExecute(st, OCI_TEXT("select empno, ename from emp")))
{
    OCI_Resultset *rs = OCI_StatementGetResultset(st);

    while (rs && OCI_ResultsetFetchNext(rs))
    {
        /* consume values before the next fetch */
    }
}
else
{
    OCI_Error *err = OCI_GetLastError();
    /* inspect err immediately */
}

OCI_StatementFree(st);
OCI_ConnectionFree(con);
OCI_AuthInfoFree(auth);
OCI_EnvironmentFree(env);
```

The design rules visible in this example are the core of the API:

- explicit root environment;
- explicit ownership;
- predictable receiver-first functions;
- return-value error detection;
- immediate inspection of the thread-local diagnostic;
- child-to-root cleanup.

---

## 14. Implementation reference

This section describes key implementation facts for reference. These are not application-level rules.

### A. Layered source organization

The C implementation is split into per-feature modules under `src/`:

```text
connection.c / statement.c / resultset.c / bind.c
date.c / timestamp.c / interval.c / number.c / vector.c
object.c / collection.c / element.c / iterator.c / reference.c
lob.c / file.c / long.c / json.c / jsonnode.c / xmltype.c
pool.c / transaction.c / subscription.c / event.c
agent.c / queue.c / enqueue.c / dequeue.c / message.c
directpath.c / typeinfo.c / column.c / database.c
authinfo.c / shardingkey.c / error.c / errorpool.c / environment.c
...
```

The public surface is concentrated in:

- `include/ocilibc/api.h` — public declarations and documentation;
- `include/ocilibc/types.h` — public opaque and scalar types;
- `include/ocilibc/defines.h` — public constants;
- `src/ocilib.c` — exported proxy functions.

### B. The public API is a proxy layer

Exported functions in `src/ocilib.c` do not implement business logic. They are trampolines that forward to internal functions named `Ocilib<Type><Action>` through macros such as `CALL_IMPL`:

```text
OCI_<Type><Action>(...)
    -> reset per-thread error state
    -> trace entry when tracing is enabled
    -> call Ocilib<Type><Action>(...)
```

Consequences:

- there is exactly one public API entry point per operation;
- error-reset and tracing behavior are uniform for operational APIs, while the error-inspection accessors deliberately bypass error-slot reset;
- implementation logic lives in feature modules;
- layering can be mechanically checked;
- internal refactors do not disturb the exported surface.

### C. Macro-based control-flow factorization

Internal C functions use a strict macro framework built around:

- `ENTER_FUNC` — establish the call context, default return value, and tracing;
- `CHECK`, `CHECK_PTR`, `CHECK_NULL`, `CHECK_FEATURE`, and related checks — validate and branch to the exit path on failure;
- `SET_RETVAL`, `SET_SUCCESS` — assign the single logical result;
- `EXIT_FUNC` or `CLEANUP_AND_EXIT_FUNC` — perform common exit tracing/cleanup and return once.

The defining rule is:

> API implementation functions using the `ENTER_FUNC` framework have exactly one physical `return` statement, reached through the common exit path.

This is not stylistic austerity. It guarantees that error resolution, logging, lease release, cleanup ordering, and return-value tracing all happen consistently. Small leaf helpers outside the object-call framework are the narrow exception to this structure; they do not carry the full call-context machinery.

### D. Call context and error resolution

At entry, each implementation builds an `OCI_Context` containing the current environment, object, error handle, and threading context.

Error-handle selection follows the concurrency domains. Connection-domain calls use the connection's embedded Oracle error handle in every mode because the domain is already one-thread-at-a-time. Environment-scoped objects use the environment's embedded handle in non-shared tiers. In shared threaded mode, environment-scoped and intrinsically concurrent operations instead lease a private Oracle error handle from a per-environment error pool for the duration of the call and return it during the common exit path.

If lease acquisition fails, the implementation degrades to a null Oracle error handle rather than falling back to a racy shared handle.

The error pool is deliberately below the normal entry machinery. It uses low-level allocation and a small leaf mutex so that error infrastructure does not recursively depend on the machinery it supports.

### E. Internal ownership tracking

Every internal object begins with a common handle header containing:

- the owning environment;
- the native OCI handle/descriptor pointer;
- user data;
- handle type identity.

Data-type objects additionally carry a state such as allocated, fetched clean, fetched dirty, array-backed, or invalidated. This state is how the implementation distinguishes owned descriptors from memory embedded in fetched rows or arrays, and why freeing a borrowed object can safely become a no-op rather than freeing memory owned by its parent.

Selected parent objects also maintain internal lists of lifetime-managed children. For example, the environment tracks connections, pools, subscriptions, and arrays, while a connection tracks statements, transactions, and type-information objects. Those lists provide tracked cascade cleanup and a safety net for the documented families. They are not a universal garbage collector: standalone datatype objects still require explicit release even if the application exits through the environment cleanup path.

### F. Memory accounting and environment locking

The memory layer tracks library allocations and Oracle handle/descriptor/object counts per environment. In threaded shared mode, those accounting updates are protected by the environment mutex.

Allocation size arithmetic is overflow-checked. The accounting exists for diagnostics and safety, not as a substitute for correct application ownership.

### G. Runtime Oracle symbol loading

With runtime import enabled, OCILIB dynamically loads the Oracle client library and fills a per-environment dispatch table with OCI function pointers.

After determining the runtime Oracle version, symbols belonging to newer Oracle versions are cleared. Calls into version-gated features can therefore fail predictably instead of jumping through missing or unsupported entry points.

The same dispatch-table architecture also supports linkage mode: function pointers are simply assigned directly rather than resolved dynamically.

### H. Feature gates

Oracle-version-dependent implementation paths are guarded twice:

- compile-time `#if OCI_VERSION_COMPILE >= ...` guards decide whether code can exist;
- runtime `CHECK_FEATURE`-style guards decide whether the loaded client supports it.

Examples include timestamps, extended PL/SQL types, SODA, JSON, vectors, sparse vectors, scrollable cursors, token authentication, and large LOB interfaces.

### I. Heavy implementation reuse through macros

Repeated API families are generated or factored through macros. Examples include:

- scalar property getters/setters;
- clone implementations for value types;
- JSON node typed accessors;
- validation and version checks;
- type-aware return-value trace logging.

The macro layer is intentionally dense. It keeps hundreds of small public functions behaviorally identical in argument checking, error reporting, cleanup, and tracing.

The cost is reduced local readability; the benefit is consistency and auditability across a very large API surface.

### J. Error storage

`OCI_Error` stores both the composed diagnostic and the source message, plus structured metadata and source-object pointers. Library-generated errors receive the uniform `LIB-000xx:` prefix centrally, rather than relying on every raise site to format it manually.

Error text buffers grow as needed and are bounded to avoid pathological size arithmetic.

### K. Logging below the public APIs

The logging implementation is process-wide and reference-counted across live environments. It is deliberately independent of the normal error-entry machinery in sensitive paths, because logging the configuration or failure of logging through the logging system would recurse.

---

## 15. Key takeaways

For users of the C API, the design reduces to a small number of durable ideas:

1. The API is object-oriented C: opaque `OCI_<Type>` handles, receiver-first functions, predictable naming.
2. `OCI_Environment` is the explicit root and must outlive everything under it.
3. Ownership vocabulary is part of the API contract: owned, borrowed, retained copy, retained borrowed reference.
4. Statements own resultsets; rows are transient cursor positions, not stable snapshots.
5. Errors are returned synchronously, stored per thread, structured, and reset when a new public call begins.
6. Oracle scalar, temporal, object, LOB, JSON, vector, and XML values are first-class API citizens.
7. Copy, clone, and assign mean different things.
8. Threading is an explicit environment-tier choice; connection domains remain one-thread-at-a-time.
9. Version gating lets one library architecture span old and modern Oracle clients.
10. The implementation uses a proxy layer, a strict single-return macro framework, internal ownership state, error-handle pooling, and runtime Oracle symbol gating to keep the large API consistent.

---

## Further reading

Primary sources in this repository:

- `include/ocilibc/api.h` — authoritative public contract and ownership annotations;
- `include/ocilibc/types.h` and `include/ocilibc/defines.h` — public types and constants;
- `doc/tutorials/pages/010-architecture.md` — architecture and ownership tutorial;
- `doc/tutorials/pages/045-charsets.md` — charset flavors;
- `doc/tutorials/pages/080-error-handling.md` — error model in practice;
- `doc/tutorials/pages/430-multithreading.md` — concurrency contract;
- `doc/tutorials/pages/900-appendix-api-map.md` — C/C++ API mapping;
- `doc/tutorials/pages/910-appendix-type-map.md` — SQL/C/C++ type mapping;
- `doc/cpp-api-design.md` — the C++ API design built above this object model;
- `.agents/skills/ocilib/SKILL.md` — maintainer architecture and implementation rules.
