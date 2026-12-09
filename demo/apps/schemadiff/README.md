# schemadiff

Schema comparison utility for Oracle databases, demonstrating OCILIB metadata
APIs (`OCI_TypeInfo`, columns) and classic DDL extraction via `user_*` views.

## Usage

```
schemadiff user1[/pwd1]@db1 user2[/pwd2]@db2 [--report out.txt]
```

Compares two schemas (or the same schema on two databases):

- tables present on one side only
- column-level differences for common tables
  (name, type, size, precision, scale, nullability)
- presence-only diff for views, indexes, sequences, procedures,
  functions, packages and triggers

Output: unified diff-style report on stdout or in the `--report` file.

Exit code: `0` = schemas identical, `1` = differences found, `2` = error —
suitable for CI/CD schema-drift gates.

## Examples

```
schemadiff usr/pwd@//localhost:1522/freepdb1 usr/pwd@//localhost:1522/freepdb2
schemadiff hr/hr@db1 hr/hr@db2 --report drift.txt
```

## Flavors

- `c/`   - C API version
- `cpp/` - C++ API version

## Demonstrated OCILIB APIs

| Area | C | C++ |
|---|---|---|
| Environment | `OCI_EnvironmentCreate` | `Environment` |
| Connection | `OCI_AuthInfo*`, `OCI_ConnectionCreate` | `Connection` |
| Metadata | `OCI_TypeInfoGet`, `OCI_TypeInfoGetColumnCount`, `OCI_ColumnGet*` | `TypeInfo`, `Column` |
| Dictionary queries | `OCI_StatementExecute` on `user_tables`, `user_objects`, ... | `Statement` |
| Errors | error handler callback + suppression during probing | exceptions |
