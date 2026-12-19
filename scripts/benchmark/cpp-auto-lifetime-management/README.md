# C++ automatic lifetime-management benchmark

This benchmark compares equivalent OCILIB raw C API and C++ RAII object lifetime management.
It measures both small per-object costs and the behavior of a populated ownership tree.

It is a client-side wrapper-cost benchmark, not an Oracle server benchmark. The raw C and C++
phases execute equivalent OCI operations. Where server round-trips occur, especially temporary
LOB creation/destruction, they are part of the common baseline but can still dominate or obscure
the much smaller wrapper overhead.

## Scenarios

1. Transient resultset `DATE` access.
2. Owned `DATE` create/free.
3. `DATE` clone/free.
4. Shared `Connection` copy/destroy.
5. Concurrent transient-resultset access contention (one and four threads). Each worker uses its own
   connection, statement and resultset, so concurrent iterations normally operate on distinct raw handles.
6. Concurrent owned `DATE` create/free and concurrent `DATE` clone/free (one and four threads). All C++
   objects are children of the same environment control, exposing hub-parent contention that the
   per-thread-resultset probe cannot show.
7. Fetch loop: iterate `OCILIB_BENCH_FETCH_ROWS` rows (default `10000`) of a three-column query
   (`DATE`, `NUMBER`, `TIMESTAMP`), comparing raw `OCI_ResultsetGet*` access with C++ `Get<T>` per row.
   This is the realistic row-processing scenario. Fetch size is set to 1000 on both sides.
8. Diagnostic decomposition of transient wrapper cost:
   - control allocation;
   - handle-store tracking (with the store resolved through the C API, as in older measurements,
     and with a pre-resolved store, matching the real parent-driven path);
   - parent tracking in isolation (no store registration);
   - residual cost not attributable to the three components.
9. Mass ownership tree, default `1000` environment-owned `DATE` values and `1000`
   connection-owned temporary CLOBs:
   - creation;
   - connection teardown while CLOB wrappers remain alive;
   - post-cascade destruction of null CLOB wrapper shells;
   - environment teardown while DATE wrappers remain alive;
   - post-cascade destruction of null DATE wrapper shells;
   - aggregate create/teardown/global cost.

The diagnostic decomposition intentionally uses unsupported manual access to C++ internals.
It is measurement scaffolding only and must not be treated as a public or supported wrapping pattern.

## Build and run

From this directory in a normal Windows command prompt:

```bat
build.bat
run.bat
```

Or from the repository root:

```bat
scripts\benchmark\cpp-auto-lifetime-management\build.bat
scripts\benchmark\cpp-auto-lifetime-management\run.bat
```

`build.bat` uses the centralized repository MSVC helper `scripts/set_msvc_env.bat`. Set
`OCILIB_MSVC_PATH` first if Visual Studio is not installed in the default location. The OCILIB
x64 import library and DLL must already exist (`lib64\ocilib.lib` and `lib64\ocilib.dll`).

## Runtime configuration

The benchmark uses the same `OCILIB_TEST_*` connection variables as the test suite. It has no
credential defaults:

| Variable | Default | Meaning |
| --- | --- | --- |
| `OCILIB_TEST_DB` | required | Oracle service/connection string |
| `OCILIB_TEST_USR` | required | User name |
| `OCILIB_TEST_PWD` | required | Password |
| `OCILIB_TEST_HOME` | empty | Optional Oracle client home passed to `OCI_EnvironmentCreate` |
| `OCILIB_BENCH_OBJECT_COUNT` | `1000` | Number of DATE values and temporary CLOBs in the mass scenario |
| `OCILIB_BENCH_MASS_REPETITIONS` | `3` | Number of complete mass-scenario repetitions; medians are reported |
| `OCILIB_BENCH_MASS_ONLY` | unset | When set to a truthy value, run only the mass ownership-tree scenario |
| `OCILIB_BENCH_FETCH_ROWS` | `10000` | Number of rows in the fetch-loop scenario |
| `OCILIB_BENCH_HIGH_PRIORITY` | unset | On Windows, request high process priority to reduce benchmarking noise |

The environment header also prints `sizeof(HandleControl<OCI_Date*>)` so that control-block size
changes are visible in every run.

PowerShell example:

```powershell
$env:OCILIB_TEST_DB = 'localhost:1521/XEPDB1'
$env:OCILIB_TEST_USR = 'ocilib'
$env:OCILIB_TEST_PWD = 'ocilib'
.\run.bat
```

CMD example:

```bat
set OCILIB_TEST_DB=localhost:1521/XEPDB1
set OCILIB_TEST_USR=ocilib
set OCILIB_TEST_PWD=ocilib
run.bat
```

Mass-only scaling example:

```powershell
$env:OCILIB_BENCH_MASS_ONLY = '1'
$env:OCILIB_BENCH_OBJECT_COUNT = '5000'
.\run.bat
```

## Output interpretation

The benchmark first prints compiler, Oracle client, Oracle server, and connection metadata.
Small-operation tables are reported as median nanoseconds per operation.

Mass ownership-tree phases are reported as median total milliseconds for the requested object
count, plus the C++-minus-C delta normalized to nanoseconds/object. Aggregate rows are normalized
across both child object populations (2 x count). Creation and teardown rows include the underlying
OCI work. In particular, temporary CLOB operations can involve server round-trips and therefore
vary with database/network state. DATE creation/destruction is local client-side descriptor work
and is more sensitive to the wrapper tracking cost.

`shell cleanup` rows measure destruction of the still-live child wrapper objects after their
parent has already cascade-invalidated them. In raw C this is effectively just clearing a vector
of dangling-but-no-longer-dereferenced pointers; in C++ it destroys the remaining null wrapper
control blocks. These rows are part of the real C++ object lifetime cost even though the Oracle
handles have already been released.

A negative delta in a server-dependent LOB phase normally means database/network noise, not that
the C++ tracking machinery is faster than raw C.
