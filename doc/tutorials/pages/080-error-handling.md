---
title: Error handling in depth
part: 0
level: beginner
demos: [err.c, err_ctx.c, err_warning.c]
---

# Error handling in depth

**Objectives** — by the end of this page you will be able to:

- read every field of an error object (severity, category, code, source)
- choose between callback-driven and polling error handling
- enable Oracle warnings
- map the C error model onto C++ exceptions

## The error object

The **error** is different from every other handle in this tutorial: *you* never create or free one.

When a call fails, the library builds a small record describing exactly what went wrong and hands it to you through one of two channels — your error callback, or the thread's "last error" slot.

It's transient: read it, extract what you need, move on — the next failure replaces it.

!!! warning "Read the error before any other OCILIB call"
    Every operational OCILIB call — including cleanup and free calls — resets the
    calling thread's last-error slot on entry; `OCI_GetLastError()` and the
    `OCI_ErrorGet*()` accessors do not. After a failing call, inspect or copy the
    error before invoking any other operational OCILIB function. Prefer the error
    handler callback for reliable logging: it receives the error before cleanup
    code can overwrite the thread slot.

In v5 every error answers three questions — how bad is it, who raised it, and which
code identifies it — plus context about *where* it occurred.

**Severity** — the error's type:

| C enum | C++ enum | Meaning |
|--------|----------|---------|
| `OCI_ERR_TYPE_ERROR` | `Exception::Error` | failure — the call did not complete |
| `OCI_ERR_TYPE_WARNING` | `Exception::Warning` | non-fatal Oracle notice |

**Category** — which layer reported it:

| C enum | C++ enum | Meaning |
|--------|----------|---------|
| `OCI_ERR_CAT_LIB` | `Exception::OcilibError` | OCILIB itself (null handle, bad arg, unsupported feature) |
| `OCI_ERR_CAT_OCI` | `Exception::OracleError` | the Oracle client/server (`ORA-xxxxx`) |
| `OCI_ERR_CAT_JZN` | `Exception::JsonError` | the JSON DOM engine (`JZN-xxxxx`) |

**Code** — the numeric identifier inside that category:

`OCI_ErrorGetCode()` / `Exception::GetCode()` returns a number, but the category
defines what that number means:

| Category | Code namespace | Example |
|----------|----------------|---------|
| `OCI_ERR_CAT_OCI` / `Exception::OracleError` | the numeric part of the Oracle error | `1017` for `ORA-01017` |
| `OCI_ERR_CAT_LIB` / `Exception::OcilibError` | one of the `OCI_ERR_*` constants | compare it with `OCI_ERR_NULL_POINTER` |
| `OCI_ERR_CAT_JZN` / `Exception::JsonError` | the JZN JSON DOM error code | parser or DOM operation failure |

Never compare codes without checking the category first — the same number has
unrelated meanings in the Oracle, OCILIB and JZN namespaces.

**Fields** — everything the error object carries:

| C function | C++ method | Returns |
|------------|------------|---------|
| `OCI_ErrorGetType` | `GetType()` | severity enum above |
| `OCI_ErrorGetCategory` | `GetCategory()` | category enum above |
| `OCI_ErrorGetCode` | `GetCode()` | numeric code in the category namespace |
| `OCI_ErrorGetMessage` | `GetMessage()` | source message only (`ORA-…` / `LIB-…` / `JZN-…`) |
| `OCI_ErrorGetString` | `ToString()` | composed diagnostic with location |
| `OCI_ErrorGetConnection` | `GetConnection()` | connection involved (empty if none, or if it no longer exists) |
| `OCI_ErrorGetStatement` | `GetStatement()` | statement involved (empty if none, or if it no longer exists) |
| `OCI_ErrorGetRow` | `GetRow()` | batch/array row index when relevant |
| `OCI_ErrorGetLocation` | — | the internal OCILIB function that raised it |
| — | `what()` | `std::exception` message (same composed diagnostic as `ToString()`) |

## Source objects: the statement and connection behind an error

The connection and statement accessors answer “which object was involved?”. They are the bridge from a diagnostic back to live context: the SQL text that failed, the position of a parse error, the session it ran on.

That context is only reachable while the object still exists. An error never keeps its source statement or connection alive.

In C the rule is simple. The handles returned by the two accessors are borrowed: they stay valid until your program frees the statement or the connection, and nothing else can free them behind your back.

In C++ the objects have scopes, and that changes the picture.

