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

## Multiple keys

`OCI_SodaOptionsSetKeys` / `SodaOptions::SetKeys` passes the key list to the
Oracle client in a single operation through the native `OCISodaOperKeysSet`
call. Consuming operations then execute server-side in one round trip, however
many keys the list holds:

- `Find` returns a server-side cursor over all documents whose key is in the
  list
- `DocumentCount` / `GetCount` counts matching documents server-side
- `Remove` removes all matching documents in one operation

Oracle does not support replace operations with a key list: replace requires a
single key, and attempting a multi-key replace fails with an Oracle error
(`ORA-40734`).

Setting a single key with `SetKey` overrides a previously set key list, and
setting a key list overrides a previously set single key. Passing an empty key
list clears the key list, returning the options object to unrestricted
operation. The public API documents `SetKeys` as requiring Oracle client 18.3+.

!!! warning "Wide builds: multi-key operations are unavailable"

    The underlying `OCISodaOperKeysSet` OCI call crashes inside the Oracle client
    library itself when the OCI environment is UTF-16 — that is, in wide/Unicode
    builds of OCILIB (`OCI_CHARSET_WIDE`) — on all tested client versions (21c to
    23ai). This is an Oracle client defect, not an OCILIB bug: Oracle's own drivers
    never hit it because they only run UTF-8 client environments. There is no
    workaround OCILIB can apply. In wide builds, do not use key lists; restrict
    operations to single keys (`SetKey`, `FindOneByKey`, `RemoveOneByKey`) or QBE
    filters. MBCS builds are unaffected.

## Performance and round trips

SODA objects are client-side handles, but the operations themselves are database
operations. The round-trip shape depends on which operation you choose:

- `InsertMany` uses Oracle's bulk-insert call and is the right choice for batches;
  looping over single-document `Insert` calls costs one insert operation per
  document.
- `refresh=true` uses insert-and-get/bulk-insert-and-get behavior. It avoids a
  separate read-back when you need generated keys, versions or timestamps, at
  the cost of returning that metadata with the write.
- A `Find` without a key list is a server-side cursor. `SetFetchArraySize`
  controls how many documents Oracle returns per fetch batch, trading memory and
  per-row latency against the number of fetch round-trips.
- Key lists are resolved server-side in a single operation: a multi-key `Find`,
  `DocumentCount` or `Remove` costs one round trip regardless of how many keys
  the list holds. Replace operations do not accept key lists at all — Oracle
  restricts replace to a single key.

Key lists are therefore the natural way to target a known set of documents.
If the selection can be expressed as one QBE filter, both forms are a single
server-side query; choose whichever expresses the selection more directly.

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

!!! warning "Wide builds: index operations are unavailable"

    The underlying `OCISodaIndexCreate`, `OCISodaIndexList` and `OCISodaIndexDrop`
    OCI calls fail inside the Oracle client library itself when the OCI environment
    is UTF-16 — that is, in wide/Unicode builds of OCILIB (`OCI_CHARSET_WIDE`) —
    on all tested client versions (23.6 to 23.26). `CreateIndex` and `ListIndexes`
    return errors (ORA-40671, OCI-22303); `DropIndex` **crashes the process**.
    This is an Oracle client defect, not an OCILIB bug: correct UTF-16 input is
    mishandled inside the client library (the index paths fail to resolve the
    collection name internally), and Oracle's own drivers never hit it because
    they only run UTF-8 client environments. There is no workaround OCILIB can
    apply. In wide builds, do not use the index management API. MBCS builds are
    unaffected.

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
- `OCI_SodaDatabaseGetCollectionNames` / `GetCollectionNames` — snapshot list of names; in C it is an `OCI_StringList` handle: inspect it with `OCI_StringListGetCount`/`OCI_StringListGetItem` and free it with `OCI_StringListFree`
- `OCI_SodaDatabaseGetCollections` / `GetCollections` — cursor over collection handles; in C, each returned collection and the cursor itself are owned by the caller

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

!!! tip "See it in a real application"
    `jsonstore` — a document-store CLI (`demo/apps/jsonstore/`) — compare its keyed access, `--filter` QBE handling and `--limit`/`--skip` pagination with the advanced operations of this page. See the
    [demo applications appendix](appendix-demo-apps.html) for how to build and run it.

## Recap

- Bulk `refresh`, replace/remove, `SodaOptions` (filter/limit/skip/lock/hint/keys/version), index management, and data guides complete the SODA surface.
- Multi-key operations are correct but internally iterated by OCILIB; index/data-guide and client-version caveats matter.

**Next:** the capstone — pulling the whole API together.
