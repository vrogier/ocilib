# sqlshell — minimal SQL*Plus-like console

A small but complete interactive SQL console built on OCILIB, in two flavors:

- `c/sqlshell.c` — C API version
- `cpp/sqlshell.cpp` — C++ API version

## Features

- Interactive REPL with multi-line statement accumulation
  - SQL statements end with `;`
  - PL/SQL blocks (`begin`/`declare`/`call`, `create procedure|function|package|trigger|type`)
    end with `/` alone on a line
- Type-aware tabular result printing (numbers right-aligned, truncation to column width)
- `desc[ribe] <object>` for tables, views and object types
- `set linesize|pagesize|feedback|serveroutput` meta-commands
- `dbms_output` capture (on by default) — `set serveroutput on|off`
- `@file` / `start file` script execution, works with piped stdin too
- `connect user[/pwd]@db` reconnection without leaving the shell
- No bind variables: `:vars` fail naturally server-side (deliberate scope decision)

## Usage

```
sqlshell [user[/password]@connect_string]

sqlshell scott/tiger@//localhost:1522/freepdb1
sqlshell scott@//localhost:1522/freepdb1     # prompts for password (no echo)
sqlshell                                     # prompts for the connect string
```

## Building

### Windows / MSVC

Each flavor has its own project + solution. Open or build with msbuild, e.g.:

```
msbuild demo\apps\sqlshell\c\sqlshell_c.sln /p:Configuration="Release MBCS" /p:Platform=x64
```

Output: `demo\apps\sqlshell\c\x64\Release MBCS\sqlshell.exe`.

At runtime, the OCILIB DLL (`ocilib.dll` / `ocilibw.dll` from `lib32`/`lib64`) must be on
`PATH` or next to the executable. Oracle client libraries are loaded at runtime
(`OCI_IMPORT_RUNTIME`), so no Oracle SDK is needed to build.

### Unix / autotools

```
cd demo/apps/sqlshell/c
make -f Makefile_app
```

(requires OCILIB installed or adjust `INCS`/`LDFLAGS`).

## Demonstrated OCILIB APIs

| Area | C | C++ |
|---|---|---|
| Environment | `OCI_EnvironmentCreate` | `Environment::Initialize` |
| Connection | `OCI_AuthInfo*`, `OCI_ConnectionCreate` | `Connection` |
| Statements | `OCI_StatementExecute`, `OCI_StatementGetType` | `Statement::ExecuteAndGetResultset` |
| Resultsets | `OCI_ResultsetFetchNext`, `OCI_ResultsetGetString` | `Resultset` iterators |
| Metadata | `OCI_TypeInfoGet`, `OCI_ColumnGet*` | `TypeInfo`, `Column` |
| Server output | `OCI_ConnectionEnableServerOutput` | `Connection::EnableServerOutput` |
| Errors | error handler callback | exceptions |