When a call throws, the stack is unwound *before* the handler starts. Every object declared inside the `try` block is destroyed first — statements are closed, a connection declared there is logged off — and only then does the body of the `catch` run.

So a statement declared inside the `try` block no longer exists when you inspect the exception. The accessor then returns an empty object rather than something unsafe.

!!! warning "The source object may already be gone"
    In C++, always test the result of the source accessors before using it. They
    return a null object when the statement or connection was destroyed before the
    handler ran, and also when the error is simply not related to a statement or
    a connection.

### Scenario — the handler needs the failing SQL

A query built at run time fails, and the log entry is only useful if it shows the SQL text and where the parser stopped. Both live on the statement, not on the error.

The natural layout already makes this work: the connection and the statement are declared first, and only the call that can fail sits inside the protected region.

:::sample
```c
OCI_Statement *st = OCI_StatementCreate(cn);

if (!OCI_StatementExecute(st, sql))
{
    OCI_Error     *err = OCI_GetLastError();
    OCI_Statement *src = OCI_ErrorGetStatement(err);

    fprintf(stderr, "%s\n", OCI_ErrorGetMessage(err));

    if (src != NULL)
    {
        fprintf(stderr, "sql : %s\n", OCI_StatementGetSql(src));
        fprintf(stderr, "pos : %u\n", OCI_StatementGetSqlErrorPos(src));
    }
}

OCI_StatementFree(st);   /* only after the error has been read */
```

```cpp
ocilib::Statement st(con);            /* declared outside the try block */

try
{
    st.Execute(sql);
}
catch (const ocilib::Exception &ex)
{
    std::cerr << ex.GetMessage() << "\n";

    ocilib::Statement src = ex.GetStatement();

    if (!src.IsNull())                /* st is still alive: src is usable */
    {
        std::cerr << "sql : " << src.GetSql() << "\n";
        std::cerr << "pos : " << src.GetSqlErrorPos() << "\n";
    }
}
```
:::

### Scenario — the objects are local to the protected block

Sometimes the whole unit of work lives inside the protected block: a helper that opens a statement, runs it and lets it go. The error then outlives the statement.

In C++ the source accessor returns a null object in that case. In C the equivalent mistake is reading the error after the cleanup calls, which have already reset it.

The fix is the same in both languages: save what the handler will need *before* the failure can happen, in a variable that outlives the block.

:::sample
```c
const OCI_Char *sql = "select * from departments where deptno = :id";

OCI_Statement *st = OCI_StatementCreate(cn);
OCI_Boolean    ok = OCI_StatementExecute(st, sql);

if (!ok)
{
    /* read the error first: the free call below resets it */
    fprintf(stderr, "%s\nsql : %s\n",
            OCI_ErrorGetMessage(OCI_GetLastError()), sql);
}

OCI_StatementFree(st);
```

```cpp
ocilib::String sql = "select * from departments where deptno = :id";

try
{
    ocilib::Statement st(con);        /* local to the try block */
    st.Execute(sql);
}
catch (const ocilib::Exception &ex)
{
    /* st was destroyed during unwinding: ex.GetStatement().IsNull() is true */
    std::cerr << ex.GetMessage() << "\nsql : " << sql << "\n";
}
```
:::

### Advice

- **Give the statement and the connection a wider scope than the protected call.** It is the usual layout anyway, and the handler then sees both objects.

- **When the objects must be local, save the context first.** Keep the SQL text, the bind values or your own identifier in outer variables — or handle the error inside the scope and rethrow.

- **For logging and deferred processing, rely on the error's own fields.** Severity, category, code, row and messages are copied into the C++ exception: they survive copies, storage and a rethrow on another thread. In C, copy them out of the error before the next call.

- **Do not keep a source object around "for later".** In C++ a non-null result shares ownership with the original object, so storing it keeps the statement — or the whole session — open. In C a stored handle simply dangles once the object is freed.

## Anatomy of an error message

`OCI_ErrorGetString()` does not return only the underlying database or library text.

OCILIB formats every composed error message as:

```text
Error occurred at <location>: <source message>
```

The two parts answer different questions:

- `<location>` is the value also returned by `OCI_ErrorGetLocation()` — the
  internal OCILIB implementation function that detected or propagated the failure.
  It is often an `Ocilib...` implementation name rather than the public `OCI_...`
  wrapper you called.
