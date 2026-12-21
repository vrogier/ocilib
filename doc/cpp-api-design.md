# OCILIB C++ API Design

This document presents the architecture and design of the OCILIB C++ API from the perspective of a developer using the library. It explains the object model, lifetime rules, exception model, type system, concurrency contract, and the design decisions that shape idiomatic application code.

The final section, **Implementation reference**, summarizes selected implementation choices — especially the C-handle tracking machinery. That section is informational only: it explains why the implementation looks the way it does, not how application code should be written.

---

## 1. Design intent

The C++ API is an idiomatic C++ interface to the same Oracle object model exposed by the OCILIB C API.

Its design goals are:

- **Remove manual lifetime bookkeeping.** Objects are stack values; destruction releases database resources automatically.
- **Use exceptions rather than return-code checking.** Failures become `ocilib::Exception` objects with structured Oracle/OCILIB diagnostics.
- **Preserve the C API's object model.** The C++ API does not invent a different database model; it makes the existing environment/connection/statement/resultset/value model safer and more ergonomic.
- **Use C++ type safety.** Fixed-width scalar types, typed enums and flags, templated getters and binds, `std::optional`, `std::vector`, iterators, and string types replace repetitive C call selection.
- **Make sharing explicit and safe.** Copying a resource wrapper does not accidentally duplicate a database session or cursor, and the underlying handle cannot be freed twice.
- **Respect Oracle ownership semantics.** Borrowed C handles remain borrowed in C++; volatile row values remain volatile unless cloned or copied correctly.
- **Remain lightweight at the boundary.** The C++ layer is header-only and delegates Oracle work to the C API rather than reimplementing OCI access.

The result is not merely a namespace around C functions. It is a lifetime-aware object system built around RAII, shared ownership, exceptions, and typed data access.

---

## 2. Architecture at a glance

The layering is:

```text
application C++ code
        |
        v
ocilib C++ API                header-only, inline wrappers
        |
        v
ocilib C API                  compiled library
        |
        v
Oracle OCI client
        |
        v
Oracle database / local Oracle client capabilities
```

Applications include one umbrella header:

```cpp
#include "ocilib.hpp"
```

The supported language baseline is C++17; the header enforces it at compile time.

“Header-only” means that the C++ wrapper itself has no separately compiled `.cpp` library. It does **not** mean dependency-free: the resulting application still links to or loads the OCILIB C library and, through it, the Oracle client.

The C++ layer is implemented over the C API internally, but application-level mixing of the two surfaces is unsupported. In particular, code must not transfer ownership back and forth between raw `OCI_*` handles and C++ wrappers. The supported application model is to choose the C++ API as the application surface and let it manage the C objects underneath.

---

## 3. The user-facing object model

### Constructors mirror C factories

C factory calls become C++ constructors. The parent object remains the first constructor argument:

| C shape | C++ shape |
|---|---|
| `OCI_ConnectionCreate(auth, db)` | `Connection con(auth, db)` |
| `OCI_StatementCreate(con)` | `Statement st(con)` |
| `OCI_DateCreate(env)` | `Date dt(env)` |
| `OCI_PoolCreate(auth, db, ...)` | `Pool pool(auth, db, ...)` |

A minimal program therefore reads naturally in construction order:

```cpp
ocilib::Environment env;
ocilib::AuthInfo auth(env, user, password);
ocilib::Connection con(auth, service);
ocilib::Statement st(con);
```

Leaving scope destroys the objects in reverse order. No explicit `Free` calls exist in user code.

### The environment remains the root

`ocilib::Environment` wraps `OCI_Environment` and is the root of the C++ object tree. It must outlive everything created from it.

Most applications create one environment near the start of the program and keep it alive until all connections, statements, values, and pools are gone.

Unlike ordinary resource wrappers, `Environment` is deliberately non-copyable and non-movable. Treat it as the unique root object for its object tree rather than as a shareable handle.

The environment also carries the threading mode, charset mode, Oracle version information, default formats, statistics, and database-administration entry points.

Its constructor accepts an optional Oracle library path. That path is meaningful for runtime-import builds of the C library and is ignored in linkage builds.

### Null objects

Most wrapper classes can be default-constructed. A default-constructed wrapper holds no underlying handle (`Environment` is the deliberate exception: its constructor creates the root environment):

```cpp
ocilib::Statement st;      // null
st.IsNull();               // true
```

Using most operations on a null object throws an exception. A null wrapper can later receive a value through assignment or a factory-like method.

Nullness is therefore part of the object model: it represents “no underlying Oracle object”.

### Borrowed objects remain borrowed

The C++ API preserves the C ownership tree. Objects obtained from another object do not become independent owners merely because they are wrapped in a C++ class.

Examples include:

