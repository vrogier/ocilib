---
title: Collections — OCI_Iterator, element types & nesting
navtitle: Collections advanced
part: 6
level: advanced
---

# Collections — iterators, element types & nesting

**Objectives** — by the end of this page you will be able to:

- iterate collections forward/backward with the iterator object
- use the full element get/set matrix (same types as objects)
- handle collections of objects and nested collections
- read and write string-keyed associative arrays (IBVC)

## The iterator — the traversal handle

The iterator is a cursor over a collection — the idiomatic traversal: no index
arithmetic, works for varrays and nested tables alike:

:::sample
```c
OCI_Iterator *it = OCI_IteratorCreate(coll);
OCI_Element *e  = OCI_IteratorGetNext(it);          /* NULL when done */
while (e)
{
    /* read e */
    e = OCI_IteratorGetNext(it);
}
OCI_IteratorFree(it);
```

```cpp
for (auto &&e : coll)                        /* CollectionIterator */
{
    /* read e */
}
```
:::

| C function | C++ method | Purpose |
|------------|------------|---------|
| `OCI_IteratorCreate` | `CollectionIterator` / `begin()` | traversal handle |
| `OCI_IteratorGetNext` | `it++` | next element (NULL/end at done) |
| `OCI_IteratorGetPrev` | `it--` | previous element |
| `OCI_IteratorGetCurrent` | `*it` | current element again |
| `OCI_IteratorFree` | — (RAII) | release |

## The element — the same matrix as objects

The element slot supports the identical get/set family as objects (one per SQL
type — in C++ the typed `Get<T>`/`Set` accessors dispatch on the element type):

| Get | Set | For |
|-----|-----|-----|
| `OCI_ElementGetInt16/UInt16/Int32/UInt32/Int64/UInt64/Float/Double` | `OCI_ElementSet…` | numerics |
| `OCI_ElementGetBoolean` | `OCI_ElementSetBoolean` | booleans |
| `OCI_ElementGetString` / `OCI_ElementGetRaw`+`OCI_ElementGetRawSize` | `OCI_ElementSetString`/`OCI_ElementSetRaw` | text/binary |
| `OCI_ElementGetDate` / `…GetTimestamp` / `…GetInterval` / `…GetNumber` | `OCI_ElementSet…` | temporals/decimal |
| `OCI_ElementGetLob` / `OCI_ElementGetFile` | `OCI_ElementSetLob` / `OCI_ElementSetFile` | large data |
| `OCI_ElementGetObject` | `OCI_ElementSetObject` | object elements |
| `OCI_ElementGetCollection` | `OCI_ElementSetCollection` | **nested collections** |
| `OCI_ElementGetReference` | `OCI_ElementSetReference` | REF elements |
| `OCI_ElementIsNull` | `OCI_ElementSetNull` | NULL elements |

:::sample
```c
/* nested collection: a coll inside a coll element */
OCI_Collection *inner = OCI_ElementGetCollection(e);        /* e is element of the outer coll */
```

```cpp
/* nested collection: a coll inside a coll element */
auto inner = outer[i];                        /* Collection<X> element — indexing yields it directly */
```
:::

## Binding collections to PL/SQL & SQL

- The collection bind (`OCI_StatementBindCollection` / `Bind(":c", coll)`) passes a whole
  collection as one bind.
- The collection getter on a row (`OCI_ResultsetGetCollection` / `Get<Collection<T>>`)
  fetches collection columns.
- `ObjectSetColl` wires a collection-valued object attribute.

## String-keyed associative arrays — `INDEX BY VARCHAR2` (23ai)

PL/SQL associative arrays can be indexed by **strings** instead of integers:
`table of number index by varchar2(64)` is a key/value map living in a package
type. They cannot be column types — you reach them through packaged procedure
parameters, or build them client-side from the described type. The keyed access
API requires Oracle client **23.6 or later** — on older clients the keyed calls
raise a feature-not-available error (`GetKeyType()` itself works everywhere).

```sql
create or replace package rates_pkg as
    type rate_tab is table of number index by varchar2(64);
    procedure fill(p in out rate_tab);
end;
/
```

Describe the packaged type, create the collection, and keys become the access
path — membership tests, reads and writes by string key, key-ordered iteration:

