---
title: SODA — documents without SQL
navtitle: SODA basics
part: 9
level: intermediate
oracle: "18"
demos: [soda.c, soda.cpp]
---

# SODA — documents without SQL

**Objectives** — by the end of this page you will be able to:

- open an `OCI_SodaDatabase`, create collections and documents
- insert, find and count documents
- read document metadata (key, version, timestamps) and manage ownership correctly

## Concepts

**Simple Oracle Document Access** is Oracle's NoSQL-style API over document
collections backed by database tables: create, insert, query-by-example,
replace, and remove documents without writing SQL.

SODA requires Oracle client **and** database 18.1 or newer. OCILIB exposes it
through a short object chain: a `SodaDatabase` bound to your connection →
`SodaCollection` collections → `SodaDocument` documents, with `SodaOptions`
for query modifiers:

:::sample
```c
OCI_SodaDatabase *sdb = OCI_SodaDatabaseCreate(cn);
OCI_SodaCollection *coll = OCI_SodaDatabaseCreateCollection(sdb,
                       OCI_TEXT("soda_employees"), NULL);     /* metadata = NULL */

OCI_SodaDocument *doc = OCI_SodaDocumentCreateFromText(
    sdb, OCI_TEXT("{\"name\":\"Fred\",\"age\":42}"), 0, NULL);/* content, len, key */
OCI_SodaCollectionInsertDocument(coll, doc);

printf("key=%s version=%s created=%s\n",
       OCI_SodaDocumentGetKey(doc), OCI_SodaDocumentGetVersion(doc),
       OCI_SodaDocumentGetCreatedOn(doc));
OCI_SodaDocumentFree(doc);
```

```cpp
SodaDatabase sdb(con);
SodaCollection coll = sdb.CreateCollection("soda_employees");

SodaDocument doc = sdb.CreateDocumentFromText("{\"name\":\"Fred\",\"age\":42}");
coll.Insert(doc);
std::cout << doc.GetKey() << " " << doc.GetVersion() << "\n";
```
:::

A single-document insert is an **insert-and-get** operation in OCILIB: on
success the same document handle is refreshed with the server-assigned key,
version, and timestamps. No separate refresh flag or re-read is needed for
`OCI_SodaCollectionInsertDocument` / `SodaCollection::Insert`.

## Reading documents

A find yields a **cursor**. In C, every document pulled from the cursor is
owned by the caller and must be freed:

:::sample
```c
OCI_SodaDocumentCursor *cur = OCI_SodaCollectionFind(coll, NULL);     /* all docs */
while ((doc = OCI_SodaDocumentCursorGetNext(cur)))
{
    printf("%s\n", OCI_SodaDocumentGetText(doc));
    OCI_SodaDocumentFree(doc);                                 /* each doc owned */
}
OCI_SodaDocumentCursorFree(cur);
```

```cpp
for (auto &&doc : coll.Find())              /* cursor → range-for, RAII   */
{
    std::cout << doc.GetText() << "\n";
}
```
:::

`Find` with `NULL` options (or the no-argument C++ overload) enumerates all
documents. `FindOne` returns `NULL` in C, or a null wrapper in C++, when no
document matches.

!!! warning "SODA cursors are single-pass streams"
    A cursor cannot be restarted. In C++, its input iterators are stream adapters
    over the remaining cursor contents: copies share the same underlying position,
    advancing one affects them all, and iteration starts from the cursor's current
    position rather than from the beginning. Use one active range-for/input pass per
    cursor; multi-pass STL algorithms are not supported.

## The object map

| Object | C++ operations |
|--------|----------------|
| `SodaDatabase` | `CreateCollection`, `OpenCollection`, `GetCollections`, `GetCollectionNames`, `CreateDocumentFromText`, `CreateDocumentFromJson` |
| `SodaCollection` | `Insert`, `InsertMany`, `Save`, `ReplaceOne`, `ReplaceOneByKey`, `Find`, `FindOne` (options or key overloads), `GetCount` (options or filter overloads), `Remove`, `RemoveOne`, `Truncate`, `Drop`, `GetMetadata`, `GetDataGuide`, index operations |
| `SodaDocument` | `GetText`, `GetJson`, `GetKey`, `GetVersion`, `GetCreatedOn`, `GetLastModified`, `GetMediaType`, `IsJson` |
| `SodaOptions` | `SetFilter` (QBE), `SetKey`, `SetKeys`, `SetLimit`, `SetSkip`, `SetLock`, `SetHint`, `SetFetchArraySize`, `SetVersion` |
| `SodaDocumentCursor` / `SodaCollectionCursor` | `GetNext` plus C++ input iterators/range-for |