- resultsets obtained from statements;
- columns obtained from resultsets or type descriptions;
- binds owned by statements;
- type information owned by describe/type objects;
- event and callback objects valid only for their documented callback lifetime;
- object values backed by the current row or collection element.

The wrapper makes these objects convenient and safer, but it cannot change their underlying Oracle lifetime.

---

## 4. Copying is type-dependent by design

One of the most important C++ design rules is that copying a wrapper does not mean the same thing for every family.

The following table describes the principal families. The type lists are representative, not a complete inventory of every class in the API:

| Family | Representative types | Copy construction / copy assignment |
|---|---|---|
| **Value/content types** | `AuthInfo`, `Date`, `Timestamp`, `Interval`, `Number`, `Vector`, `Object`, `Collection<T>`, `Json` | creates an independent copy of the value or content |
| **Resource handles** | `Connection`, `Pool`, `Statement`, `Resultset`, `Transaction`, `Column`, `TypeInfo`, AQ objects, SODA objects | shares ownership of the same underlying handle |
| **Locator/reference types** | `Blob`, `Clob`, `NClob`, `File`, `Reference` | shares the same locator/reference handle |

Examples:

```cpp
Date d2 = d1;          // independent date value
Json j2 = j1;          // independent JSON document content

Connection c2 = c1;    // same database session, not a new session
Statement s2 = s1;     // same statement handle

Blob b2 = b1;          // same LOB locator handle
```

The exact copy capability is class-specific. If a copy operation is not meaningful for a type, the API does not promise it; the class contract and compile-time interface are authoritative. `Environment` is the principal deliberate exception to the shareable-resource pattern: it is non-copyable because it is the unique root.

“Independent content” has two Oracle-specific caveats for object-relational values. Copying an `Object` or `Collection<T>` copies its structured content, but internal LOB attributes can initially share locator/content semantics until flushing, and REF attributes still identify the same target object. Copying structured content does not duplicate the server-side targets reachable through locators or references.

### Why resource copies share

Copying a `Connection` must not silently open another database session. Copying a `Statement` must not silently duplicate a cursor. Those would be expensive, surprising, and semantically wrong operations.

Instead, resource wrappers behave like shared references to one underlying resource. The resource is released when the last owning share disappears, unless it was explicitly closed or invalidated earlier.

This makes it safe to pass resource wrappers by value to functions when sharing is intended.

### Clone, copy, and assign

For value/content types, `Clone()` explicitly creates an independent copy:

```cpp
Number stable = fetched.Clone();
```

For locator types, cloning would falsely imply that server-side content was duplicated. These types instead provide `Assign()`, which creates or uses a distinct locator referring to the same target:

```cpp
Blob b2(connection);
b2.Assign(b1);   // distinct locator, same underlying LOB content
```

Neither operation duplicates the LOB bytes on the server.

The distinction mirrors the C API vocabulary:

- `Copy` — copy content into an existing object;
- `Clone` — create an independent copy;
- `Assign` — duplicate a locator/reference handle without duplicating its target.

---

## 5. Automatic lifetime management

### RAII is the default

Every wrapper contains or references the information needed to release its underlying C handle correctly. In ordinary code, lifetime management is invisible:

```cpp
{
    ocilib::Environment env;
    ocilib::AuthInfo auth(env, user, password);
    ocilib::Connection con(auth, service);
    ocilib::Statement st(con);
}
// st, con, auth and env are released in reverse construction order
```

This is the central ergonomic improvement over the C API: the ownership tree still exists, but the bookkeeping is automatic.

### Shared ownership of resource handles

Resource wrappers can share one underlying Oracle handle. Copies are shares of the same resource:

```cpp
Connection con(auth, db);
Connection same = con;
```

The underlying connection is not duplicated and is not released until the last share is gone.

This model is intentionally similar in spirit to `std::shared_ptr`, although the public API exposes wrapper classes rather than raw pointers.

### Parent/child lifetime cascade

The C++ object graph still mirrors the C ownership tree:

```text
Environment
├── AuthInfo and environment-created scalar values
├── Connection
│   ├── Transaction
│   ├── connection-dependent values and metadata
│   └── Statement
│       ├── BindInfo / binds
│       └── Resultset
│           └── Column and volatile row values
└── Pool
    └── pooled connections
```

Final release or explicit close of a parent invalidates or releases children in dependency order. The environment is still the root and must outlive all use.

The cascade is a safety mechanism, not a license for careless ordering. Correct design remains leaf-to-root natural scope destruction.

### Explicit close

Some resources have explicit lifecycle operations. In particular:

- closing a `Connection` invalidates the shared underlying connection immediately;
- closing a pooled connection returns it to the pool;
- closing a `Pool` closes the pool resource and cascades to related objects.

Because resource copies share one underlying handle, closing through one wrapper affects all wrappers sharing that resource.

