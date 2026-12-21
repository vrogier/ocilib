# OCILIB

[![Docs](https://img.shields.io/badge/docs-latest-green.svg)](https://ocilib.net/doc/html/)
[![Releases](https://img.shields.io/github/release/vrogier/ocilib/all.svg?style=flat-square)](https://github.com/vrogier/ocilib/releases)
[![License](https://img.shields.io/github/license/vrogier/ocilib.svg?style=flat-square)](https://github.com/vrogier/ocilib/blob/main/LICENSE)

<img alt="ocilib logo" src="https://raw.githubusercontent.com/vrogier/ocilib/develop-v5.0.0/images/ocilib-logo-with-text-details.png" width="400" style="max-width:100%;height:auto" />

## 1. About

OCILIB is an open-source, cross-platform library offering the most complete and advanced Oracle
database drivers for C and C++. Built on Oracle Call Interface (OCI), it combines broad feature
coverage with fast, reliable database access and a consistent programming experience.

Use its modern C and C++ APIs to build applications ranging from everyday SQL clients to systems
that rely on Oracle's advanced data and availability features.

OCILIB supports MBCS applications on all platforms and wide (UTF-16) applications on Windows, adapts to the Oracle client available at runtime, and runs across major platforms.

## 2. License

The source code is free source code licensed under **Apache License, Version 2.0** - see [LICENSE file](LICENSE)

## 3. Features

OCILIB covers the capabilities used by almost all Oracle applications, while also supporting
specialized Oracle services and advanced data types such as SODA and the VECTOR data type.

| Feature | Minimum Oracle release |
|---|---|
| Cross-platform C API (ISO C11), with 32-bit and 64-bit support | 8.0 |
| Modern C++ API (C++17), header-only, with iterators usable with standard algorithms | 8.0 |
| MBCS builds on all platforms (UTF-8 or ANSI via `NLS_LANG`); wide UTF-16 builds on Windows | 8.0 |
| Automatic adaptation to the runtime Oracle client version | 8.0 |
| Runtime loading of Oracle client libraries | 8.0 |
| SQL and PL/SQL, including blocks, cursors, index-by tables, and nested tables | 8.0 |
| Connections, sessions, transactions, and connection pooling | 8.0 |
| Statement execution, binding, fetching, bulk operations, and DML returning | 8.0 |
| Oracle types: scalars, dates, timestamps, intervals, LOBs, LONGs, RAWs, ROWIDs, cursors, objects, REFs, and collections | 8.0 |
| Error handling, Oracle warnings, optional logging, and diagnostic statistics | 8.0 |
| SQL and Object APIs, schema description, multiple-client environments, and hash tables | 8.0 |
| Transparent Application Failover (TAF) and high availability | 8.0 |
| Oracle Direct Path loading | 8.0 |
| Scrollable statements and result sets | 9i |
| Advanced Queuing (AQ) | 9i |
| Statement caching | 9.2 |
| Database Change Notification / Continuous Query Notification | 10.2 |
| Remote database startup and shutdown | 10.2 |
| Oracle Sharding, including sharded connections and session pools | 12.2 |
| Oracle SODA (Simple Oracle Document Access; NoSQL API) | 18c |
| Oracle JSON data type support, including DOM and serialized JSON operations | 21c |
| Oracle VECTOR data type support | 23ai |
| Oracle SQL BOOLEAN data type support | 23ai |
| String-indexed PL/SQL associative arrays (INDEX BY VARCHAR2) | 23ai / client 23.6 |

Feature availability also depends on the Oracle client version used by the application.


For scale: the C API is about 65k lines of C (implementation + headers, comments excluded —
heavily macro-driven internally, which is how one consistent behavior matrix covers all
Oracle versions), while the C++ API is a compact ~11k-line header-only layer on top of it.

## 4. Requirements

- **Oracle versions** — OCILIB is compatible with all Oracle versions from 8.0 and adapts automatically to the Oracle client available at runtime, including future versions
- **C API** — building the library requires a C11 or later compiler; *using* it requires no specific C standard — the public headers and ABI are plain C (the `OCI_ARG_OF` helper macro is only defined when compiling as C11+)
- **C++ API** — requires a C++17 or later compiler
- **v5 upgrade note** — no binary compatibility with v4: applications and native plugins must be recompiled and relinked against v5
- **Platforms** — Windows, Linux, HP/UX, Solaris, AIX, Mac OS X, OpenVMS

## 5. Examples

#### Minimal OCILIB C application

```C
#include "ocilib.h"
#include <stdio.h>
#include <stdlib.h>

static void err_handler(void *ctx, OCI_Error *err)
{
    fprintf(stderr, "%s\n", OCI_ErrorGetString(err));
}

int main(void)
{
    OCI_Environment* env = OCI_EnvironmentCreate(err_handler, NULL, NULL, OCI_ENV_DEFAULT);
    if (!env)
    {
        return EXIT_FAILURE;
    }

    OCI_AuthInfo* auth = OCI_AuthInfoCreate(env);
    OCI_AuthInfoSetCredentials(auth, "usr", "pwd");
    
    OCI_Connection* cn = OCI_ConnectionCreate(auth, "db");
    OCI_Statement* st = OCI_StatementCreate(cn);
    OCI_StatementExecute(st, "select intcol, strcol from table");

    OCI_Resultset* rs = OCI_StatementGetResultset(st);
    while (OCI_ResultsetFetchNext(rs))
    {
        printf("%i - %s\n", OCI_ResultsetGetInt32(rs, 0), OCI_ResultsetGetString(rs, 1));
    }

    OCI_StatementFree(st);
    OCI_ConnectionFree(cn);
    OCI_AuthInfoFree(auth);
    OCI_EnvironmentFree(env);

    return EXIT_SUCCESS;
}
```

#### Minimal OCILIB C++ application

```C++
#include "ocilib.hpp"
#include <iostream>

int main()
{
    try
    {
        ocilib::Environment env;
        ocilib::Connection  con(ocilib::AuthInfo(env, "usr", "pwd"), "db");
        ocilib::Statement   st(con);

        st.Execute("select intcol, strcol from table");

        ocilib::Resultset rs = st.GetResultset();
        for (auto&& row : rs.Rows())
        {
            std::cout << row.Get<int>(0) << " - " << row.Get<ocilib::String>(1) << std::endl;
        }
    }
    catch (ocilib::Exception& ex)
    {
        std::cout << ex.what() << std::endl;
    }

    return EXIT_SUCCESS;
}
```


### Demo applications

Beyond these minimal examples, `demo/apps/` ships five complete command-line
applications, each in a C and a C++ flavor sharing the same command-line interface:

| Application | Purpose |
|---|---|
| `sqlshell` | minimal SQL*Plus-like interactive console |
| `datatransfer` | JSON export/import of tables (array binding, batch errors) |
| `schemadiff` | schema comparison utility (metadata APIs) |
| `dbmonitor` | live monitoring console (pools, continuous query notification, threads) |
| `jsonstore` | document-store CLI over Oracle SODA |

Each has its own README with usage details — they are both case studies in
real-world OCILIB usage and ready-to-use tools. Smaller per-feature samples
live in `demo/samples/`.

## 6. Installation

You can either use OCILIB release packages or reference OCILIB packages from your favourite package manager if latest version is available.

### Windows platforms

The easiest way is to install the `ocilib` NuGet package (available on nuget.org and GitHub Packages) directly into your Visual Studio project — it brings the headers, libraries and DLLs automatically.

Alternatively, using the zip release archive:

- unzip the archive
- copy ocilib\include\ocilib.h to any place located in your include’s path
- copy ocilib\lib32|64\ocilib.lib (MBCS) or ocilibw.lib (wide) to any place located in your libraries path
- copy the matching ocilib.dll / ocilibw.dll to any place located in your windows path

### GNU (Unix / Linux) platforms

- untar the archive
- $ cd ocilib-x.y.z
- $ ./configure
- $ make
- $ make install (you might need to `su` to make install)

Make sure Oracle and OCILIB libraries paths are defined in your shared library environment variable.

#### OCILIB specific configure options

| Option | Values | Default | Description |
|---|---|---|---|
| `--with-oracle-import` | `linkage`, `runtime` | `linkage` | `linkage` links directly against `libclntsh`; `runtime` loads the OCI library dynamically at runtime |
| `--with-oracle-home` | path | - | Oracle installation root (sets headers and library paths) |
| `--with-oracle-headers-path` | path | - | Location of OCI public headers (instant client `sdk/include`) |
| `--with-oracle-lib-path` | path | - | Location of the OCI shared library (instant client lib dir) |
| `--with-custom-loader` | flag | - | Custom runtime loader flag |
| `--enable-warnings` | `no`, `yes`, `paranoid` | `yes` | Compiler diagnostics level |
| `--enable-werror` | flag | `no` | Treat compiler warnings as errors (CI only) |
| `--enable-sanitizers` | `=LIST` | `no` | Build with sanitizers (default LIST: `address,undefined`) |

Example using an Oracle Instant Client:

- $ ./configure --with-oracle-headers-path=/opt/oracle/instantclient_23_26/sdk/include \
                --with-oracle-lib-path=/opt/oracle/instantclient_23_26

## 7. Building from source

### Windows

Visual Studio projects are provided under `msvc/`:

- `msvc/dll` — OCILIB library (DLL) project
- `msvc/tests` — unit test project (compiles the library sources directly)
- `msvc/samples` — one project per demo sample (`ocilib_samples_c.sln` / `ocilib_samples_cpp.sln`)
- `msvc/apps` — demo applications (`ocilib_apps.sln`, 10 projects: 5 apps x c/cpp)

Open the solution matching your needs and build the desired configuration (`release-mbcs` produces `ocilib.dll`, `release-wide` produces `ocilibw.dll`). Configuration names are normalized lowercase: `release-mbcs`, `release-wide`, `debug-mbcs`, `debug-wide`, x `Win32`/`x64`. All binaries land in the shared `.build/output/<platform>/<config>/` folder.

### GNU (Unix / Linux)

- $ ./reconf          (REQUIRED after cloning: `configure` and the other generated autotools files are not committed)
- $ ./configure       (see OCILIB specific configure options above)
- $ make
- $ make install

## 8. Testing

The standalone demos in `demo/` take their connection parameters from environment variables instead:

- `OCILIB_DEMO_DB` — connection string (e.g. `localhost:1521/FREEPDB1`)
- `OCILIB_DEMO_USR` — user name
- `OCILIB_DEMO_PWD` — password

The unit test suite (`tests/`, gtest-based, 2,500+ tests covering the C and C++ APIs) requires a reachable Oracle database. Connection parameters are read at startup from environment variables (see `tests/ocilib_tests.h` for the full list):

- `OCILIB_TEST_DB` — connection string (e.g. `localhost:1521/FREEPDB1`)
- `OCILIB_TEST_USR` / `OCILIB_TEST_PWD` — application user credentials
- `OCILIB_TEST_SYS_USR` / `OCILIB_TEST_SYS_PWD` — sysdba credentials
- `OCILIB_TEST_HOME` — Oracle client library directory (empty = PATH lookup)
- `OCILIB_TEST_SUBSCR_ADDR` — notification callback IP address (empty = let OCI pick)

The suite builds from `msvc/tests/ocilib_tests.sln` (MSVC) and runs as `ocilib_tests`.

## 9. Documentation

The complete OCILIB API reference is available online at https://ocilib.net/doc/html/.

A step-by-step tutorial series ships with the sources under `doc/tutorials/` — 102 lessons covering the whole C and C++ API, from first connection to JSON, SODA and sharding, with every code sample in both languages. Open `doc/tutorials/html/index.html` to read it offline.

Migration guides for moving from OCILIB 4.x to 5.0 live in `doc/` — written so they can be fed to an agentic coding tool (precise find → replace rules with exact signatures):

- `doc/migration-guide-c-api.md` — migrating the C API
- `doc/migration-guide-cpp-api.md` — migrating the C++ API

## 10. Support

- Website: http://www.ocilib.net
- Issues: https://github.com/vrogier/ocilib/issues
- Changelog: [CHANGELOG.md](CHANGELOG.md)

## 11. AI-assisted development disclosure

Starting with OCILIB v5, AI-assisted development tools, including agentic AI, are used to support the
following activities:

- **Unit testing** — generation of unit tests for existing APIs
- **Code analysis** — assistance in identifying potential bugs, flaws and areas for improvement in existing code
- **Automated refactoring** — assistance with large-scale, repetitive refactoring across multiple source files, significantly reducing the time required for these changes while maintaining consistency throughout the codebase
- **Feature Analysis** — preliminary analysis and draft proposals, subsequently subject to extensive design review, debugging, modification and integration to ensure consistency with OCILIB's architecture, coding conventions and design principles

Any content produced by AI tools is thoroughly reviewed, amended, modified or rewritten by the maintainer
before integration. No AI-generated output is ever merged as-is: the final outcome is in all cases the
maintainer's own work and designs, and the maintainer retains full responsibility for the implementation, code quality
and ongoing maintenance.