| C function | C++ method | Purpose |
|------------|------------|---------|
| `OCI_CollectionGetKeyType` | `GetKeyType()` | `OCI_CKT_STRING` / `KeyTypeString` for IBVC (`…NUMBER` for integer index-by, `…UNKNOWN` for varrays/nested tables) |
| `OCI_CollectionKeyExists` | `KeyExists(key)` | membership test |
| `OCI_CollectionGetElementByKey` | `Get(key)` | read the value at a key |
| `OCI_CollectionSetElementByKey` | `Set(key, value)` | insert or update a key |
| `OCI_CollectionDeleteElementByKey` | `Delete(key)` | remove a key |
| — | `Keys()` | all keys, in lexical order |
| `OCI_IteratorGetCurrentKey` | — | key of the element under the iterator |
| `OCI_ElementIsNull` / `OCI_ElementSetNull` | `IsElementNull(key)` / `SetElementNull(key)` | NULL handling per key |

On the C side the keyed accessors are element-based, like the indexed ones:
`GetElementByKey` yields a borrowed element you read with the element getters,
and `SetElementByKey` copies a filled element into the key slot. The C++ side
dispatches on the collection's element type directly.

:::sample
```c
OCI_TypeInfo    *ti   = OCI_TypeInfoGet(con, OCI_TEXT("rates_pkg.rate_tab"), OCI_TIF_TYPE);
OCI_Collection  *coll = OCI_CollectionCreate(ti);
OCI_Element     *e    = OCI_ElementCreate(ti);

OCI_ElementSetInt32(e, 42);
OCI_CollectionSetElementByKey(coll, OCI_TEXT("answer"), e);   /* copies the value */

if (OCI_CollectionKeyExists(coll, OCI_TEXT("answer")))
{
    OCI_Element *found = OCI_CollectionGetElementByKey(coll, OCI_TEXT("answer"));  /* borrowed */
    printf("%i\n", OCI_ElementGetInt32(found));
}

OCI_ElementFree(e);
```

```cpp
TypeInfo ti(con, "rates_pkg.rate_tab", TypeInfo::Type);
Collection<int> coll(ti);

coll.Set("answer", 42);                    // insert or update in one call

if (coll.KeyExists("answer"))
{
    std::cout << coll.Get("answer") << "\n";
}

for (auto &key : coll.Keys())              // lexical order
{
    std::cout << key << " = " << coll.Get(key) << "\n";
}
```
:::

Iterating an IBVC collection yields its elements in key order, and
`OCI_IteratorGetCurrentKey` hands you the key of the element under the
iterator — the C++ `Keys()` vector is the direct equivalent when you need the
keys up front.

## Putting it together — the typical sequence

Advanced collection work adds ordering, trimming, and nested shapes:

1. **Replace in place** — `OCI_CollectionSetElementByIndex` overwrites the element
   at an index; there is no insert-and-shift call — positional changes go
   through PL/SQL or rebuild-and-append.
2. **Trim from the tail** — `OCI_CollectionTrim` removes the last N elements —
   nested-table style, since VARRAYs can't have holes.
3. **Iterate by value** — `OCI_CollectionGetElementByIndex` per index for reads,
   `OCI_CollectionSetElementByIndex` for writes.
4. **Nested collections** — an element can itself be a collection;
   `OCI_ElementGetCollection` on the pulled element returns the nested collection.

!!! tip "Hints"
    `OCI_CollectionDeleteElementByIndex` (nested tables) leaves holes —
    `OCI_CollectionTrim` doesn't; iterating holes returns NULL indicators —
    handle them or overwrite them with `OCI_CollectionSetElementByIndex`; and
    collections of objects use the same API — `OCI_CollectionGetElementByIndex` always
    returns an `OCI_Element*`; for object elements you then call `OCI_ElementGetObject`
    on it.

## Try it yourself

1. Iterate a varray forward then backward (`GetNext` → end, `GetPrev` → start).
2. Create `table of t_person` (object coll) and print each object's `NAME`.
3. Build `table of t_names` (coll of coll) — append inner colls as elements.

## Common pitfalls

- **Iterating past the end** — returns NULL/end, not an error; end your loop on it.
- **Freeing pulled elements** — elements pulled from a collection are borrowed and reused by subsequent access; do not free them.
- **Setting elem type mismatch** — a string setter on an object-element coll fails.

## Recap

- The iterator = clean traversal; the element mirrors the object accessor matrix;
  collections nest arbitrarily.

**Next:** REFs — pointers between objects.