`Lob::Close()` and `File::Close()` are different: they are Oracle object-state operations on an opened LOB or server file, not destruction of the wrapper or locator.

---

## 6. Volatile row and element views

The most important lifetime subtlety is fetched object data.

Scalar getters generally return independent values:

```cpp
int id = row.Get<int>(0);
Double salary = row.Get<Double>(2);
String name = row.Get<String>(1);   // owning copy
```

`StringView` is the deliberate exception: it is a non-owning view of row memory and follows the same volatility rules as object views.

Object getters are different. Values of types such as `Number`, `Date`, `Timestamp`, `Interval`, `Object`, `Collection<T>`, `Vector`, `Json`, LOBs, files, and references are backed by memory owned and reused by the resultset or collection.

This means:

```cpp
Number n = rs.Get<Number>(0);   // n is a live view, not a stable snapshot
```

The view can become invalid or silently refer to different data after:

- fetching another row;
- reading the same column again;
- accessing another collection element;
- releasing the owning resultset or collection.

The stable rule is:

> Consume volatile views immediately, or clone/assign them into an owned object while they are still valid.

Examples:

```cpp
Number n = rs.Get<Number>(0).Clone();   // stable independent number
Date   d = rs.Get<Date>(1).Clone();     // stable independent date
```

For LOB/file/reference types, which do not have `Clone()`, use `Assign()` when a distinct owned locator is required. The target content is still not duplicated.

`XmlType`, long values, and cursor columns have no snapshot-copy support: consume them within their row scope. Objects derived from a volatile view are volatile as well; for example, clone a fetched JSON document before retaining nodes navigated from it.

---

## 7. Statements, rows, columns, and typed access

### Statements

`ocilib::Statement` is the execution object for SQL and PL/SQL. It supports direct execution, prepare/execute separation, repeated execution, binding, output registration, array binding, describe metadata, returning clauses, batch errors, implicit resultsets, and fetch tuning.

A typical query is:

```cpp
Statement st(con);
st.Execute("select empno, ename, sal from emp");

auto rs = st.GetResultset();

for (auto row : rs.Rows())
{
    int id = row.Get<int>(0);
    String name = row.Get<String>(1);
    auto salary = row.GetOptional<Double>(2);
}
```

Indexes are 0-based, as in the C API.

### Typed getters

`Get<T>()` selects the appropriate underlying getter from the requested C++ type. Representative mappings include:

| Requested type | Typical Oracle data |
|---|---|
| `Int16`, `Int32`, `Int64`, unsigned variants, `Float`, `Double` | numeric SQL values |
| `bool` | SQL/PLSQL boolean values where supported |
| `Number` | exact Oracle NUMBER |
| `String` or `StringView` | character data |
| `Raw` | RAW binary data |
| `Date`, `Timestamp`, `Interval` | temporal values |
| `Clob`, `NClob`, `Blob` | LOB locators |
| `File` | BFILE/CFILE locator |
| `Object`, `Collection<T>`, `Reference` | Oracle object-relational values |
| `Json`, `XmlType`, `Vector` | JSON, XMLType, vector values |
| `Statement` | cursor/REF CURSOR column |

This table is illustrative, not a substitute for the complete SQL/type mapping in the API documentation and tutorials.

### Null handling

`GetOptional<T>()` combines null detection and typed access:

```cpp
if (auto commission = row.GetOptional<Double>(4))
{
    // use *commission
}
```

This is the idiomatic C++17 way to handle nullable columns.

### Rows and column views

`Resultset::Rows()` exposes rows as a cursor-oriented view. The iterator is not an independent materialized snapshot: advancing it advances the underlying resultset. A `Row` is a transient proxy for the current row.

`Rows().As<T...>()` can project row columns into typed tuples, using `std::optional` elements for nullable columns.

`Resultset::Columns()` exposes column descriptors through a read-only view with index and name access. Column metadata is stable for the owner lifetime, but row data remains transient.

### Binding

`Statement::Bind()` uses C++ types to resolve the matching bind operation. Scalar values, strings, raws, object wrappers, vectors of values for array binding, object/collection types, cursors, and output registration are represented through a consistent interface.

Binding is by reference even though the C++ spelling hides the explicit address-of operator. A bound variable, string buffer, or array container must remain alive until the last execution that uses it; the statement does not snapshot scalar input values at bind time. Re-executing the prepared statement reads the variable's current contents, so updating the variable is the intended way to reuse the same bind.

`BindInfo` exposes bind direction and metadata. Array binding uses standard containers rather than raw pointer arithmetic, but the container storage must likewise remain stable for the required execution lifetime.

---

## 8. The type system

### Portable strings

The C++ string type is:

```cpp
ocilib::String
```

It is `std::string` in MBCS builds and `std::wstring` in Windows wide builds, matching `OCI_Char` in the underlying C API.

Related types are:

- `ostring` — compatibility alias for `String`;
- `StringView` — non-owning `std::basic_string_view<OCI_Char>`;
- `StringArg` — non-owning input argument type accepting literals, `String`, and `const OCI_Char*` without forcing allocation.

The charset flavor is selected by the underlying OCILIB binary/build, not per object.

### Scalar aliases and raw data

The API exposes fixed-width aliases matching the C types:

```cpp
Int16, UInt16, Int32, UInt32, Int64, UInt64, Float, Double, Size
```

`Raw` is the C++ representation of SQL RAW data and is based on a standard byte vector.

### Typed enums and flags

C constants are represented through lightweight `core::Enum<T>` and `core::Flags<T>` wrappers. They provide stronger grouping and discoverability while retaining predictable conversion to the underlying values.

Examples include environment modes, session modes, fetch modes, object types, collection types, pool types, timestamp and interval subtypes, and notification flags.

Many enum values are nested in the class that owns the concept, such as `Environment::Threaded`, `Pool::ConnectionPool`, or statement- and subscription-specific values. Names shown here are examples, not the complete enum inventory.

### Standard-library integration

The API deliberately uses ordinary C++17 facilities rather than parallel container and utility types:

- `std::vector` for array binding and byte data;
- `std::optional` for nullable values;
- iterators and range-based loops where cursor semantics allow them;
- `std::function` for callbacks;
- `std::tuple` for typed row projection;
- `std::string_view`-like text access through `StringView`.

---

## 9. Fluent configuration and mutators

Configuration methods are designed for chaining. Public `Set*` methods return the enclosing object reference:

```cpp
AuthInfo auth(env);
auth.SetCredentials(user, password)
    .SetSessionMode(sessionMode);
```

The rule is broader than the `Set*` name: in-place mutators generally chain as well. Examples include collection mutation, JSON node mutation, date arithmetic, LOB truncation/append operations, and sharding-key composition.

Lifecycle and execution verbs intentionally do not chain merely for style. Operations such as `Open`, `Close`, `Commit`, `Rollback`, and `Execute` are actions, not configuration mutation.

This creates a readable distinction:

- chained calls configure or mutate the object;
- action verbs perform an operation with external effects.

---

## 10. The exception model

### Errors become exceptions

The C API reports failure through return values. The C++ API converts those failures into `ocilib::Exception` automatically.

Application code therefore does not write a check after every operation:

```cpp
try
{
    Statement st(con);
    st.Prepare("insert into emp(empno, ename) values(:1, :2)");
    st.Bind(":1", id,   BindInfo::In);
    st.Bind(":2", name, static_cast<UInt32>(name.size()), BindInfo::In);
    st.ExecutePrepared();
    con.Commit();
}
catch (const ocilib::Exception& ex)
{
    // inspect ex
}
```

`ocilib::Exception` derives from `std::exception`.

### Exception content

An exception captures structured information at the throw point:

- error or warning type;
- category: Oracle OCI, OCILIB library, or Oracle JSON domain;
- numeric code in the category namespace;
- row offset where applicable;
- source-only message;
- full composed diagnostic including the raising location;
- source statement/connection when they can still be resolved safely.

The text accessors are deliberately distinct:

- `GetMessage()` — the originating subsystem's source message, such as `ORA-00942: ...` or `LIB-00007: ...`;
- `ToString()` — the full composed diagnostic including location;
- `what()` — the standard narrow-character rendering of the full diagnostic.

### Capture at construction is essential

The underlying C last-error object is thread-local and reset when another operational OCILIB call begins. During C++ stack unwinding, destructors often make further OCILIB calls — including cleanup and free calls. If an exception merely pointed to the thread-local error object, its content could be erased before the enclosing `catch` block ran.

The C++ exception therefore copies its scalar and text information when it is created. Those fields remain valid even after unwinding.

### Source objects are lifetime-aware

`Exception::GetStatement()` and `Exception::GetConnection()` may return the source objects when they still exist. They can also return null objects.

This is not a flaw in inspection code; it is a consequence of RAII. Objects declared inside the `try` block are destroyed during unwinding before the outer `catch` executes. Declare objects outside the `try`, or catch inside their scope, when source-object access is needed.

The scalar and text fields of the exception never depend on those source objects.

### Batch errors

For array DML, `Statement::GetBatchErrors()` returns a vector of exception objects, one for each recorded row-specific batch error. This preserves the structured nature of batch diagnostics instead of flattening them into one string.

### Destructors do not throw

RAII destruction is non-throwing. Cleanup failures cannot propagate through destructors; destructor paths suppress exceptions. Normal operation failures are still reported at the operation that caused them.

---

## 11. Callbacks and asynchronous-looking features

The API itself is synchronous: ordinary database calls block until they complete. There are no futures or promise-based execution objects.

Oracle callbacks are integrated idiomatically through `std::function` types. Examples include:

