---
title: Appendix — error model reference
navtitle: Error model
part: 10
---

# Appendix — error model reference

## The `OCI_Error` shape (v5)

| Getter | Type | Values |
|--------|------|--------|
| `OCI_ErrorGetType` | `OCI_ErrorType` | `OCI_ERR_TYPE_ERROR` (1) / `OCI_ERR_TYPE_WARNING` (2) |
| `OCI_ErrorGetCategory` | `OCI_ErrorCategory` | `OCI_ERR_CAT_LIB` (1) / `OCI_ERR_CAT_OCI` (2) / `OCI_ERR_CAT_JZN` (3) |
| `OCI_ErrorGetCode` | `OCI_ErrorCode` | Oracle `ORA-xxxxx` number or OCILIB internal code |
| `OCI_ErrorGetMessage` | `const OCI_Char*` | source message only (`ORA-…`, `JZN-…`, or `LIB-…`); empty string when none |
| `OCI_ErrorGetString` | `const OCI_Char*` | composed diagnostic: `Error occurred at <location>: <source message>` |
| `OCI_ErrorGetConnection` / `GetStatement` | handles | source objects (may be NULL) |
| `OCI_ErrorGetRow` | `OCI_Int32` | 0-based batch/array row index when relevant, `-1` otherwise |
| `OCI_ErrorGetLocation` | `const OCI_Char*` | OCILIB function that raised it |

C++ `ocilib::Exception` mirrors: `GetType()` (`ExceptionType`),
`GetCategory()` (`ExceptionCategory`), `GetCode()`, `GetMessage()` (source only),
`ToString()`/`what()` (composed diagnostic), `GetConnection()`, `GetStatement()`,
`GetRow()`.

Source messages are self-describing: Oracle supplies `ORA-XXXXX:` / `JZN-XXXXX:`
prefixes, while OCILIB emits `LIB-XXXXX:` using the five-digit `OCI_ERR_*` code
(for example `LIB-00007:`). The prefix is part of the source message and therefore
appears in both the source-only and composed forms.

## Categories decoded

| Category | Origin | Typical examples |
|----------|--------|------------------|
| `OCI_ERR_CAT_LIB` | OCILIB itself | NULL handle, wrong arg, feature not available in this client version, wrong-object-context |
| `OCI_ERR_CAT_OCI` | Oracle client/server | `ORA-00942`, `ORA-01017`, `ORA-00001`, timeouts |
| `OCI_ERR_CAT_JZN` | JSON DOM engine (`JZN-xxxxx`) | malformed JSON, schema-validation errors |

## Delivery paths

1. **Error handler** — your `OCI_EnvironmentCreate`/`OCI_EnvironmentSetErrorHandler` callback;
   fires inside the failing call.
2. **`OCI_GetLastError()`** — thread-local poll anytime after a FALSE/NULL return.
3. **C++ exceptions** — every failed call throws `ocilib::Exception`.

`OCI_EnvironmentEnableWarnings(env, TRUE)` routes `WARNING`-type Oracle notices through the
same channels.

## Return-value conventions

- Most calls: `OCI_Boolean` (`TRUE`/`FALSE`).
- Factories/getters returning handles/values: `NULL`/`0` on failure — check the
  handler/`GetLastError` for details.
- `OCI_ConnectionPing` semantics: `TRUE` = alive (not "success" in the error sense).

## Common Oracle codes worth knowing

`ORA-00942` table missing · `ORA-01017` bad credentials · `ORA-00001` unique
constraint · `ORA-01013` operation cancelled (`OCI_ConnectionBreak`) · `ORA-12154` connect
identifier · `ORA-12541`/`12514` listener/service · `ORA-06550`/`06502` PL/SQL
compile/runtime errors.
