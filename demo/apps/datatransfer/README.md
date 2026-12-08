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