- high-availability event handlers;
- TAF handlers;
- database change notification handlers;
- AQ notification handlers;
- token renewal callbacks;
- structured logging handlers.

These callbacks still execute under the C threading rules. They may be invoked on Oracle-owned threads or on arbitrary acquisition/notification threads, never on a thread chosen by the application.

Objects passed to callbacks may be transient and valid only for the callback lifetime. The callback must respect connection-domain concurrency rules.

A blocked call can be interrupted using the connection break facility in shared threaded mode. This is an interruption mechanism, not general asynchronous execution.

---

## 12. Threading and object sharing

The C++ API inherits the C API concurrency contract.

### Environment tiers

`Environment` flags mirror the C tiers:

| Tier or modifier | C++ flags | Contract |
|---|---|---|
| Non-threaded | `Environment::Default` | single-threaded use |
| Shared threaded | `Environment::Threaded` | independent objects may be used concurrently |
| Serialized threaded | `Environment::Threaded \| Environment::NoMutex` | advanced externally serialized use |
| Event capability | `Environment::Events` | enables event support; implies shared threaded behavior even when `Threaded` is not explicitly supplied |

The shared threaded environment remains the standard multithreaded choice. Environment construction and destruction themselves are not thread-safe and must be externally serialized. Event capability is a construction-time decision: it cannot be enabled later on the same environment. If notifications may be needed, create the environment with `Events` or use a separate events-capable environment.

### Oracle client threading implementation

On supported Oracle 21.3+ clients, setting the process environment variable `OCILIB_ENABLE_THREADED_V2` opts into Oracle's lower-overhead threaded-client implementation for shared threaded environments. It does not change the C++ concurrency contract. Because current Oracle clients corrupt process state if a V2 environment that owned connections is destroyed and environments are later recreated, the opt-in is appropriate only for applications that create their environment once and do not recreate environments after teardown.

### Connection domains

One connection domain is still one-thread-at-a-time. Copying a `Connection` does not create a parallel session; it creates another wrapper to the same session and therefore does not make concurrent use valid.

The canonical scalable design remains:

```cpp
Environment env(Environment::Threaded);
Pool pool(auth, db, Pool::ConnectionPool, minSize, maxSize);

// each worker thread:
auto con = pool.GetConnection();
Statement st(con);
// work on this thread's own connection domain;
// when con leaves scope, its underlying session is returned to the pool
```

Exact pool sizing and type depend on the use case, but the architectural shape is stable: share the pool, not a session.

### What the lifetime machinery does and does not synchronize

The C++ lifetime machinery is thread-aware in shared threaded mode. Distinct wrapper objects that share a resource can participate in ownership bookkeeping concurrently within the documented ownership rules.

That does **not** make member operations on the same underlying object concurrent-safe. A shared connection, statement, resultset, or mutable value is still one logical object and follows the one-thread-at-a-time rule.

### Environment-created values

Distinct environment-created scalar values can be used concurrently in shared threaded mode, provided each individual object is not itself shared concurrently. Copies and clones of value types receive canonical environment or connection lifetimes rather than remaining attached to transient row memory.

---

## 13. Oracle version and feature compatibility

The C++ API inherits the compile-time/runtime feature model of the C API.

Applications can query:

- the Oracle client compile version;
- the Oracle client runtime version;
- the server/negotiated version through connections.

Version-dependent types and methods are therefore present in the C++ API but may throw if the runtime client or server does not support the feature.

This applies especially to newer features such as:

- JSON native values and validation;
- vectors and sparse vectors;
- SQL BOOLEAN columns;
- token authentication;
- sharding;
- SODA capabilities;
- implicit resultsets;
- newer notification and extended datatype behavior.

The API design favors compile-time availability plus runtime feature checks over maintaining separate C++ API variants per Oracle release.

---

## 14. API surface organization

The public classes correspond closely to C handle families. The following list is representative, not exhaustive:

| Area | Principal C++ types |
|---|---|
| Root and diagnostics | `Environment`, `Exception`, `Log` |
| Authentication and connections | `AuthInfo`, `Connection`, `Pool`, `ShardingKey` |
| SQL execution | `Statement`, `Resultset`, `Row`, `Column`, `BindInfo` |
| Transactions | `Transaction` |
| Scalar/temporal values | `Number`, `Date`, `Timestamp`, `Interval`, `Vector` |
| Large/external values | `Clob`, `NClob`, `Blob`, `File`, `Clong`, `Blong` |
| Object-relational model | `TypeInfo`, `Object`, `Collection<T>`, `CollectionElement`, `CollectionIterator`, `Reference` |
| XML/JSON | `XmlType`, `Json`, `JsonNode`, JSON iterators |
| AQ | `Queue`, `QueueTable`, `Agent`, `Message`, `Enqueue`, `Dequeue` |
| Notifications/events | `Subscription`, `Event` |
| Bulk loading | `DirectPath` |
| SODA | `SodaDatabase`, `SodaCollection`, `SodaDocument`, `SodaOptions`, collection/document cursors |
| Administration helpers | methods on `Environment`, plus stateless queue/queue-table facades |

