# jsonstore

Document-store CLI over Oracle SODA (Simple Oracle Document Access), demonstrating
the OCILIB SODA API family: collections, documents, query-by-example filters,
keyed access and pagination.

## Usage

```
jsonstore user[/pwd]@db create  <collection> [--meta json|@file]
jsonstore user[/pwd]@db drop    <collection>
jsonstore user[/pwd]@db list
jsonstore user[/pwd]@db insert  <collection> <json|@file>...
jsonstore user[/pwd]@db find    <collection> [--filter qbe|@file] [--key k] [--limit n] [--skip n] [--keys-only]
jsonstore user[/pwd]@db get     <collection> <key>
jsonstore user[/pwd]@db replace <collection> <key> <json|@file>
jsonstore user[/pwd]@db remove  <collection> [--filter qbe|@file] [--key k]
jsonstore user[/pwd]@db count   <collection> [--filter qbe|@file]
```

- QBE filters use Oracle SODA query-by-example syntax: `'{"age":{"$gt":30}}'`
- any json argument can be inline or `@file`
- `--keys-only` prints only document keys on stdout (summary goes to stderr),
  suitable for scripting loops
- `remove` refuses to run without `--filter` or `--key`

## Examples

```
jsonstore usr/pwd@//localhost:1522/freepdb1 create employees
jsonstore usr/pwd@//localhost:1522/freepdb1 insert employees @fred.json @jane.json
jsonstore usr/pwd@//localhost:1522/freepdb1 find employees --filter "{"dept":"IT"}"
jsonstore usr/pwd@//localhost:1522/freepdb1 count employees --filter "{"age":{"$gt":40}}"
```

## Flavors

- `c/`   - C API version
- `cpp/` - C++ API version (RAII, exceptions)

## Requirements

Oracle client 21c+ and a database with JSON document store support (21c+/23ai).
