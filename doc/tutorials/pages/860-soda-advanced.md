---
title: SODA — advanced operations
navtitle: SODA advanced
part: 9
level: advanced
oracle: "18"
---

# SODA — advanced operations

**Objectives** — by the end of this page you will be able to:

- bulk insert and use the `refresh` flag for server-assigned attributes
- replace/remove documents by key and drive finds with `OCI_SodaOptions`
- manage indexes and read a data guide when one has been created
- apply the version-specific and wide-build caveats correctly

## Bulk & the refresh flag

Single-document insert is already insert-and-get: `OCI_SodaCollectionInsertDocument`
and `SodaCollection::Insert` refresh the document in place and therefore have
no refresh argument. The refresh flag belongs to **bulk insert**, **save**, and
**replace** operations. When TRUE, the server-assigned attributes (key, version,
created-on, last-modified) are copied back into each supplied document handle:

:::sample
```c
OCI_SodaDocument *docs[3] = { d1, d2, d3 };
OCI_SodaCollectionInsertMany(coll, docs, 3, TRUE);     /* d1..d3 now carry keys+versions */
```

```cpp
std::vector<SodaDocument> docs{ d1, d2, d3 };
coll.InsertMany(docs, true);                     /* document handles now carry keys+versions */
```
:::

`Save` upserts: it replaces when the document key already exists and inserts
otherwise. `ReplaceOne` / `ReplaceOneByKey` only target an existing document.
In C these replace calls return whether a document was replaced; the C++
methods are `void`, so use `refresh=true` and inspect the document metadata, or
find/read back the key, when you need that information.

## Multiple keys are emulated

`OCI_SodaOptionsSetKeys` / `SodaOptions::SetKeys` caches the key list in OCILIB.
Because Oracle's native multi-key option call is unreliable in the clients
tested by OCILIB, consuming operations iterate the keys internally rather than
using a server-side multi-key fast path:

- `Find` performs one find per key and materializes the matching documents into
  the returned cursor
- `DocumentCount` / `GetCount` sums per-key counts
- `Remove` removes per key and aggregates the optional removed-count
- `ReplaceOne` tries keys until one replacement succeeds

Setting a single key with `SetKey` clears a previously cached key list. When a
key list is present, the consuming operation sets each cached key in turn before
executing. The public API documents `SetKeys` as requiring Oracle client 18.3+.

## Finds with options

:::sample
```c
OCI_SodaOptions *opt = OCI_SodaOptionsCreate(sdb);
OCI_SodaOptionsSetFilter(opt, OCI_TEXT("{\"age\":{\"$gt\":30}}"));
OCI_SodaOptionsSetLimit (opt, 10);
OCI_SodaOptionsSetSkip  (opt, 20);
OCI_SodaOptionsSetHint  (opt, OCI_TEXT("MONITOR"));
OCI_SodaOptionsSetLock  (opt, TRUE);            /* SELECT FOR UPDATE semantics */
OCI_SodaDocumentCursor *cur = OCI_SodaCollectionFind(coll, opt);
```

```cpp
SodaOptions opt(sdb);
opt.SetFilter("{\"age\":{\"$gt\":30}}");
opt.SetLimit(10);
opt.SetSkip(20);
opt.SetHint("MONITOR");
opt.SetLock(true);                              /* SELECT FOR UPDATE semantics */
for (auto &&doc : coll.Find(opt))
{
    std::cout << doc.GetText() << "\n";
}
```
:::

`SetVersion` supplies the version used by versioned replace/remove/find
operations — the optimistic-concurrency check. `SetFetchArraySize` controls how
many documents a find cursor retrieves per server round-trip. `SetHint` is only
available on client 19.11+ or 21.3+ (it is unavailable on 18.x and on 21.1-21.2).

## Indexes

A SODA index specification is JSON passed through to Oracle. For a B-tree index
on a scalar field:

:::sample
```c
OCI_SodaCollectionCreateIndex(coll,
    OCI_TEXT("{\"name\":\"ix_age\",\"fields\":[{\"path\":\"age\",\"datatype\":\"number\"}]}"));

OCI_UInt32 n = 0;
OCI_Char **names = OCI_SodaCollectionListIndexes(coll, &n);
/* use names[0..n-1], then release the library-allocated array */
OCI_SodaCollectionFreeIndexNames(coll, names, n);

OCI_SodaCollectionDropIndex(coll, OCI_TEXT("ix_age"));
```