Some C facilities intentionally have no direct C++ object counterpart when the STL or an existing C++ class is the better expression. For example, applications use standard containers rather than a C-style hash-table wrapper, and database administration is exposed through `Environment` methods rather than a separate database object.

---

## 15. What correct C++ API code looks like

Correct C++ code is structured by scope and exceptions:

```cpp
#include "ocilib.hpp"

int main()
{
    const ocilib::String user     = OCI_TEXT("user");
    const ocilib::String password = OCI_TEXT("password");
    const ocilib::String service  = OCI_TEXT("localhost/XEPDB1");

    try
    {
        ocilib::Environment env(ocilib::Environment::Threaded);

        ocilib::AuthInfo auth(env);
        auth.SetCredentials(user, password);

        ocilib::Connection con(auth, service);
        ocilib::Statement st(con);

        st.Execute("select empno, ename, sal from emp");

        auto rs = st.GetResultset();

        for (auto row : rs.Rows())
        {
            int id = row.Get<int>(0);
            ocilib::String name = row.Get<ocilib::String>(1);
            auto salary = row.GetOptional<ocilib::Double>(2);

            // consume row values here
        }
    }
    catch (const ocilib::Exception& ex)
    {
        // ex.GetMessage(), ex.ToString(), ex.GetCode(), ...
        return 1;
    }

    return 0;
}
```

The visible design rules are:

- environment first, scope-managed objects after it;
- construction order mirrors the ownership tree;
- no manual `Free` calls;
- exceptions replace return-code plumbing;
- typed getters and optional access replace type-specific call proliferation;
- row data is consumed in scope unless explicitly cloned or copied;
- object copies follow their family semantics.

---

## 16. Implementation reference

This section describes key implementation facts for reference. These are not application-level rules.

### A. Header-only implementation layout

The public implementation is organized under `include/ocilibcpp/`:

- `config.hpp` — C API inclusion, C++17 enforcement, portable scalar/string typedefs;
- `core.hpp` — core internal declarations: error checking, enums/flags, handle control/store/holder;
- `support.hpp` — capability and binding helpers;
- `types.hpp` — public class declarations and nested public enums;
- `detail/*.hpp` — inline implementations of public classes;
- `detail/core/*.hpp` — lifetime and utility machinery;
- `detail/support/*.hpp` — type traits and bind-resolution machinery.

`include/ocilib.hpp` is the umbrella that includes declarations first and then the inline implementation headers.

The C++17 baseline is enforced with a compile-time error. Conditional feature detection may enable newer facilities when available, but C++17 is the supported floor.

### B. Every wrapper is built around a control block

The core object model is:

```text
public wrapper object
    |
    +-- core::HandleHolder<T>
            |
            +-- std::shared_ptr<core::HandleControl<T>>
                        |
                        +-- atomic raw OCI_* handle
                        +-- owned/borrowed flag
                        +-- parent/child links
                        +-- handle-store pointer
                        +-- optional extras
```

`HandleHolder<T>` is the lifetime-aware member embedded in or inherited by public wrappers. It does not normally own the raw Oracle handle directly; it owns a share of the control block.

`HandleControl<T>` is responsible for:

- storing the raw handle atomically;
- knowing whether the C++ layer allocated it or merely borrowed it;
- releasing it exactly once;
- participating in the parent/child tree;
- unregistering it from the handle store;
- invalidating children before releasing the parent.

Copying a normal resource wrapper copies the `shared_ptr` share, not the Oracle handle.

### C. Owned versus transient acquisition

There are two fundamental acquisition modes:

- `AcquireAllocated` — the C++ wrapper owns a newly created/allocated C handle and must free it;
- `AcquireTransient` — the wrapper observes a handle owned by another object and must not free it.

This is how the C++ layer mirrors the C API's owned/borrowed vocabulary.

A transient wrapper around an already owned handle can share the owning control block instead of creating a competing owner. That is essential for navigation methods such as statement-to-connection or resultset-to-statement.

### D. Handle deduplication store

Each `ocilib::Environment` owns a `core::HandleStore`, a registry mapping raw C handles to weak references to their control blocks.

When a wrapper is created around a raw handle:

1. the store is consulted;
2. if a live control block already exists for that handle and kind, it is shared;
3. otherwise a new control block is created and registered.

This prevents double ownership and double-free situations. It also preserves object identity: two navigation paths that reach the same underlying handle produce wrappers sharing the same control block.

Store entries are weak references. The registry can find a control block but does not keep it alive.