- `<source message>` is the value returned by `OCI_ErrorGetMessage()` — Oracle's
  error text for `OCI_ERR_CAT_OCI`, OCILIB's own formatted diagnostic for
  `OCI_ERR_CAT_LIB`, or the JSON DOM diagnostic for `OCI_ERR_CAT_JZN`.

Every source message is self-describing. Oracle supplies prefixes such as
`ORA-00942:` or `JZN-00xxx:` itself; OCILIB prefixes library errors centrally as
`LIB-%05u:` using the numeric error code. For example, calling
`OCI_StatementExecute(NULL, ...)` after initialization produces this source
message:

```output
LIB-00007: A null Statement handle has been provided
```

and this composed error string:

```output
Error occurred at OcilibStatementExecute: LIB-00007: A null Statement handle has been provided
```

That composed string corresponds to these structured fields:

| Field | Value |
|-------|-------|
| severity | `OCI_ERR_TYPE_ERROR` / `Exception::Error` |
| category | `OCI_ERR_CAT_LIB` / `Exception::OcilibError` |
| code | numeric value of `OCI_ERR_NULL_POINTER` (`7`) |
| location | `OcilibStatementExecute` |
| source message | `LIB-00007: A null Statement handle has been provided` |
| composed message | the complete formatted string above |

An Oracle failure follows the same outer format; only the source message changes:

```output
Error occurred at OcilibConnectionLogonRegular: ORA-01017: invalid username/password; logon denied
```

Here the category is `OCI_ERR_CAT_OCI` / `Exception::OracleError`, and the
code field is `1017`.

Do not parse either message string to recover structured values.

Use `OCI_ErrorGetCode()`, `OCI_ErrorGetLocation()` and the other accessors in C.
Use `OCI_ErrorGetMessage()` when you want only the source text (`ORA-01017: ...`
or `LIB-00007: ...`) and `OCI_ErrorGetString()` when you want the full
human-oriented diagnostic including the location. In C++, the same split is
`Exception::GetMessage()` (source only) versus `Exception::ToString()` (composed);
`what()` returns the composed diagnostic as a `const char*`.

```c
const OCI_Char *source = OCI_ErrorGetMessage(err);  /* ORA-01017: ... */
const OCI_Char *full   = OCI_ErrorGetString(err);   /* Error occurred at ... */
```

```cpp
ocilib::String source = ex.GetMessage();  /* ORA-01017: ... */
ocilib::String full   = ex.ToString();    /* Error occurred at ... */
```

The composed string is for humans and logs; the source message is useful for UI
display, structured logging, and error mapping.

C++ currently has no `GetLocation()` accessor — the location remains visible inside
`ToString()` / `what()`.

## Two delivery channels

**1. The error handler** — the callback you registered when creating the environment.
It fires *immediately* inside the failing call, before control returns to you; you
can swap it at any time on the environment.

:::sample
```c
static void err_handler(void *ctx, OCI_Error *err)
{
    (void) ctx;

    const OCI_ErrorCategory cat = OCI_ErrorGetCategory(err);

    fprintf(stderr, "[%s/%s] code %u: %s\n",
        OCI_ErrorGetType(err) == OCI_ERR_TYPE_WARNING ? "warn" : "err",
        cat == OCI_ERR_CAT_OCI ? "oci" : cat == OCI_ERR_CAT_JZN ? "json" : "lib",
        OCI_ErrorGetCode(err), OCI_ErrorGetString(err));
}
```

```cpp
/* no handler — a failed call throws instead (see below) */
```
:::

**2. Polling the last error** — every thread keeps a "last error" slot you can read
after a failed call, handy when no handler is registered or you want details at the call site.

In C++, both channels collapse into one: a failed call throws `ocilib::Exception` carrying all the fields above.

:::sample
```c
if (!OCI_ConnectionCommit(cn))
{
    OCI_Error *err = OCI_GetLastError();
    fprintf(stderr, "commit failed: %s (code %u)\n",
            OCI_ErrorGetString(err), OCI_ErrorGetCode(err));
}
```

```cpp
try
{
    con.Commit();
}
catch (const ocilib::Exception &ex)
{
    std::cerr << "commit failed: " << ex.ToString()
              << " (code " << ex.GetCode() << ")\n";
    /* ex also has GetType(), GetCategory(), GetRow(), and the source
       objects GetConnection() / GetStatement() (test them with IsNull()) */
}
```
:::

## Warnings