```cpp
coll.CreateIndex("{\"name\":\"ix_age\",\"fields\":[{\"path\":\"age\",\"datatype\":\"number\"}]}");
std::vector<String> names = coll.ListIndexes();
coll.DropIndex("ix_age");
```
:::

Index creation and dropping use Oracle's atomic-commit mode in OCILIB; unlike
document operations, they commit as atomic index operations.

## Data guide

`GetDataGuide` does not infer a schema on demand. It returns the persistent JSON
data guide only when the collection has a JSON search index with data-guide
support; otherwise it returns NULL/a null wrapper. A data-guide-only search
index can be requested with a specification such as:

```json
{"name":"dg_employees","dataguide":"on","search_on":"none"}
```

Then read the returned document — and free it in C:

:::sample
```c
OCI_SodaDocument *guide = OCI_SodaCollectionGetDataGuide(coll);
if (guide)
{
    printf("%s\n", OCI_SodaDocumentGetText(guide));
    OCI_SodaDocumentFree(guide);
}
```

```cpp
SodaDocument guide = coll.GetDataGuide();
if (guide)
{
    std::cout << guide.GetText() << "\n";
}
```
:::

!!! warning "Wide build caveat"
    `OCI_SodaCollectionCreateIndex`, `OCI_SodaCollectionDropIndex`, and
    `OCI_SodaCollectionListIndexes` fail **inside the Oracle client** under
    `OCI_CHARSET_WIDE` (verified on 23ai; drop can even crash the process).
    MBCS builds are unaffected. This is an Oracle client bug, not an OCILIB bug.

## Collection administration

- `OCI_SodaCollectionTruncate` / `Truncate` — remove all documents; requires Oracle client 20.1+
- `OCI_SodaCollectionDrop` / `Drop` — drop the collection; it does not implicitly commit, so commit or roll back pending document changes first or ORA-40626 can result
- `OCI_SodaCollectionGetMetadata` / `GetMetadata` — creation metadata descriptor
- `OCI_SodaCollectionIsMapped` / `IsMapped` — whether the collection is a mapped collection; requires Oracle client 23.4+
- `OCI_SodaDatabaseGetCollectionNames` / `GetCollectionNames` — snapshot array of names; in C, free it with `OCI_SodaDatabaseFreeCollectionNames`
- `OCI_SodaDatabaseGetCollections` / `GetCollections` — cursor over collection handles; in C, each returned collection and the cursor itself are caller-owned

## Putting it together — the typical sequence

Advanced SODA adds query-by-example, bulk operations, and indexes:

1. **QBE** — `OCI_SodaCollectionFind` with a JSON filter specification, not SQL.
2. **Bulk insert** — `OCI_SodaCollectionInsertMany` for batches, optionally refreshing keys/versions in place.
3. **Indexes** — create/drop/list indexes with JSON index specifications.
4. **Data guide** — create data-guide support first, then read the guide document with `GetDataGuide`.

!!! tip "Hints"
    QBE filters are JSON documents — `{"field": {"$eq": value}}` syntax, not
    WHERE clauses. Index management commits atomically in OCILIB; document CRUD
    remains part of the connection transaction. `GetDataGuide` returns an owned
    `OCI_SodaDocument` in C, not a schema object you can use after freeing it.

## Try it yourself

1. `InsertMany` 100 docs with refresh; verify each inserted document's key without re-reading.
2. Call `ReplaceOneByKey` with `refresh=true` and check that `GetVersion` changed.
3. Create an index on `age`, run a filtered find, then drop the index.
4. Create a data-guide-enabled search index, insert differently shaped documents, and inspect the guide.

## Recap

- Bulk `refresh`, replace/remove, `SodaOptions` (filter/limit/skip/lock/hint/keys/version), index management, and data guides complete the SODA surface.
- Multi-key operations are correct but internally iterated by OCILIB; index/data-guide and client-version caveats matter.

**Next:** the capstone — pulling the whole API together.
