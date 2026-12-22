# OCILIB v5.0.0 — Change Summary

This document is a high-level synthesis of the v5.0.0 development work. 
---

## 1. Scope at a glance

| Area | Files touched | Insertions | Deletions |
|------|---------------|-----------:|----------:|
| `src/` + `include/` (library) | 192 | 57,817 | 45,389 |
| `tests/` (unit tests) | 106 | 18,596 | 1,706 |
| demos, docs, build, misc | 100 | 8,123 | 4,474 |
| **Total** | **398** | **84,536** | **51,569** |

The release touches the C API, the C++ API, the internal handle/symbol architecture, the build system, the demos, and the test suite.

---

## 2. Major highlights

- **`OCI_Environment` becomes a public, first-class handle.** `OCI_Initialize()` / `OCI_Cleanup()` are replaced by `OCI_EnvironmentCreate()` / `OCI_EnvironmentFree()`. Most top-level constructors now take an explicit `OCI_Environment*` parameter, including the client-side vector factories `OCI_VectorCreate()` / `OCI_VectorArrayCreate()` and the C++ `Vector` constructor.
- **Authentication model redesign — the new `OCI_AuthInfo` handle.** All authentication and session-routing material is now carried by a single write-only handle populated through `OCI_AuthInfoSet*()` setters: database credentials (`SetCredentials`), session mode (`SetSessionMode` — SYSDBA-style administrative privileges and preliminary authentication moved out of the connection creation signatures), proxy client identity (`SetProxyClientName`/`SetProxyDistinguishedName`/`SetProxyCertificate`/`SetProxyInitialRoles`/`SetProxyConnection` — new n-tier middle tier feature), token authentication (`SetBearerToken`/`SetIAMToken`/`SetTokenCallback` — new OAuth2/Entra ID and OCI IAM feature; tokens are external credentials and cannot be combined with a user or password; token pools are homogeneous session pools and the renewal callback, session pools only, is invoked by OCI when the pool needs a new session after the token expired; in C++ it is a `std::function<void (TokenRenewal&)>`, so capturing lambdas and stateful function objects are supported; it has no user-context parameter, so captures are the idiomatic way to carry application state), and sharding keys (`SetShardingKeys`). `OCI_AuthInfoClone()` creates independent retained copies of scalar authentication material, while proxy, sharding and callback-context references remain retained borrowed references owned by the application; C++ `AuthInfo` copy construction, copy assignment and `Clone()` use the same copy semantics. `OCI_ConnectionCreate()` is now `(auth, db)` instead of `(db, user, pwd, mode)`, `OCI_PoolCreate()` is `(auth, db, type, min, max, incr)` instead of `(db, user, pwd, type, mode, min, max, incr)`, and `OCI_PoolGetConnection()` accepts an optional per-acquisition authentication handle (proxy identity, sharding keys, credential overrides on heterogeneous pools). The environment is derived from the authentication handle — it never appears in connection or pool creation signatures. Database administration follows the same model: `OCI_DatabaseStartup()`/`OCI_DatabaseShutdown()` (and their C++ counterparts) now take an authentication handle carrying `SYSDBA`/`SYSOPER` combined with explicit preliminary authentication instead of `user`/`pwd`/`sess_mode` scalar arguments. An empty handle selects external authentication. Invalid combinations are rejected up front with `OCI_ERR_INVALID_COMBINATION`; token availability is validated against the runtime client version (IAM: 19.13+/21.5+/23ai+, OAuth bearer: 19.16+/23ai+, not 21c). C++ mirror: `ocilib::AuthInfo` with fluent setters; the user/password convenience constructors of `Connection`/`Pool` are removed.
- **Public API naming overhaul.** The entire C API is normalized on the `OCI_<Type><Action>` handle model — `OCI_<Type>Create`/`OCI_<Type>Free` factories, `Get`/`Set` accessors, expanded type names. ~460 functions, 11 handle typedefs and 12 integer-type constants were renamed (`OCI_Execute` → `OCI_StatementExecutePrepared`, `OCI_Coll` → `OCI_Collection`, `OCI_NUM_INT` → `OCI_NUM_INT32`, …). `include/ocilibc/compat.h` maps every old name to the new one so v4 code still compiles; `OCI_NO_COMPAT` disables the aliases. No binary compatibility — recompilation required.
- **C11 for the C layer and C++17 for the C++ layer.** The C implementation now uses ISO C11 `<threads.h>` for internal synchronization. The C++ header-only API now requires C++17 and uses `std::shared_ptr`, `std::mutex`, `std::unordered_map`, and `std::function` internally.
- **Per-environment OCI symbol table.** All OCI function pointers are loaded into an `OCI_Symbols` table attached to each `OCI_Environment`, so every OCI call is dispatched through `env->api-><func>`.
- **Unified handle polymorphism.** All internal handle structures now share a common base layout (`OCI_HANDLE` / `OCI_DATATYPE` macros in `src/types.h`). A new public helper, `OCI_HandleGetEnvironment()`, can retrieve the owning environment from any handle.
- **Optional runtime logging.** A new logging subsystem in `src/log.c` is controlled by environment variables (`OCILIB_LOG_LEVEL`, `OCILIB_LOG_CAT`, `OCILIB_LOG_OUTPUT`) and instruments public API entry/exit, OCI calls, and error reporting.
- **Removal of legacy public APIs.** The `OCI_SESSION_XA` session mode, the public `OCI_Mutex` / `OCI_Thread` / `OCI_ThreadKey` C APIs, and the matching C++ threading wrappers are gone. Explicit local/global transaction branches remain available through `OCI_Transaction`; full XA resource-manager integration remains outside OCILIB. Internal synchronization has been replaced with native C11 primitives.
- **Bug fixes in notification and AQ dequeue registration.** Row-level change notifications now work correctly, and AQ dequeue registration now registers all dequeues in a single call.
- **Uniform 0-based indexing across the C and C++ APIs.** Every index parameter and index-returning function switches from 1-based to 0-based (`OCI_ResultsetGetColumn`, `OCI_Get*`, `OCI_StatementGetBind`, `OCI_CollectionGetElementByIndex`, `OCI_JsonNode*` item/field accessors, `OCI_TypeInfoGetColumn`, `OCI_DirectPath*` row/column indexes, bind array positions, `OCI_ResultsetFetchSeek` absolute offsets). Lookups and positions that can miss now return `OCI_Int32`/C++ `Int32` with **`-1`** as the "not found / no position" sentinel: `OCI_ResultsetGetColumnIndex`, `OCI_StatementGetBindIndex`, `OCI_ResultsetGetCurrentRow`, `OCI_ErrorGetRow`. In C++, `coll[i]`/`node[i]` and all iterators are likewise 0-based, `Exception::GetRow()` returns `-1` when unrelated, and new `Resultset::Rows()`/`Resultset::Columns()`/`TypeInfo::Columns()` views + `Row` proxy give idiomatic 0-based row/column access.
- **C++ row/column views and iterators.** New `Resultset::Rows()` returns a `ResultsetRows` view whose `RowIterator` yields a `Row` proxy for each fetched row (`for (auto&& row : rs.Rows())`); `Row` exposes the same typed getters as `Resultset` — `Get<T>(index|name)` and `GetOptional<T>` (`std::optional`, `std::nullopt` on SQL NULL). On scrollable resultsets the iterator additionally supports `--`, `+=`, `-=` and `rows[i]` absolute seek. New `Resultset::Columns()`/`TypeInfo::Columns()` return `ColumnView` objects over `Column` descriptors: `Size()`, `cols[i]`/`cols["name"]`, `At()`, `Contains()`, `IndexOf()` (`-1` miss) and a random-access `ColumnIterator`.
- **Error model split into type, category and code.** `OCI_ErrorGetType()` now reports the error type only (`OCI_ERR_TYPE_ERROR`/`OCI_ERR_TYPE_WARNING`); the new `OCI_ErrorGetCategory()` reports the originating subsystem (`OCI_ERR_CAT_LIB`/`OCI_ERR_CAT_OCI`/`OCI_ERR_CAT_JZN`); and `OCI_ErrorGetOCICode()`/`OCI_ErrorGetInternalCode()` are unified into a single `OCI_ErrorGetCode()`. The C++ `ocilib::Exception` mirrors this with `GetType()` (error type), `GetCategory()`, and `GetCode()`. JSON DOM (`jzn*`) failures are reported through `OCI_Error` with the `OCI_ERR_CAT_JZN` category and reach the user error handler and the logging subsystem like every other error.
- **JSON DOM API.** Full document-object-model support over Oracle's native JSON DOM (`jzn*`): `OCI_Json` documents (create from text/binary, mutable/immutable, root access) and `OCI_JsonNode` handles — scalar/object/array typed getters and setters, number accessors for every C numeric type plus `OCI_Number`, date/timestamp/interval/binary/string/boolean/null nodes, object field ops (`SetField`/`GetField`/`HasField`/`RemoveField`/`GetFieldCount`/`GetFieldByIndex`/`GetFieldName`), array ops (`GetItem`/`SetItem`/`AppendItem`/`InsertItem`/`RemoveItem`/`GetItemCount`), `GetParent`, `GetByPath`, `Clear`, `RemoveItems` (range delete), `RenameField`, `Equals` (deep compare), `Copy`/`CopyFrom` (deep copy into a node), `GetJson` (owning document). C++ `Json`/`JsonNode` mirrors it, including `node["key"]`/`node[i]` indexing and the generic `GetNumeric<T>`/`SetNumeric` templates covering all supported numeric types (`Number` included).
- **SODA API.** Complete Simple Oracle Document Access surface: `OCI_SodaDatabase` (create/open/drop collections, collection-name list, document factories), `OCI_SodaCollection` (insert/replace/save single docs, bulk `InsertMany`, `Find`/`FindOne`/`FindOneWithKey`, `Count`, `Truncate`, data guide, index management `CreateIndex`/`DropIndex`/`ListIndexes`. `ReplaceOne`/`ReplaceOneByKey`/`InsertMany`/`Save` take a trailing `refresh` flag that updates the caller's document in place with server-assigned attributes (former `*AndGet` variants); `Find` supports key lists through documented per-key client-side emulation because native `OCISodaOperKeysSet` is unreliable on tested clients. 23ai additions: `OCI_JsonValidate`/`Json::Validate` for JSON schema validation and `OCI_ColumnHasJsonSchema`/`Column::HasJsonSchema` for JSON schema column constraints), `OCI_SodaDocument` (content/key/media-type/created-on/last-modified/version attributes), `OCI_SodaOptions` (fetch-array-size, limit, skip, lock, hint, filter), and document/collection cursors. C++ mirrors: `SodaDatabase`, `SodaCollection`, `SodaDocument`, `SodaOptions`, `SodaDocumentCursor`, `SodaCollectionCursor` (`begin()`/`end()` adapters for range-for).
- **String lists.** New `OCI_StringList` handle type for caller-owned string collections returned by inspection APIs (`OCI_StatementGetParseBindNames`, `OCI_SodaDatabaseGetCollectionNames`, `OCI_SodaCollectionListIndexes`): immutable, self-describing (count travels with the object), inspected with `OCI_StringListGetCount`/`OCI_StringListGetItem` (bounds-checked), released with `OCI_StringListFree`. No C++ counterpart: the C++ API converts them directly into `std::vector<String>`.
- **Iterator-capable C++ API.** `Resultset::Rows()`, `JsonNode` and the SODA cursors expose `begin()`/`end()` iteration — `for (auto&& row : rs.Rows())` replaces `while (rs.Next())`, `for (auto&& node : jsonNode)` iterates array items and object fields, and the cursors iterate documents and collections. The `Resultset::Rows()` iterators satisfy the C++20 `std::input_iterator`/`std::ranges::input_range` concepts, making them directly usable with `std::ranges` and other input-iterator-based standard algorithms; scrollable `Resultset` iterators additionally support `--`, `+=`, `-=` and `[]` (seek) navigation. The `JsonNode` and SODA cursor adapters are intended for range-for and direct iterator traversal, not `std::ranges`.
- **C++17 modernization.** The C++ API adopts standard C++17 idioms: `std::optional` support via `GetOptional<T>` on `Resultset`, `Object` and `Row` (`std::nullopt` on SQL NULL); `[[nodiscard]]` on all value-returning getters and factories; move semantics on `HandleHolder` (refcount-free returns and container moves); a `core::IsCollection` trait with `static_assert` diagnostics making `Resultset::Get<T>`/`Object::Get<T>`/`Collection::Get<T>` fail clearly on unsupported types instead of silently treating them as collections; and RAW getters fill the returned `Raw` buffer directly (one allocation instead of temp-vector+copy). The `ocilib::ostring` typedef is renamed `ocilib::String` (an `ostring` alias is kept for compatibility) and a `ocilib::StringView` (`std::basic_string_view<OCI_Char>`) typedef is available.
- **Oracle Sharding support.** New `OCI_ShardingKey` handle (`OCI_ShardingKeyCreate`/`Free`/`Reset`, typed `OCI_ShardingKeyAdd*` column appenders for string/number/date/timestamp/raw, base64 `OCI_ShardingKeyToText` diagnostics). Keys are supplied to connections through the authentication handle: `OCI_AuthInfoSetShardingKeys()` on the `OCI_AuthInfo` passed to `OCI_ConnectionCreate()` (standalone) or `OCI_PoolGetConnection()` (per-acquisition shard routing). C++ mirrors: `ShardingKey` with templated `AddColumn<T>` and `AuthInfo::SetShardingKeys()`. Requires Oracle 12cR2 or above.
- **PL/SQL package types restored.** `OCI_TypeInfoGet(con, "schema.package.type", OCI_TIF_TYPE)` once again describes package-level `TYPE ... IS RECORD` and index-by table types. The feature was added in v4.2.0 and broke in v4.7.4 when type describes were switched to `OCITypeByName()` (issue #281 fix for `SYS.RAW`), which does not support package-level types — the name-based describe is now used as a fallback. Attributes that are themselves package-level types (nested records and index-by tables) are additionally resolved through the type descriptor they reference, fixing `ORA-24328` on those paths — nested package types could not be described even in v4.2.0. Because the package-type path is a fallback rather than `OCITypeByName()`, applications should not assume byte-for-byte equivalent metadata fidelity between package-level and schema-level types on every client version; use the metadata for binding/attribute shape and verify display-sensitive metadata against the oldest supported client.
- **Sparse VECTOR storage support (Oracle 23ai RU 23.7).** `VECTOR(n, format, SPARSE)` columns store only non-zero dimensions, exposed as 0-based dimension indices plus their values, passed directly to and from OCI without version-dependent conversion. New C APIs: `OCI_VectorIsSparse`, `OCI_VectorSetSparseValues`/`OCI_VectorGetSparseValues` (capacity-in/count-out), and `OCI_ColumnIsVectorSparse` for the column declaration; `OCI_ColumnGetFullSqlType` reports `VECTOR(n, format, SPARSE)`. C++ mirrors: `Vector::IsSparse`, `Vector::SetSparse<T>`/`GetSparse<T>`, `Column::IsVectorSparse`. Sparse storage is limited to `FLOAT32`/`FLOAT64`/`INT8`; attempting to use `BINARY` fails at runtime through the normal OCILIB error path. Dense binary-vector memory layout is explicit — packed unsigned-char bytes, eight dimensions per byte, most-significant bit first — with `OCI_VectorGetValuesSize` returning the exact output-buffer byte count in C; C++ `Vector::Get<unsigned char>()` returns exactly the packed bytes. Vector assignment (`OCI_ARG_VECTOR` output, `OCI_ConnectionImmediate*`) now copies through the OCI array conversion functions instead of a text round-trip — lossless for dense vectors and preserving sparse storage instead of de-sparsifying. Also new: `OCI_VEC_FLOAT16`/`Vector::Float16`, a client-side descriptor-only element format (not a valid column format).
- **Oracle 23ai SQL BOOLEAN support.** `BOOLEAN` columns are described as `OCI_CDT_BOOLEAN` and readable through the new `OCI_ResultsetGetBoolean()`/`OCI_ResultsetGetBooleanByName()` getters; `OCI_StatementRegisterBoolean()` registers boolean out-binds (e.g. `RETURNING flag INTO :b`), and `OCI_StatementBindBoolean()` now also serves SQL BOOLEAN binds on 23ai+, not just PL/SQL. C++ mirrors: `Resultset::Get<bool>`/`GetOptional<bool>` and `Statement::Register<bool>`.
- **String-indexed associative arrays (IBVC).** PL/SQL `TABLE ... INDEX BY VARCHAR2` collections can now be created, populated, read, navigated, and bound from C/C++ (requires Oracle client 23.6+; `OCI_CollectionGetKeyType` alone works on any client, reporting `OCI_CKT_NUMBER` for numeric index-by tables). New C APIs: `OCI_CollectionGetKeyType`, `OCI_CollectionKeyExists`, `OCI_CollectionGetElementByKey`, `OCI_CollectionSetElementByKey`, `OCI_CollectionDeleteElementByKey`, and `OCI_IteratorGetCurrentKey` (key of the current element while iterating a string-indexed collection). C++ mirrors on `Collection<T>`: `GetKeyType`, `KeyExists`, `Get(key)`, `Set(key, value)`, `Delete(key)`, `IsElementNull(key)`, `SetElementNull(key)`,.
- **Oracle 21c JSON payload support in Advanced Queuing.** AQ messages can now carry native JSON documents: queue payload types described through `OCI_TypeInfoGet(con, "SYS.JSON", OCI_TIF_TYPE)` are recognized as JSON queues, with `OCI_MessageGetJson()`/`OCI_MessageSetJson()` in C and `Message::GetPayload<Json>()`/`SetPayload<Json>()` in C++ — same deep-copy semantics as object payloads. Detection is name-based on the canonical `SYS.JSON` spelling (synonyms unsupported). Enqueue of a message without payload is rejected up front (`OCI_ERR_INVALID_COMBINATION`); scalar indicators are inert for JSON (OCI neither reads nor writes them) so null-payload state is tracked internally. Array dequeue operations are not supported for JSON payloads, matching the OCI limitation, and `OCI_ADM_REMOVE_NODATA` dequeues fail inside the Oracle client (`ORA-21700`) on JSON queues — a client limitation shared with Oracle's own drivers.
- **Known Oracle client limitations (wide builds).** `OCISodaIndexCreate`/`IndexDrop`/`IndexList` and `OCI_SRM_SECURE_NOTIFICATION` fail **inside the Oracle client itself** under `OCI_CHARSET_WIDE` (verified on 23ai); MBCS builds are unaffected. Oracle clients 23.7+ also truncate vector text produced through `OCI_VectorToText` in wide builds (only half of the UTF-16 output is returned). Public API docs carry `@warning` notes and the affected tests are `#ifdef OCI_CHARSET_MBCS`-guarded or disabled for wide vector text.
- **Concurrency governance — documented threading tiers and per-operation error isolation.** The threading behavior of an environment is now an explicit contract (new `concurrency` doxygen page, rewritten multithreading tutorial): three tiers — non-threaded (`OCI_ENV_DEFAULT`), serialized threaded (`OCI_ENV_THREADED | OCI_ENV_NO_MUTEX`, new advanced modifier: neither Oracle nor OCILIB engages mutexes, for applications that fully serialize the environment themselves, typically one environment per worker thread) and shared threaded (`OCI_ENV_THREADED`). `OCI_ENV_EVENTS` now implies `OCI_ENV_THREADED` because notification delivery is inherently concurrent, and invalid mode combinations are rejected at creation. The new `OCI_EnvironmentGetMode()` reports the effective mode. In shared threaded mode, every operation leases a private OCI error handle for the duration of the call — Oracle requires one error handle per concurrent thread, and the previous fixed embedded handles let concurrent operations on shared paths (pool checkout, subscription processing, token renewal, cross-thread break, environment-created scalars) corrupt each other's diagnostics; concurrent failures now report correct per-thread Oracle codes and messages. On Oracle client 21c+, setting the `OCILIB_ENABLE_THREADED_V2` environment variable opts into the improved client multithreading mode introduced in Oracle 21c (~60% throughput gain measured on concurrent pooled workloads) — restricted to applications that never recreate an environment after destroying one, because of an Oracle client defect (see section 7). In the C++ API, object-lifetime bookkeeping skips its internal locking entirely in non-shared tiers (locking was roughly a third of the per-operation C++ overhead), and `Environment::GetMode()` reports the effective normalized mode.
- **Large test-suite expansion.** The gtest suite grew from **219 to 2,500+ test cases** (`TEST`/`TEST_P`/`TEST_F`; 2,519 registered gtest instances at run time in the MBCS build), with many new test modules for previously uncovered areas.

---

## 3. Public `OCI_Environment`

The biggest user-visible change is the end of the global, static environment.

- New lifecycle:
  - `OCI_Environment* OCI_EnvironmentCreate(OCI_ErrorHandler err_handler, void* err_ctx, const OCI_Char* lib_path, OCI_EnvMode mode)`
  - `OCI_Boolean OCI_EnvironmentFree(OCI_Environment* env)`
- `OCI_Initialize()` / `OCI_Cleanup()` have been removed.
- Most top-level constructors that previously relied on an implicit global environment now take an explicit `OCI_Environment*`: `OCI_NumberCreate`, `OCI_DateCreate`, `OCI_TimestampCreate`, `OCI_VectorCreate`, `OCI_ShardingKeyCreate`, etc. The exceptions are `OCI_ConnectionCreate()` and `OCI_PoolCreate()`, which take no environment parameter at all: they derive it from their `OCI_AuthInfo` authentication handle (see the authentication redesign highlight above).
- `OCI_GetLastError()` no longer takes a parameter and returns the per-thread `OCI_Error` stored in C11 `tss_t`, in all modes. The `OCI_ENV_CONTEXT` flag has been removed: thread-local error storage is always enabled.
- A new public function `OCI_HandleGetEnvironment()` can recover the owning `OCI_Environment*` from any OCILIB handle.

---

## 4. C11 / C++17 baseline

### C layer
- The C implementation now targets **ISO C11**. This is a *build-time* requirement only: consuming the library places no C-standard restriction on application code — the public headers compile with any C compiler and the ABI is plain C. The single exception is the `OCI_ARG_OF` convenience macro (`_Generic`-based), which is only defined when the including TU is compiled as C11 or later.
- Internal synchronization uses `<threads.h>` (`mtx_t`, `tss_t`, `once_flag`, `call_once`):
  - `OCI_List` and `OCI_Environment` embed `mtx_t` directly.
  - Per-thread `OCI_Error` storage uses `tss_t`.
- The old `src/mutex.c`, `src/thread.c`, and `src/threadkey.c` implementation files have been deleted.

### C++ layer
- The header-only C++ API now requires **C++17 or later** (`#error` in `include/ocilibcpp/config.hpp`).
- Old C++03 shims (`core::EnableIf`, `core::IsSame`, manual `SmartHandle` reference lists, `CallbackPointer`, `ManagedBuffer`, `Synchronizable`, `ConcurrentList`, `ConcurrentMap`) have been replaced by standard C++17 facilities:
  - `std::enable_if` / `std::is_same`
  - `std::shared_ptr` / `std::weak_ptr` handle control blocks
  - `std::mutex` + `std::lock_guard`
  - `std::unordered_map` for the handle store and callback maps
  - `std::function` for user callbacks
- C++ wrappers `ocilib::Mutex`, `ocilib::Thread`, and `ocilib::ThreadKey` have been removed.

---

## 5. Logging support

A new, opt-in logging subsystem is introduced in `src/log.c` / `src/log.h`.

- **Activation via environment variables** (read during `OCI_EnvironmentCreate`):
  - `OCILIB_LOG_LEVEL` — level: `NONE` (default), `ERROR`, `WARN`, `INFO`, `DEBUG`, `TRACE`
  - `OCILIB_LOG_CAT` — `LIB`, `MEM`, `OCI`, `ALL`, comma-separated (default `ALL`)
  - `OCILIB_LOG_OUTPUT` — `STDERR` (default), `STDOUT`, or a file path
- A single global `OCI_Logger` instance is initialized before any OCI call; it is reference-counted across environments.
- The log sink uses a platform-native lock (`CRITICAL_SECTION` on Windows, `pthread_mutex_t` elsewhere) so it can safely trace the OCI calls that create OCI mutexes.
- `OCI_CALL` emits `[TRC] [OCI]` `ENTER`/`LEAVE` lines for every `env->api->Xxx` OCI call.
- `OCILIB_LOG_API_*` macros emit `[TRC] [LIB]` `ENTER`/`LEAVE` lines for `OcilibXxx` impl functions and public `OCI_Xxx` proxies.
- `OcilibExceptionCallHandler()` emits `[ERR]`/`[WRN]` lines for Oracle and OCILIB errors.
- `OCIErrorGet` is deliberately untraced — it runs inside error handling.
- Log files are plain text; `OCI_Char` messages are converted to UTF-8 before writing.
- **Programmatic control** — `OCI_LogSetConfiguration()` takes a single `OCI_LogConfig` struct covering level, categories, text output and an application callback (`OCI_LogHandler`): logging can be started, steered and stopped from code, and bridged into application logging systems (see below).

### Levels and categories

Each log line: `YYYY-MM-DD HH:MM:SS.mmm [LVL] [CAT] [TID] fn: message` — 3-char level (`ERR` `WRN` `INF` `DBG` `TRC`), category (`LIB` `MEM` `OCI`), numeric OS thread id, `fn` + `message`. Call tracing has no dedicated field: `ENTER`, `LEAVE` and `LEAVE (ret=...)` are the message body of `TRACE`-level lines.

| Level | Semantics |
|---|---|
| `NONE` | Logging disabled |
| `ERROR` | OCILIB exceptions, memory leaks |
| `WARN` | OCI exception warnings |
| `INFO` | Connect / disconnect, statement prepared, statement executed, `OcilibDatabaseXXX()` success ops |
| `DEBUG` | Other non-critical diagnostics |
| `TRACE` | `ENTER`/`LEAVE` call tracing + deepest diagnostics (most verbose — shows everything) |

| Category | Contents |
|---|---|
| `LIB` | OCILIB diagnostics, exceptions, connect/prepare/execute, API `ENTER`/`LEAVE` |
| `MEM` | `OcilibMemory*` alloc/free, OCI handle alloc/free, leak reports |
| `OCI` | `ENTER`/`LEAVE` of raw `env->api->Xxx` OCI calls |
| `ALL` | `LIB \| MEM \| OCI` |

`MEM` allocation diagnostics use stable key/value fields. `OcilibMemoryAlloc` and `OcilibMemoryFree` emit the same `ptr=[...] bytes=[...] type=[...]` format so allocation pairs can be correlated by pointer; `OcilibMemoryRealloc` emits `old_ptr`/`ptr` when a block is resized.

Typical lines:

```
2026-03-31 14:22:07.415 [TRC] [LIB] [23876] OcilibConnectionCreate: ENTER
2026-03-31 14:22:07.480 [TRC] [LIB] [23876] OcilibConnectionCreate: LEAVE (ret=0000000000484510)
2026-03-31 14:22:07.481 [DBG] [MEM] [23876] OcilibMemoryAlloc: ptr=[0000000000484510] bytes=[27] type=[7]
2026-03-31 14:22:07.482 [DBG] [MEM] [23876] OcilibMemoryFree:  ptr=[0000000000484510] bytes=[27] type=[7]
2026-03-31 14:22:07.483 [INF] [LIB] [23876] OcilibConnectionCreateInternal: handle=[...] connected db=[...] user=[usr]
2026-03-31 14:22:07.484 [TRC] [OCI] [23876] OCIServerAttach: LEAVE (ret=0000000000000000)
```

### Programmatic configuration

`OCI_LogSetConfiguration()` replaces the whole configuration atomically through one struct — either validating everything and applying it, or failing with `FALSE` and a library error while leaving the previous state untouched:

```c
OCI_LogConfig config;

config.level               = OCI_LOG_LEVEL_DEBUG;
config.categories          = OCI_LOG_CAT_ALL;
config.output              = OCI_TEXT("STDERR");   /* NULL: no text output; otherwise a file path, "STDOUT" or "STDERR" */
config.handler             = my_log_handler;       /* NULL: no callback */
config.handler_ctx         = &my_logger;
config.handler_ctx_destroy = NULL;                 /* NULL: the context is never disposed */

OCI_LogSetConfiguration(&config);
```

- The text output and the handler are **independent consumers**: every enabled line goes to whichever of them is set. `output == NULL` with a non-NULL handler is valid pure-callback operation.
- The handler receives a structured `OCI_LogMessage` (level, category, thread id, and the message text — which starts with the emitting function name — as a pointer/length pair, without prefix or newline) instead of a pre-formatted line, so application logging systems can map levels and layouts natively.
- The handler is invoked synchronously on the logging thread under the internal logger lock: it must be fast and must never call back into OCILIB; the message is valid only for the duration of the call.
- Environment variables seed the initial configuration once, when the logger first initializes; programmatic calls override it. Configuration is process-wide and resets when the last environment is freed.
- The handler context can carry a disposal callback (`handler_ctx_destroy`) invoked when the library replaces or releases it — race-free by construction, since handlers run under the same lock that performs the disposal. The C++ API uses exactly this mechanism to manage its callback holder: no static state is involved anywhere.
- The C++ API mirrors this with the static `ocilib::Log` interface — `Log::SetConfiguration()` takes a `Log::Configuration` struct and throws `ocilib::Exception` on failure; the handler is a `std::function` receiving a `Log::Message` whose text is a zero-copy `StringView` valid for the duration of the call, so no C API call is ever needed from C++ code.

---

## 6. Removed APIs and features

### XA session mode
- The `OCI_SESSION_XA` session mode and its automatic XA resource-manager integration documentation have been removed from the public API. Explicit transaction-branch APIs (`OCI_Transaction*`) remain available, including caller-supplied `OCI_XID` values in C; the v5 C++ `Transaction` constructor does not expose `OCI_XID`. Full XA resource-manager integration remains outside OCILIB.

### Public C threading / mutex / TLS APIs
- Removed types: `OCI_Mutex`, `OCI_Thread`, `OCI_ThreadKey`
- Removed callbacks: `POCI_THREAD`, `POCI_THREADKEYDEST`
- Removed functions:
  - `OCI_MutexCreate/Free/Acquire/Release`
  - `OCI_ThreadCreate/Free/Run/Join`
  - `OCI_ThreadKeyCreate/SetValue/GetValue`
- Removed C++ classes: `ocilib::Mutex`, `ocilib::Thread`, `ocilib::ThreadKey`
- Removed test files: `TestThread.cpp`, `TestThreadKey.cpp`

### OCI environment statistics
- The `mem_bytes_oci` counter and the `AllocatedBytesFlags` enumeration have been removed.
- `OCI_GetAllocatedBytes()` and `Environment::GetAllocatedBytes()` have been removed.
- Use the new generic diagnostic API:
  - C: `OCI_UInt64 OCI_EnvironmentGetStats(OCI_Environment* env, OCI_Stat stat);`
  - C++: `UInt64 Environment::GetStats(Environment::Stat stat) const;`
- Supported `OCI_Stat` / `stat` values:
  - `OCI_UST_BYTES` — bytes allocated internally by OCILIB.
  - `OCI_UST_HANDLES` — OCI handles allocated for the environment.
  - `OCI_UST_DESCRIPTORS` — OCI descriptors allocated for the environment.
  - `OCI_UST_OBJECTS` — OCILIB object instances allocated for the environment.
- The OCI client runtime byte counter is no longer exposed.

### C++ internal statics
- The global/static `HandleStore` default instance is gone; each `ocilib::Environment` owns its own `HandleStore`.
- `Environment` is no longer a process-wide singleton in the C++ layer; users create `ocilib::Environment` instances explicitly.

### Error API
- Removed constants: `OCI_ERR_ORACLE`, `OCI_ERR_OCILIB`, `OCI_ERR_WARNING` — replaced by error-type constants `OCI_ERR_TYPE_ERROR`/`OCI_ERR_TYPE_WARNING` and category constants `OCI_ERR_CAT_LIB`/`OCI_ERR_CAT_OCI`/`OCI_ERR_CAT_JZN`.
- Removed functions: `OCI_ErrorGetOCICode()` and `OCI_ErrorGetInternalCode()` — unified into `OCI_ErrorGetCode()`, whose code namespace is given by `OCI_ErrorGetCategory()`.
- Removed C++ methods: `Exception::GetOracleErrorCode()` and `Exception::GetInternalErrorCode()` — use `Exception::GetCode()`.
- C++ `ExceptionTypeValues` `OracleError`/`OcilibError`/`OracleWarning` were replaced by error-type values `Exception::Error`/`Exception::Warning` plus the new `ExceptionCategoryValues` `Exception::OracleError`/`OcilibError`/`JsonError`.

---

## 7. Notable bug fixes

### Change-notification rows (`OCI_CNT_ROWS`)
In `src/callback.c`, the `OcilibCallbackNotifyChanges` callback now treats `OCI_EVENT_OBJCHANGE` for both `OCI_CNT_OBJECTS` and `OCI_CNT_ROWS`. Previously row-level notifications were ignored, so subscribers requesting `OCI_CNT_ROWS` did not receive per-row events and rowids.

### AQ dequeue registration
`OCI_DequeueSubscribe()` has been restructured:
- Old signature took a single `OCI_Dequeue*` and a `port` argument.
- New signature takes a connection, an array of `OCI_Dequeue*`, a count, a timeout, and a callback: `OCI_DequeueSubscribe(OCI_Connection*, OCI_Dequeue**, OCI_UInt32, OCI_UInt32, OCI_AQNotifyHandler, void*)`.
- The notification port is now configured once per environment with `OCI_EnvironmentSetSubscriptionPort()`.
- All dequeues are registered with a single `OCISubscriptionRegister()` call, eliminating the `ORA-24915` caused by repeated listener starts.
- The batch lifecycle is transactional at the OCILIB level: entries are validated before any state changes, already-subscribed or duplicate dequeues are rejected, failed registration attaches no subscription to the dequeues, and partially registered Oracle handles are rolled back on a best-effort basis.
- An empty consumer string is treated as no consumer when composing `[schema.]queue[:consumer]` and no longer produces an invalid trailing colon.

### Threaded-mode error diagnostic corruption
Oracle requires one error handle per concurrent thread. OCILIB previously embedded a fixed error handle in each object, so concurrent operations on intrinsically shared paths in a threaded environment — connection pool acquisition, subscription/notification processing, HA events, token renewal, cross-thread `OCI_ConnectionBreak()`, environment-scoped scalar operations — shared one error handle across threads and could corrupt or misattribute each other's diagnostics. In shared threaded mode, each operation now leases a private error handle from an internal per-environment pool for the duration of the call. Non-threaded and externally serialized environments are unaffected by construction and share a single error handle per environment, saving one OCI handle per connection.

### Oracle 21c+ client multithreading mode recreation defect (client-side, not an OCILIB bug)
The improved multithreading mode introduced in the Oracle 21c client (`OCI_THREADED_V2` internally) has a defect: destroying an environment using it that owned a connection corrupts Oracle client process-wide state, and a subsequent environment creation crashes inside `OCIEnvNlsCreate` (access violation, no OCI error). Verified with a pure raw-OCI reproduction (no OCILIB code) on instant clients 21.15 and 23.26. Because test harnesses and short-lived tools commonly recreate environments, the new mode is **opt-in** (`OCILIB_ENABLE_THREADED_V2`) rather than default: applications that create their environment(s) once and destroy them at exit are unaffected and get the full threading-performance benefit.

### Other fixes
- Per-environment symbol loading fixes the runtime-import path when multiple environments or different library paths are used.
- `OcilibStatementFetchIntoUserVariables` no longer swallows output-argument copy failures: `OCI_ConnectionImmediate()` and `OCI_ConnectionImmediateFormat()` now return `FALSE` (with the underlying error set) when an `OCI_ARG_*` assign fails — e.g. an incompatible destination object type — instead of reporting `TRUE` and leaving the destination unpopulated. An empty resultset still returns `TRUE`.
- Handle environment retrieval is now uniform through `OCI_HandleGetEnvironment()`, removing the need for the old `OcilibEnvironmentGetFromObject()` switch.
- Unicode / `OCI_CHARSET_WIDE` paths in notification unregistration are preserved.
- `OCI_TypeInfoGet()` wrong-kind probes (e.g. a view probed as `OCI_TIF_TABLE`) now record error `OCI_ERR_TYPEINFO_DATATYPE` (library category) when returning `NULL`; in v4 they returned `NULL` with no error recorded. Nonexistent objects still surface `ORA-04043` from the Oracle client. In C++, the `TypeInfo` constructor therefore now throws consistently for wrong-kind probes — a minor behavioral change for consumers probing by exception.

---

## 8. Breaking changes for users

The following items require code changes when upgrading from v4.x to v5.0.0:

1. **API naming overhaul**
   - The whole C API moved to the `OCI_<Type><Action>` model: ~460 functions, 11 handle typedefs, 12 integer constants renamed.
   - `include/ocilibc/compat.h` maps old names to new ones — most code recompiles unchanged; define `OCI_NO_COMPAT` to let the compiler flag every old name. Binary compatibility is not preserved.
   - Full v4 → v5 table: `doc/migration-guide-c-api.md`, Appendix A.

2. **Initialization / cleanup**
   - Replace `OCI_Initialize(...)` / `OCI_Cleanup()` with `OCI_EnvironmentCreate(...)` / `OCI_EnvironmentFree(env)`.

3. **Environment parameter**
   - Pass `OCI_Environment*` to constructors such as `OCI_DateCreate`, `OCI_NumberCreate`, `OCI_TimestampCreate`, `OCI_VectorCreate`, `OCI_ShardingKeyCreate`, etc.
   - Vectors are now environment-owned client-side descriptors: local creation/manipulation requires only the Oracle client version, while binding, registering, and fetching still require server support for `VECTOR` (and for sparse vectors where applicable).

4. **Authentication handle (`OCI_AuthInfo`)**
   - Replace every `OCI_ConnectionCreate(db, user, pwd, mode)` call: create an `OCI_AuthInfo` with `OCI_AuthInfoCreate(env)`, populate it with `OCI_AuthInfoSetCredentials(auth, user, pwd)` (skip for external authentication), optionally call `OCI_AuthInfoSetSessionMode(auth, mode)` when `mode` was not `OCI_SESSION_DEFAULT`, then call `OCI_ConnectionCreate(auth, db)` and release the handle with `OCI_AuthInfoFree(auth)` once the connection or pool is created.
   - Same transformation for `OCI_PoolCreate(db, user, pwd, type, mode, min, max, incr)` → `OCI_PoolCreate(auth, db, type, min, max, incr)`.
   - C++: replace `Connection(db, user, pwd, flags)` / `Open(db, user, pwd, flags)` and the `Pool` user/password constructors with the `AuthInfo`-based constructors; use `AuthInfo::SetSessionMode()` for administrative sessions.

5. **Threading / mutex / TLS**
   - Replace `OCI_Mutex*`, `OCI_Thread*`, and `OCI_ThreadKey*` usage with C11 `<threads.h>`, C++ `<thread>`/`<mutex>`, or platform APIs.

6. **XA session mode**
   - Remove any `OCI_SESSION_XA` usage. Use explicit `OCI_Transaction` branches where applicable; full XA resource-manager integration is outside OCILIB.

7. **Notifications / AQ**
   - Pass `OCI_ENV_EVENTS` / `Environment::Events` when creating any environment that will register subscriptions, HA events, or AQ notifications. The flag cannot be enabled later; registration fails when attempted without it.
   - Call `OCI_EnvironmentSetSubscriptionPort(env, port)` before registering subscriptions or dequeue listeners.
   - Replace `OCI_SubscriptionUnregister()` with `OCI_SubscriptionFree()`; the operation still unregisters the notification before freeing the handle.
   - C++: replace default construction plus `Subscription::Register()` with the `Subscription` constructor, and remove `Subscription::Unregister()` calls — wrappers share ownership and the last owner release unregisters/frees the subscription automatically.
   - Update `OCI_DequeueSubscribe()` calls to the new connection + array signature.
   - Re-subscribing an already subscribed dequeue is now rejected; call `OCI_DequeueUnsubscribe()` / `Dequeue::Unsubscribe()` first when replacement is intended.

8. **Memory / resource statistics**
   - Replace `OCI_GetAllocatedBytes()` calls with `OCI_EnvironmentGetStats(env, OCI_UST_BYTES)`.
   - The separate OCI-client byte counter is no longer available.
   - Other counters are available through `OCI_UST_HANDLES`, `OCI_UST_DESCRIPTORS`, and `OCI_UST_OBJECTS`.

9. **C++ API**
   - A C++17 compiler is now required.
   - `ocilib::Mutex`, `ocilib::Thread`, and `ocilib::ThreadKey` are removed.
   - `ocilib::Environment` is constructed explicitly and is not a singleton.
   - `Number` construction changes: `Number n(env)` creates a valid number initialized to `0` and is the replacement for v4's `Number n(true)` (there is no boolean `create` constructor anymore — passing one fails to compile). A default-constructed `Number` is null and assigning a scalar into it now throws; v4 silently lazily allocated it through the global environment, so rewrite `Number n; n = 1.0;` as `Number n(env); n = 1.0;`.
   - `Number` increment/decrement operators were fixed (prefix `--` now decrements; postfix operators return the pre-mutation value). If v4 code appeared to work with them, verify the logic — the operators were broken in v4 (prefix `--` incremented; postfix operators did not mutate), so correct-looking v4 results were usually produced by accident.
   - Replace `Environment::GetAllocatedBytes()` with `Environment::GetStats(Environment::StatBytes)`.

10. **Error model**
   - `OCI_GetLastError()` takes no argument and always returns the calling thread's `OCI_Error` (thread-local storage is no longer opt-in).
   - The thread error is reset on entry to every API call: it must be inspected (or its details copied) after a failing call and **before** any subsequent OCILIB call — including cleanup calls such as `OCI_AuthInfoFree()`. Error accessors (`OCI_ErrorGetCode()`, `OCI_ErrorGetString()`, ...) do not themselves reset the error.
   - `OCI_ErrorGetType()` now returns the error type only (`OCI_ERR_TYPE_ERROR`/`OCI_ERR_TYPE_WARNING`); `OCI_ERR_ORACLE`/`OCI_ERR_OCILIB`/`OCI_ERR_WARNING` are removed — use `OCI_ErrorGetCategory()` (`OCI_ERR_CAT_LIB`/`OCI_ERR_CAT_OCI`/`OCI_ERR_CAT_JZN`) to identify the originating subsystem.
   - `OCI_ErrorGetOCICode()`/`OCI_ErrorGetInternalCode()` are removed — use `OCI_ErrorGetCode()`.
   - New `OCI_ErrorGetMessage()` returns only the source error message; `OCI_ErrorGetString()` keeps returning the composed `Error occurred at <location>: <source message>` diagnostic. Source messages are self-describing: Oracle supplies `ORA-XXXXX:`/`JZN-XXXXX:` prefixes and OCILIB library errors now carry `LIB-XXXXX:` (five-digit code, for example `LIB-00007:`), including inside the composed diagnostic.
   - C++: `Exception::GetType()` returns the error type (`Exception::Error`/`Warning`), new `Exception::GetCategory()` returns the origin, and `GetOracleErrorCode()`/`GetInternalErrorCode()` are replaced by `Exception::GetCode()`.
   - C++: `Exception::GetStatement()`/`GetConnection()` are lifetime-safe — they return a null object (`IsNull()`) when the source object no longer exists (for instance a statement declared inside the `try` block, destroyed by stack unwinding before the handler runs) instead of wrapping a freed handle. Exception copies share one immutable message block, so copying never allocates or loses the message, and `what()` never returns a null pointer.
   - C++ breaking semantic change: `Exception::GetMessage()` now returns only the source error message. Replace `GetMessage()` with the new `Exception::ToString()` at call sites expecting the previous composed diagnostic; `what()` continues to return the composed diagnostic.

11. **Boolean type**
   - The public boolean type is now `OCI_Boolean` (`typedef int OCI_Boolean`), replacing the `#define boolean int` macro that polluted every consumer translation unit.
   - `boolean` is removed entirely: there is no compatibility typedef or macro. Rename every occurrence to `OCI_Boolean`; `TRUE`/`FALSE` are unchanged.

12. **Index convention — 1-based → 0-based**
   - All index parameters in the C and C++ APIs are now 0-based (resultset columns, binds, collection elements, JSON items/fields, type-info columns, direct-path rows/columns, bind array positions, absolute fetch seeks).
   - `OCI_ResultsetGetColumnIndex`, `OCI_StatementGetBindIndex`, `OCI_ResultsetGetCurrentRow`, `OCI_ErrorGetRow` (and their C++ mirrors `GetColumnIndex`/`GetBindIndex`/`GetCurrentRow`/`Exception::GetRow`) now return `OCI_Int32`/`Int32` and use **`-1`** as the "not found / no position" sentinel where v4 used `0`.
   - `OCI_StatementGetBindIndex` (and C++ `Statement::GetBindIndex`) no longer reports registered binds: names created by `OCI_StatementRegisterXxx()`/`RegisterXxx()` leaked an internal position in v4 that could not be used with `OCI_StatementGetBind()`/`GetBind()` — in v5 they return **`-1`** (registers are out-params, not binds).
   - C++ `coll[i]`/`node[i]` and `Collection`/`JsonNode` iterators iterate positions `0..count-1` (`end()` is now `count`, not `count+1`).
   - Audit every numeric literal and index loop (`for (i = 1; i <= n; ++i)` → `for (i = 0; i < n; ++i)`), including JSONPath-like array access (`$.arr[0]` is now the first item).

13. **Fixed-width integer types**
   - New public typedefs: `OCI_Int16`, `OCI_UInt16`, `OCI_Int32`, `OCI_UInt32`, `OCI_Int64`, `OCI_UInt64`, `OCI_Float`, `OCI_Double`, plus `OCI_Size` for byte sizes and buffer lengths.
   - The C++ API additionally exposes short aliases in `namespace ocilib`: `Int16`, `UInt16`, `Int32`, `UInt32`, `Int64`, `UInt64`, `Float`, `Double`, `Size` (same types as the `OCI_` names).
   - The C API (headers, `src/`, demos, tests) uses these types in place of bare `int`, `unsigned int`, `short`, `unsigned short` and `size_t`.
   - `OCI_Int64`/`OCI_UInt64` are `long long`/`unsigned long long` — identical to the former `big_int`/`big_uint` on every platform — and now always exist (the 32-bit fallback branch is gone).
   - `big_int`/`big_uint` remain available as compatibility typedefs; new code should use `OCI_Int64`/`OCI_UInt64`.

14. **Portable character type and literal macro renamed**
   - `otext` is renamed `OCI_Char` and `OTEXT(x)` is renamed `OCI_TEXT(x)` — the old lowercase name did not follow the `OCI_*` public naming model.
   - Both old names are aliased in `include/ocilibc/compat.h` (`#define otext OCI_Char`, `#define OTEXT(x) OCI_TEXT(x)`), so existing code compiles unchanged unless `OCI_NO_COMPAT` is defined.
   - C++ impact: `ocilib::String` is now `std::basic_string<OCI_Char>` and `ocilib::StringView` is `std::basic_string_view<OCI_Char>` — same types as before, new spelling; string literals in C++ sample code are written `OCI_TEXT("...")`.
   - The callback typedefs follow the same normalization: `POCI_ERROR` → `OCI_ErrorHandler`, `POCI_NOTIFY` → `OCI_NotifyHandler`, `POCI_NOTIFY_AQ` → `OCI_AQNotifyHandler`, `POCI_TAF_HANDLER` → `OCI_TAFHandler`, `POCI_HA_HANDLER` → `OCI_HAHandler` — all aliased in `compat.h` as well.

15. **Copy semantics: `Copy` vs `Assign` verbs**
   - Value/content copy functions are renamed to the `Copy` verb: `OCI_DateAssign` → `OCI_DateCopy`, `OCI_TimestampAssign` → `OCI_TimestampCopy`, `OCI_IntervalAssign` → `OCI_IntervalCopy`, `OCI_NumberAssign` → `OCI_NumberCopy`, `OCI_ObjectAssign` → `OCI_ObjectCopy`, `OCI_CollectionAssign` → `OCI_CollectionCopy` (old names aliased in `compat.h`). `Assign` is now reserved for locator/reference assignment: `OCI_LobAssign`, `OCI_FileAssign`, `OCI_ReferenceAssign` never copy content.
   - New `Clone` family: `OCI_DateClone`, `OCI_NumberClone`, `OCI_TimestampClone`, `OCI_IntervalClone`, `OCI_ObjectClone`, `OCI_CollectionClone`, `OCI_JsonClone` and `OCI_VectorClone` return an independent deep copy in a newly allocated handle in one call — no more create-then-copy sequences. `OCI_VectorCopy` (previously internal) becomes public alongside it.
   - C++: `Lob::Clone()`, `File::Clone()` and `Reference::Clone()` are removed (they duplicated only the locator/reference, never the target) — construct a destination and call the new `Assign()` method instead. `JsonNode::Assign()` is renamed `JsonNode::CopyFrom()`. `Vector` gains copy construction, copy assignment and `Clone()` — deep copies of the vector content. `Object`, `Collection<T>` and `Json` become full value types: copy construction and copy assignment perform deep copies of the content (in v4 both operations shared the underlying handle through reference counting — code relying on that aliasing must share one wrapper instance explicitly).

16. **Charset builds are platform-scoped**
   - `OCI_CHARSET_WIDE` is supported on **Windows only** — `platform.h` emits a compile-time `#error` when it is defined on any other platform. The Unix UTF-16↔UTF-32 conversion layer (4-byte `wchar_t`) is removed entirely.
   - Unix/macOS ships MBCS only: `configure --with-oracle-charset` is removed — there is no charset choice left on non-Windows platforms.
   - On Windows both binaries remain: `ocilib.dll` (MBCS — renamed from `ocilibm.dll`) and `ocilibw.dll` (wide).
   - Unix-wide users should move to `OCI_CHARSET_MBCS` with `NLS_LANG=….AL32UTF8` — `char*` strings then carry UTF-8 end to end.
   - JZN/JSON byte-string paths on wide builds now transcode through a shared UTF-8↔UTF-16 codec instead of byte-level widening.

17. **Callbacks carry user context**
   - Every C callback typedef takes a leading `void* ctx`: `OCI_ErrorHandler`, `OCI_NotifyHandler`, `OCI_AQNotifyHandler`, `OCI_TAFHandler`, and `OCI_HAHandler`.
   - Registration calls store the context immediately after the callback: `OCI_EnvironmentCreate(handler, ctx, lib_path, mode)`, `OCI_EnvironmentSetErrorHandler(env, handler, ctx)`, `OCI_EnvironmentSetHAHandler(env, handler, ctx)`, `OCI_ConnectionSetTAFHandler(con, handler, ctx)`, `OCI_SubscriptionCreate(..., handler, ctx, mode, timeout)`, and `OCI_DequeueSubscribe(..., handler, ctx)`.
   - C++ callback properties now use `std::function` and therefore accept capturing lambdas and other stateful function objects.

18. **Uniform text-output buffers**
   - `OCI_DateToText`, `OCI_NumberToText`, `OCI_TimestampToText`, `OCI_IntervalToText`, `OCI_CollectionToText`, `OCI_ObjectToText`, `OCI_VectorToText`, `OCI_ReferenceToText`, and `OCI_JsonToText` end with `(OCI_Char* buffer, OCI_Size* length)`.
   - Input capacity includes the terminating NUL; output length excludes it. Passing `buffer == NULL` queries the required size; a too-small buffer fails with `OCI_ERR_BUFFER_TOO_SMALL`.

19. **Credential and row-count cleanup**
   - `OCI_ConnectionGetPassword()` and `Connection::GetPassword()` are removed. Passwords are write-only authentication secrets.
   - Active connections use `OCI_ConnectionChangePassword(con, new_pwd)` / `Connection::ChangePassword(newPwd)`; the no-active-connection and expired-password path remains `OCI_DatabaseChangePassword(auth, db, new_pwd)` / `Environment::ChangePassword(auth, db, newPwd)`.
   - `OCI_StatementGetAffectedRows()` and `OCI_ResultsetGetRowCount()` return `OCI_UInt64`; C++ mirrors return `UInt64`.
   - `Resultset::GetCount()` is renamed `Resultset::GetRowCount()`.

20. **C++ usability refinements**
   - Most input string parameters accept non-owning `StringArg` (`const OCI_Char*` or `const String&` without copying).
   - `Row::As<T...>()` and `ResultsetRows::As<T...>()` return typed row tuples for structured bindings; `std::optional<U>` tuple elements map SQL NULL to `std::nullopt`.
   - `Statement::GetSQLCommand()`/`GetSQLVerb()` are renamed `GetSqlCommand()`/`GetSqlVerb()`; `GetSqlCommand()` returns a typed enum.
   - Legacy boolean-fetch `Resultset::operator++`/`--`/`+=`/`-=` are removed; use explicit `Next()`/`Prev()`/`Seek()` or `Rows()`.
   - `Environment::GetStats()` takes the typed `Environment::Stat` enum.
   - `Statement::GetBatchErrors()` returns `std::vector<Exception>` by value.
   - Default fetch and prefetch sizes increased from 20 to 100 rows.

---

## 9. Unit tests

The gtest-based suite was heavily expanded and updated for the v5.0 APIs.

- **Test case count:** from **219** `TEST`/`TEST_P` cases in `master` (30 test files) to **2,500+** in v5.0.0 (114 test files) — 2,519 registered gtest instances at run time in the MBCS build.
- **New test modules** were added for previously untested or lightly tested areas such as Agent, Bind, Callback, Column, Dequeue, Element, Enqueue, Error, Event, Exception, File, Format, Handle, Hash, Helpers, Iterator, List, Log, Memory, Message, ReportedIssues, Resultset, Statement, Stringutils, Transaction, and TypeInfo.
- **Removed test modules:** `TestThread.cpp` and `TestThreadKey.cpp` (APIs removed).
- `TestConnection`, `TestPool`, `TestQueue`, `TestSubscription`, `TestNotifications`, and other existing modules were updated to use `OCI_EnvironmentCreate`, `std::thread`, the new subscription port API, and the new dequeue registration signature.
- The Visual Studio test project (`msvc/tests/ocilib_tests.vcxproj`) and filters were updated to reflect the new file set.
- **Version-emulated environments for coverage.** `GetSpecificEnvironment(handler, version)` builds a dedicated env whose effective OCI runtime version is passed to `OcilibEnvironmentCreate` at init time, so version-gated code paths are exercised on a modern client with no old Oracle install required: legacy `OCILob*` (ub4) calls, `OCIDescriptor*` array loops (pre-11.1), `CHECK_*_ENABLED` feature gates (SODA/JSON/VECTOR), the pre-8i `OCIInitialize`/`OCIEnvInit` init path, and the `<8i` threaded-mode rejection.
- **Package-type regression tests.** `TestTypeInfoPlsql` covers `OCI_TypeInfoGet` on PL/SQL package types: flat and nested records, index-by tables, package-vs-schema type discrimination, PL/SQL-only scalars (`BINARY_INTEGER`, `PLS_INTEGER`, `BINARY_FLOAT`/`DOUBLE`), the `schema.package.type` qualification requirement, and the PL/SQL-only `SQLT_REC`/`SQLT_TAB`/`SQLT_*` sqltype-name arms of `OCI_ColumnGetSqlType`/`OCI_ColumnGetFullSqlType`.
- **Logging coverage.** `OcilibLogWrite`/`OcilibLogCleanup` are exercised in-suite by driving the internal `OCI_SYM_LOCAL` logger entry points directly (draining the shared-environment refcount, re-initializing with `OCILIB_LOG_LEVEL*` vars, writing, and closing) — ~98% of `src\log.c` covered without enabling logging for the whole test session.
- **Attribute-format coverage.** `OCI_ObjectToText` is exercised on a fully populated object type so every per-datatype arm runs — RAW, DATE, TIMESTAMP, INTERVAL, LOB, BFILE, REF, nested OBJECT and COLLECTION.
- **Error-source coverage.** `OCI_ErrorGetConnection` source-object arms (ELEMENT, LONG, SODA doc cursor) are covered via targeted error triggers; the ITERATOR and EVENT arms have no clean public trigger and remain uncovered by design.
- **Code coverage (OpenCppCoverage, MBCS build): 96%+ line coverage** across `src\*.c` (see `doc/code-coverage.md`). Coverage is measured with `release-mbcs`\|x64 because the SODA index and secure-notification paths cannot run in wide builds (Oracle client bug). Most of the remaining ~4% consists of error-handling paths for legacy Oracle versions (`#if OCI_VERSION_COMPILE < OCI_x_y` compatibility branches and pre-12c error paths) and defensive branches that cannot be exercised safely.

---

## 10. Build system notes

- `msvc/dll/ocilib_dll.vcxproj` now builds the C sources with `stdc11`.
- `src/Makefile.am` removes `mutex.c/thread.c/threadkey.c` and adds `log.c`.
- `msvc/tests/ocilib_tests.vcxproj` removes the thread/thread-key test files and adds the new test modules.
- Demos were updated to call `OCI_EnvironmentCreate` and to use standard threading primitives where needed.
- Visual Studio projects moved from `proj/` (deleted) to a centralized `msvc/` tree (`msvc/dll`, `msvc/tests`, `msvc/samples`, `msvc/apps`); configuration names are normalized lowercase (`release-mbcs`/`release-wide`/`debug-mbcs`/`debug-wide` x `Win32`/`x64`) and all binaries land in the shared `.build/output/<platform>/<config>/` folder — release DLL copies go to `lib32`/`lib64`.
- Autotools generated files (`configure`, `aclocal.m4`, `Makefile.in`, `ocilib.pc`, `config/`, `m4/`) are no longer committed: `./reconf` (now `autoreconf --force --install`) is required after cloning, before `./configure`.
- Demos reorganized: samples under `demo/samples/{c,cpp,sql}` (monolithic driver via `make -f Makefile_ocilib_demo`, granular samples compile individually) and applications under `demo/apps/<app>/{c,cpp,sql}` (plain `make` in each flavor directory, configure-generated Makefile).

---

## 11. Migration documentation

Detailed find-and-replace migration rules are maintained in:

- `doc/migration-guide-c-api.md`
- `doc/migration-guide-cpp-api.md`

These guides are the authoritative upgrade references for v5.0.0.