### E. Environment binding

The C++ `Environment` constructor stores an `EnvironmentBinding` in the C environment's user-data slot. The binding points to:

- the C++ `Environment` object;
- its handle store;
- the environment control block.

This binding is how the implementation resolves the correct store when a raw child handle is wrapped without being given a parent wrapper directly.

It is also why wrapping handles belonging to a pure C-created environment is unsupported: the required C++ binding and store do not exist there.

During environment destruction, the binding is detached, the environment wrapper share is released, and the store is drained. Draining invalidates any registered control that was not already reachable through the ownership cascade. A wrapper that survives this invalid lifetime scenario becomes an inert shell rather than retaining a dangling raw Oracle handle. This is strictly a safety net: using environment objects while or after the environment is destroyed remains invalid application design.

### F. Parent/child tracking

Control blocks form a parent/child tree. Both directions use weak references: a child does not keep its parent alive merely by navigating upward, and a parent's child list does not keep children alive merely by tracking them.

When a parent is freed:

1. live children are collected through the ownership tree;
2. children are invalidated/freed recursively;
3. the parent handle is atomically detached and released;
4. store and parent links are removed.

The parent-link claim is single-shot: a control block is linked to one canonical parent, preventing racing wrappers from linking the same underlying object twice.

Strong references are taken only transiently while destruction is being coordinated, so teardown can safely inspect entries without changing ownership.

### G. Exactly-once invalidation

The raw handle inside a typed control block is atomic. Freeing swaps it to null atomically.

That design makes free/close operations idempotent at the control-block level:

- the first free wins;
- concurrent or repeated release paths observe null;
- the underlying Oracle handle is released at most once.

This is especially important when explicit close, parent cascade, and wrapper destruction can converge on the same object.

### H. Store sharding and lock elision

The handle store has 32 independently locked shards selected from the raw handle value. Read and write locks distinguish lookup-heavy paths from registration/removal paths.

The environment's child list can be split into 8 independently locked shards because the environment is the parent of scalar objects created concurrently by many threads.

Synchronization is mode-aware. When the effective environment mode is not the shared threaded tier, internal store/child-list locking can be elided because the concurrency contract already excludes concurrent access.

This is an implementation optimization only; it does not change the public threading contract.

### I. Resultset transient pinning

Resultset getters can repeatedly expose the same underlying raw child handles while rows are fetched. To avoid rebuilding complete wrapper/control-block objects for every access, a resultset control can pin transient child controls by raw handle and kind.

Repeated access then reuses the pinned control block. Correctness does not depend on this optimization: lookup keys are exact raw handles, so if the C layer stops reusing an object the implementation simply falls back to normal acquisition.

### J. HandleTypeTraits as the capability matrix

`support::HandleTypeTraits<T>` maps each C handle type to its lifecycle primitives:

- create;
- free;
- clone;
- copy;
- assign;
- connection resolution;
- adoption scope;
- transient pinning eligibility;
- stable handle-kind identity.

The primary template is empty. A type supports only the lifecycle operations explicitly declared in its specialization. In particular, value-copying, cloning, and locator-assignment support exist only where the traits expose the corresponding primitive; unsupported use is a compile-time absence rather than a silent runtime no-op. Generic resource-wrapper sharing is separate: it copies control-block ownership and does not require a content-copy primitive.

Adoption scope distinguishes:

- environment-backed scalar copies/clones;
- connection-dependent object, collection, JSON, LOB, file, and reference values.

This is how clones of volatile row values become properly parented owned objects instead of accidentally dying with the transient resultset.

### K. Type identity across module boundaries

Control blocks use a compact `HandleKind` enum for exact type identity rather than RTTI or inline-variable addresses.

Because the C++ API is header-only, its inline code can exist in multiple binaries or DLLs in one process. Integer-like type identity remains meaningful across those boundaries and is cheap to compare.

### L. Exception implementation

`ocilib::Exception` captures its data in two different ways:

- scalar fields and text are copied eagerly;
- source statement/connection identity is captured as weak references to their control blocks.

The text data lives in an immutable shared block so copying an exception does not allocate or throw. Exception constructors and copy operations are deliberately non-throwing.

Weak source references solve the lifetime problem created by stack unwinding. If the source object has already been destroyed, the weak reference cannot be locked and the accessor returns a null wrapper rather than touching freed Oracle memory.

The constructor captures source information only after all scalar and text information has been copied, because resolving the source can itself call into the C API and reset the thread-local error object.

### M. Callback implementation

C callbacks accept plain function pointers and context pointers; C++ callbacks are `std::function` objects. The implementation bridges them with static trampoline functions plus an environment-owned callback registry keyed by the relevant object.

This preserves stateful C++ callbacks without requiring the C layer to know about `std::function`.

