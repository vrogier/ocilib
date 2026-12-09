# datatransfer

JSON export/import utility for Oracle tables, demonstrating OCILIB JSON APIs,
array binding and batch error handling.

## Usage

```
datatransfer export user[/pwd]@db <table> <out.json> [--arraysize N] [--lines] [--query "sql"]
datatransfer import user[/pwd]@db <table> <in.json>  [--arraysize N] [--lines] [--commit-every N]
```

- export writes a JSON array of row objects (default) or JSON Lines/NDJSON (`--lines`)
- import accepts both shapes; bind types are inferred from the TARGET TABLE column
  metadata, not from JSON values
- rows that fail during import are reported with their row number; if any row fails,
  the whole transaction is rolled back
- `--commit-every N` commits intermediate batches every N rows (import)

## Examples

```
datatransfer export usr/pwd@//localhost:1522/freepdb1 employees emp.json
datatransfer export usr/pwd@//localhost:1522/freepdb1 employees emp.ndjson --lines
datatransfer import usr/pwd@//localhost:1522/freepdb1 employees emp.json --commit-every 5000
```

## Flavors

- `c/`   - C API version
- `cpp/` - C++ API version (RAII, exceptions, vector binds)

## Notes on the C++ version

The C++ version uses typed vector array binds throughout: `Number`, `Date` and
`Timestamp` arrays are bound directly (exact fidelity, NLS-independent). Note the
required pattern for object array elements: slots must be pre-allocated
(`vec.emplace_back(env, true)` / `Timestamp(env, subtype)`), as default-constructed
wrappers are null handles.

## Demonstrated OCILIB APIs

| Area | C | C++ |
|---|---|---|
| Environment | `OCI_EnvironmentCreate` | `Environment` constructor (RAII) |
| Connection | `OCI_AuthInfo*`, `OCI_ConnectionCreate` | `Connection` |
| Statements | `OCI_StatementExecute`, `OCI_StatementPrepare`, `OCI_StatementSetFetchSize` | `Statement::ExecuteAndGetResultset` |
| Resultsets | `OCI_ResultsetFetchNext`, `OCI_ResultsetGet*` typed getters | `Resultset`/`Row` iterators, `Resultset::Get<T>` |
| Metadata | `OCI_TypeInfoGet`, `OCI_ColumnGet*` | `TypeInfo`, `Column` |
| JSON | `OCI_JsonCreate`, `OCI_JsonNode*` accessors/creators, `OCI_JsonToText`, `OCI_JsonLoadText` | `Json`, `JsonNode` |
| Array binding | `OCI_StatementBind*Array`, `OCI_NumberArrayCreate`, `OCI_DateArrayCreate`, `OCI_TimestampArrayCreate`, `OCI_BindSetNullAtPos` | typed vector binds via `Statement::Bind`, `BindInfo` |
| Native types | `OCI_NumberFromText`, `OCI_DateFromText`, `OCI_TimestampConstruct` | `Number`, `Date`, `Timestamp` |
| Batch errors | `OCI_StatementGetBatchError`, `OCI_ErrorGetRow` | `Statement::GetBatchErrors` |
| Transactions | `OCI_ConnectionCommit`, `OCI_ConnectionRollback` | `Connection::Commit`, `Connection::Rollback` |
| Errors | error handler callback | exceptions |
