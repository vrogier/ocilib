---
title: Appendix — coming from OCILIB 4.x
navtitle: From OCILIB 4.x
part: 10
---

# Appendix — coming from OCILIB 4.x

These tutorials target **v5**. If you know OCILIB 4.x, the map is short:

| v4 | v5 | Where it matters |
|----|----|------------------|
| ~460 functions, 11 typedefs, 12 constants | renamed to the `OCI_<Type><Action>` model (`compat.h` maps old names; `OCI_NO_COMPAT` to opt out) — full table in the C migration guide, Appendix A | everywhere |
| `OCI_Initialize(err, lib, mode)` | `OCI_EnvironmentCreate(err, NULL, lib, mode)` → `OCI_Environment*` | pages 060/150 |
| `OCI_Cleanup()` | `OCI_EnvironmentFree(env)` | everywhere |
| global error handler/state | per-`OCI_Environment` state + `OCI_HandleGetEnvironment` | 080/150 |
| disabled warnings hidden from polling but still delivered to the error handler | disabled warnings suppressed at emission — no handler, error object, warning log diagnostic, or C++ exception | 080/915 |
| `OCI_ErrorGetType` (err vs warning) + `GetOCICode`/`GetInternalCode` | `GetType` (severity), `GetCategory` (`LIB`/`OCI`/`JZN`), unified `GetCode`; `OCI_ErrorGetMessage` exposes the prefixed source message | 080/915 |
| C++ `Exception::GetMessage()` = composed error text | **breaking semantic split:** use `Exception::ToString()` for the old composed text; `GetMessage()` now returns only the `ORA-…`/`LIB-…` source message. OCILIB errors also gain the `LIB-XXXXX:` prefix | 080/915 |
| XA transactions, public `OCI_Mutex`/`OCI_Thread`/`OCI_ThreadKey` | **removed** — C11 threads inside; `OCI_Transaction` covers local/global tx | 415/430 |
| threading flags independent | `OCI_ENV_EVENTS` now implies `OCI_ENV_THREADED` — the effective mode is threaded whenever events are enabled; see the concurrency contract | 430 |
| — | opt-in improved client multithreading mode introduced in Oracle 21c via `OCILIB_ENABLE_THREADED_V2` (~60% throughput gain measured on concurrent pooled workloads) — restricted to applications that never recreate an environment after destroying one (Oracle client defect) | 430 |
| — | new `OCI_ENV_NO_MUTEX` advanced modifier (serialized tier) and `OCI_EnvironmentGetMode()` reporting the effective mode | 430 |
| `ocilib::ostring` | `ocilib::String` (`ostring` kept as alias) | 510 |
| JSON/SODA/sharding/vectors | new in v5 | 540/570/850–860 |

**Full guides:** `doc/migration-guide-c-api.md` and `doc/migration-guide-cpp-api.md`
in the repo — read those alongside these tutorials if you're porting.

**Version notes:** `doc/version-5.0.0.md` has the complete change summary —
environment handle, error model split, JSON DOM, SODA, sharding, iterators,
C++17 modernization.