Structured logging is the deliberate exception to that object-keyed environment registry: `Log` configuration is process-wide, so its callback holder is passed to the C logging layer as a context object whose destruction is owned by that process-wide configuration.

Callback trampoline code still resides in the binary that configured it. Dynamically unloadable modules must reset callbacks before unloading; this is a binary-lifetime constraint of callback registration, not something the type system can solve.

### N. Text conversion helpers

`core::MakeString`, `core::MakeRaw`, and `core::GetText` centralize conversion of C string/binary outputs into owning C++ objects.

`StringArg` avoids allocating temporary strings for literals and accepts both `String` and raw character pointers. It is strictly an input argument type; implementations never retain it beyond the call.

### O. Measured lifetime-management cost

Automatic lifetime tracking is not zero-cost. It performs reference counting, store registration, parent/child linking, and occasionally synchronization. That cost is deliberate: it buys safe invalidation, deduplication, cascade release, and correct copy/clone lifetimes.

Indicative release-build measurements from the repository benchmark on one Windows x64 system were approximately:

| Operation/workload | Raw C | C++ RAII | Observed overhead |
|---|---:|---:|---:|
| transient scalar resultset access | 0.02 µs | 0.06 µs | ~0.04 µs/access |
| owned scalar create/free | 0.27 µs | 0.59 µs | ~0.32 µs/object |
| scalar clone/free | 0.29 µs | 0.63 µs | ~0.34 µs/object |
| copy/destroy shared `Connection` | negligible | ~0.01 µs | ~11 ns/copy |
| fetch 10,000 rows, three typed getters/row, local DB | 7.66 ms | 8.59 ms | ~12% |
| create 1,000 temporary CLOBs | 83.9 ms | 85.5 ms | ~2% |
| mass ownership-tree create/teardown | 88.2 ms | 90.7 ms | ~3% |

These numbers are machine- and workload-dependent and are included only to convey orders of magnitude. Real database work is usually dominated by server execution, network round trips, and row processing rather than wrapper bookkeeping.

The worst relative case is tight client-side churn of short-lived transient wrappers. Pinning, sharding, compact control blocks, lazy child-state allocation, and lock elision exist specifically to reduce that cost without weakening lifetime safety.

### P. Control-block layout discipline

The implementation goes out of its way to keep hot control blocks compact:

- the raw handle is atomic;
- child state is allocated lazily;
- rarely used extras are allocated lazily;
- parent-claim and pinning bits are packed into low bits of the child-state pointer;
- hub child lists and store tables are cacheline-sharded;
- destruction paths avoid nested lock ordering.

These details are not visible in normal use, but they explain the style of the internal implementation. The design prioritizes correctness first, then removes recurring synchronization and allocation costs where measurement showed they mattered.

---

## 17. Key takeaways

For users of the C++ API, the design reduces to these durable ideas:

1. The API is RAII-first: objects are stack values and release resources automatically.
2. Constructors mirror the C ownership tree; `Environment` remains the root.
3. Default-constructed wrappers are null objects.
4. Copying is family-dependent: value types copy content, copyable resource types share handles, locator types share locators; `Environment` itself is the non-copyable root.
5. Fetched object values are volatile views; clone or assign them before retention.
6. Exceptions are captured diagnostics, not pointers to mutable thread-local error state.
7. Fluent methods mutate configuration in place; execution and lifecycle verbs remain actions.
8. Typed access uses C++ types, standard containers, `std::optional`, iterators, and views.
9. The API is synchronous; Oracle callbacks are integrated through `std::function` but obey the same threading rules.
10. The C++ lifetime machinery tracks C handles through shared control blocks, a weak deduplication store, parent/child links, cascade invalidation, and mode-aware synchronization.
11. Application-level mixing of C ownership and C++ wrapper ownership is unsupported; the C++ API is internally layered on the C API but is a separate application surface.

---

## Further reading

Primary sources in this repository:

- `include/ocilib.hpp` — umbrella header and API overview;
- `include/ocilibcpp/types.hpp` — public class and enum declarations;
- `include/ocilibcpp/config.hpp` — C++17, string, scalar, and input type definitions;
- `include/ocilibcpp/core.hpp` — core lifetime architecture declarations;
- `include/ocilibcpp/detail/core/*.hpp` — control-block, holder, and store implementation;
- `doc/tutorials/pages/075-cpp-handles.md` — didactic handle-management explanation;
- `doc/tutorials/pages/078-copy-clone.md` — exact copy/clone/assign semantics;
- `doc/tutorials/pages/080-error-handling.md` — exception usage;
- `doc/tutorials/pages/430-multithreading.md` — threading contract;
- `doc/tutorials/pages/900-appendix-api-map.md` — C/C++ API mapping;
- `doc/c-api-design.md` — the underlying C API design;
- `.agents/skills/ocilib/SKILL.md` — maintainer architecture and implementation rules.