By default only errors are reported. Enabling warnings on the environment routes
Oracle *notices* (for example `ORA-28002` when a password is in its grace
period) through the same handler, tagged with the warning severity so you can
tell them apart:

:::sample
```c
OCI_EnvironmentEnableWarnings(env, TRUE);
```

```cpp
env.EnableWarnings(true);
```
:::

The setting is evaluated when Oracle raises the warning. If warnings are disabled at
that moment, OCILIB suppresses the notice completely: no error object is stored, the
error handler is not invoked, no warning diagnostic is logged, and C++ code does not
throw. Changing the setting later does not retroactively hide or reveal a diagnostic.

!!! note "Migration from OCILIB 4.x"

    In v4, a disabled warning could still invoke the error handler while remaining
    hidden from `OCI_GetLastError()`. In v5, disabled means suppressed everywhere.
    Enable warnings on the environment if your application wants these notices.

## C++ error handling

`ocilib::Exception` derives from `std::exception` — catch it specifically when you need the OCILIB fields (`GetType`, `GetCategory`, `GetRow`…); `std::exception` suffices otherwise.

There is no "last error" polling and no callback — the exception *is* the error object.

## Errors raised on callback threads

Some callbacks — database change notifications, AQ notifications, HA events and failover callbacks — can execute on threads managed by the Oracle client rather than on your main application thread.

If an OCILIB call fails on one of those threads, the error is stored in **that callback thread's** thread-local error slot. Another thread cannot retrieve it later with `OCI_GetLastError()`, and the callback thread may reuse or destroy its error slot after the callback returns.

Therefore, process the error before leaving the callback or error handler. If your application deliberately centralizes logging, metrics or recovery on another thread, copy the needed scalar fields and strings into your own structure owned by the application while the callback is still executing, then transfer that structure with your own synchronization mechanism.

Do not store or transfer the `OCI_Error*` itself: it is a borrowed handle owned by the raising thread's error slot. OCILIB does not automatically propagate errors across threads.

The same rule applies to C++ callbacks: catch or inspect `ocilib::Exception` inside the callback. If deferred processing is required, transport a copy owned by the application of the diagnostic information, not a borrowed OCILIB handle.

## Putting it together — the typical sequence

Error handling is a contract, learned once and applied everywhere:

1. **Register the handler** at `EnvironmentCreate` — `void
   err_handler(void *ctx, OCI_Error *err)` receives every failure.
2. **Check return codes** — `OCI_Boolean` FALSE means failure; NULL means
   no-handle. *That* is the error signal in C, not an exception.
3. **Ask `OCI_GetLastError`** for the details — `OCI_ErrorGet*` gives the
   message, category-specific code, source statement, row.
4. **In C++ it's different**: failures throw `ocilib::Exception` — the same
   `core::Check` wraps every call. `try`/`catch`, not return codes.

!!! tip "Hints"
    The handler is *notification*, not prevention — you still must check
    returns; `GetLastError` is per-thread — call it from the thread that failed;
    and the C++ exception carries the same `OCI_Error` fields — `e.GetMessage()`,
    `e.ToString()`, `e.GetCode()` and `e.GetCategory()` map one-to-one.

## Try it yourself

1. Force `ORA-00942` (`select * from nope`) and print **all** error fields.
2. Enable warnings, then run a query that produces one — compare its type to an error.
3. In C, drop the handler (pass NULL at environment creation) and rely solely on
   last-error polling.

## Common pitfalls

- **Testing the wrong return** — most calls return a boolean; getters report
  through the handler, not a magic return value.
- **Assuming last-error is global or per-environment** — it is thread-local:
  call it from the thread that failed, before another failure on that thread replaces it.
- **Letting a noisy handler hide logic** — for batch work, check returns at the call
  site; use the handler for logging only.
- **Using a source object without testing it** — in C++ the statement or connection
  behind an exception is a null object when it was declared inside the `try` block;
  in C the accessors return NULL when the error has no such source.
- **Expecting the SQL text far up the call stack** — by the time an exception reaches
  a top-level handler, the statement that raised it is long gone. Capture the context
  where the statement lives.

## Recap

- An error = severity (`Error`/`Warning`) × category (`Ocilib`/`Oracle`/`Json`) × code,
  plus message and source context.
- C: handler callback and/or `OCI_GetLastError()`. C++: `ocilib::Exception` carrying
  the same fields.

**Next:** watch every call — OCILIB's built-in logging subsystem.
