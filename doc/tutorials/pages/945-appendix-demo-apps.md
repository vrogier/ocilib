---
title: Appendix — demo applications
navtitle: Demo applications
part: 10
---

# Appendix — demo applications

Besides the small per-lesson samples of the [demo index](940-appendix-demos-index.md),
OCILIB ships five complete command-line applications under `demo/apps/`. Each one is a
realistic utility built end-to-end on the library — connection bootstrap, error handling,
domain logic — and each exists in two flavors sharing the same features and command-line
interface:

- `c/` — straight C API version
- `cpp/` — idiomatic C++ API version (RAII handles, exceptions, ranges)

They are the places to study how a *real* OCILIB program is structured once you are past
the lesson-sized examples, and they double as ready-to-use tools.

## The applications

| Application | What it does | Key APIs demonstrated |
|---|---|---|
| `sqlshell` | Minimal SQL*Plus-like interactive console: multi-line statement accumulation, PL/SQL block handling, type-aware tabular output, `describe`, meta-commands, batch mode | statements, fetching, metadata, `describe`, server output |
| `datatransfer` | JSON export/import utility for tables, with batch error reporting and NLS-independent typed round-trips | array binding, batch errors, JSON types, transactions |
| `schemadiff` | Schema comparison utility: column-level table diffs plus presence diff for views, indexes, sequences, procedures… | `OCI_TypeInfo` metadata, `user_*` views, multiple connections |
| `dbmonitor` | Live monitoring console: refreshing dashboard, session statistics, continuous query notification events | connection pools, notifications, multi-threaded event handling |
| `jsonstore` | Document-store CLI over Oracle SODA: collections, insert/find/update/remove, QBE filters, pagination | the full SODA family |

Each application directory carries its own `README.md` with usage, examples and a
detailed table of the demonstrated APIs.

## Building

**Windows** — the `msvc/ocilib_apps.sln` solution builds all ten executables
(5 applications × 2 flavors); it references the library projects, so build the library
first or build the solution as a whole.

**Linux / macOS / Unix** — the applications install into the demo tree alongside the
samples. After `make install`, each leaf directory carries its own Makefile:

```console
$ cd <prefix>/share/doc/ocilib/demo/apps/sqlshell/c
$ make
$ ./sqlshell user@localhost/XEPDB1
```

(same pattern for `../cpp` and the other applications).

## Connecting

All five applications share the same connect-string convention:

```
user[/password]@connect_string
```

If the password is omitted, it is prompted without echo. The connect string is any
Oracle connect descriptor the library accepts — see
[connection strings](110-connection-strings.md).

## Samples or applications?

| | samples (`demo/samples/`) | applications (`demo/apps/`) |
|---|---|---|
| purpose | illustrate one feature, lesson-sized | realistic end-to-end utilities |
| coupling | credentials from `OCILIB_DEMO_*` env vars | full bootstrap: connect strings, password prompt |
| reading order | alongside the tutorial pages | after the fundamentals, as case studies |