The C functions use the same capabilities with `OCI_Soda*` names — for example
`OCI_SodaDatabaseCreateCollection`, `OCI_SodaCollectionFindOneByKey`,
`OCI_SodaCollectionDocumentCount`, and `OCI_SodaCollectionRemoveOneByKey`.

## Find one + count

:::sample
```c
OCI_SodaOptions *opt = OCI_SodaOptionsCreate(sdb);
OCI_SodaOptionsSetFilter(opt, OCI_TEXT("{\"name\":\"Jane\"}"));     /* QBE filter */
OCI_SodaDocument *jane = OCI_SodaCollectionFindOne(coll, opt);
OCI_UInt64 n = OCI_SodaCollectionDocumentCount(coll, opt);
OCI_SodaOptionsFree(opt);
```

```cpp
SodaOptions opt(sdb);
opt.SetFilter("{\"name\":\"Jane\"}");            /* QBE filter */
SodaDocument jane = coll.FindOne(opt);
UInt64 n = coll.GetCount(opt);
```
:::

## Putting it together — the typical sequence

SODA is the document-store view of the same database:

1. **Get the SODA database** — `OCI_SodaDatabase` from a connection.
2. **Get or create a collection** — a document bucket backed by database storage.
3. **Create and insert documents** — `OCI_SodaDocument` wraps content and optional keys.
4. **Find them** — `Find` with QBE/key options, or the key-specific find (`FindOne(key)` in C++, `OCI_SodaCollectionFindOneByKey` in C).
5. **Fetch documents** — pull each owned `OCI_SodaDocument` from the cursor.

!!! tip "Storage and JSON"
    Collections are backed by database tables, but their table/column layout is
    controlled by SODA metadata and Oracle — inspect `GetMetadata` rather than
    assuming a particular backing-table shape. JSON content may be stored as
    text/binary JSON or as native JSON/OSON depending on versions and metadata.
    `GetText` abstracts that difference; `GetJson` requires a native JSON
    document descriptor and Oracle client 23.4+.

## Try it yourself

1. Insert 10 docs; `GetCount` them; `FindOne` by a QBE filter.
2. Insert with an explicit key argument and find it with the key overload /
   `OCI_SodaCollectionFindOneByKey`.
3. Use `GetCollectionNames` or `GetCollections` to list what is in your schema.

## Common pitfalls

- **Documents are owned** — in C, every document returned by
  `OCI_SodaDocumentCursorGetNext`, `OCI_SodaCollectionFindOne`, or
  `OCI_SodaCollectionFindOneByKey` needs `OCI_SodaDocumentFree`.
- **Forgetting `OCI_ConnectionCommit`** — document writes are transactional.
- **Dropping with pending writes** — `OCI_SodaCollectionDrop` does not implicitly
  commit; commit or roll back pending changes first or the drop can fail with ORA-40626.
- **`Insert` vs `Save`** — insert is for a new key; save upserts (inserts or replaces by key).

!!! tip "See it in a real application"
    `jsonstore` — a document-store CLI (`demo/apps/jsonstore/`) — collection management, insert/find/get/update/remove, QBE filters and pagination, all over the SODA family shown here. See the
    [demo applications appendix](945-appendix-demo-apps.md) for how to build and run it.

## Recap

- `SodaDatabase` → `SodaCollection` → `SodaDocument` + `SodaOptions` → `Find`/cursors — CRUD without SQL.
- Single-document insert refreshes server-assigned metadata in place; cursor results are owned documents in C.

**Next:** SODA advanced — bulk ops, indexes, data guide, the refresh flag.
