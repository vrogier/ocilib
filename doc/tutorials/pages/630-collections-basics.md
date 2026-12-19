---
title: Collections — VARRAY & nested tables
navtitle: Collections basics
part: 6
level: intermediate
demos: [collection.c, collection.cpp]
sql: collections.sql
---

# Collections — VARRAY & nested tables

**Objectives** — by the end of this page you will be able to:

- create and fill collections
- bind/fetch collection columns
- get sizes, max sizes and element handles

## The collection and the element

Oracle has two collection flavors: bounded `VARRAY(n)` and unbounded nested tables (`table of …`).

On the client, the collection is the container — created *from* the collection's `TypeInfo` — and an element is a **slot for one value**: you create an element, fill it (scalar setters, or an object/collection for structured elements), and append it into the collection.

Elements pulled out of a collection are **borrowed** — the iterator even reuses a single internal element handle across steps; only `OCI_ElementCreate`d elements are ever freed. The collection itself is borrowed when fetched.

## Setup

```sql
create type product_t as object (code number, name varchar2(50));
create type product_varray_t as varray(10) of product_t;
create type t_names as table of varchar2(30);      -- nested table type
create table vendors (code number, products product_varray_t);
```

## Create & fill

:::sample
```c
OCI_TypeInfo *ti = OCI_TypeInfoGet(cn, OCI_TEXT("product_varray_t"), OCI_TIF_TYPE);
OCI_Collection *coll = OCI_CollectionCreate(ti);          /* element type from the TypeInfo */

OCI_Element *e = OCI_ElementCreate(ti);             /* a product_t element slot      */
OCI_Object *p = OCI_ElementGetObject(e);         /* object element → set attrs    */
OCI_ObjectSetInt32   (p, OCI_TEXT("CODE"), 123);
OCI_ObjectSetString(p, OCI_TEXT("NAME"), OCI_TEXT("usb key"));
OCI_CollectionAppend(coll, e);
OCI_ElementFree(e);

OCI_StatementPrepare(st, OCI_TEXT("insert into vendors values(1, :c)"));
OCI_StatementBindCollection(st, OCI_TEXT(":c"), coll, OCI_BDM_IN);
OCI_StatementExecutePrepared(st);
```

```cpp
TypeInfo ti(con, "product_varray_t", TypeInfo::Type);
Collection<Object> coll(ti);                  /* element type from the TypeInfo */

Object p(TypeInfo(con, "product_t", TypeInfo::Type));  /* the element value itself */
p.Set<int>   ("CODE", 123);
p.Set<String>("NAME", "usb key");
coll.Append(p);                               /* Append takes the T value — no element slot */

st.Prepare("insert into vendors values(1, :c)");
st.Bind(":c", coll);
st.ExecutePrepared();
```
:::

Scalar collections (`table of varchar2`) are simpler — set the element's scalar:

:::sample
```c
OCI_ElementSetString(e, OCI_TEXT("hello"));
OCI_CollectionAppend(coll, e);
```

```cpp
coll.Append(String("hello"));               /* scalar collections append values directly */
```
:::

## Inspecting

| C function | C++ method | Meaning |
|------------|------------|---------|
| `OCI_CollectionGetSize` | `GetSize()` | current element count |
| `OCI_CollectionGetMax` | `GetMax()` | capacity (VARRAY bound; 0 = unbounded) |
| `OCI_CollectionGetCount` | `GetCount()` | same as size for most cases |
| `OCI_CollectionGetType` | `GetType()` | element/collection type info |
| `OCI_CollectionGetTypeInfo` | `GetTypeInfo()` | describing TypeInfo |
| `OCI_CollectionGetElementByIndex` | `coll[i]` / `Get(i)` | element at index `i` (0-based) |
| `OCI_CollectionSetElementByIndex` | `Set` | replace element `i` |
| `OCI_CollectionClear` | `Clear()` | empty it |
| `OCI_CollectionTrim` | `Truncate(n)` | drop trailing elements |
| `OCI_CollectionDeleteElementByIndex` | `Delete(i)` | remove element `i` |
| `OCI_CollectionCopy` | `Clone()` | copy collection content |
| `OCI_CollectionToText` | `ToString()` | debug dump |

## Fetching

:::sample
```c
OCI_Collection *c = OCI_ResultsetGetCollection(rs, 0);                 /* borrowed */
for (OCI_UInt32 i = 0; i < OCI_CollectionGetSize(c); ++i)
{
    OCI_Element *e = OCI_CollectionGetElementByIndex(c, i);   /* borrowed — do not free */
    printf("%s\n", OCI_ElementGetString(e));
}
```

```cpp
Collection<String> c = row.Get<Collection<String>>(0);   /* borrowed */
for (UInt32 i = 0; i < c.GetSize(); ++i)
{
    std::cout << c[i] << "\n";                    /* operator[] yields the T value */
}
```
:::

## The C++ way — typed `Collection<T>` and iterators

C++ wraps the collection in `Collection<T>` — typed on the element type so indexing
and iteration yield `T` directly, no element handle to free:

```cpp
Collection<String> names = row.Get<Collection<String>>(1);
for (auto &&n : names)                 /* CollectionIterator — range-for */
{
    std::cout << n << "\n";
}

Collection<Object> prods = row.Get<Collection<Object>>(2);
for (auto &&p : prods)
{
    std::cout << p.Get<int>("CODE") << "\n";
}
```

!!! warning "Object elements are volatile views — `Clone()` to keep them"
    For scalar element types (`int`, `double`, `String`, ...) `Get()`, `operator[]`
    and the iterator yield independent copies. For object element types (`Number`,
    `Date`, `Timestamp`, `Interval`, `Object`, `Vector`, `Json`, LOBs, `File`,
    `Reference`) they yield a **volatile view** that borrows memory owned by the
    collection: the view is valid only until the **next element access on the same
    collection** — reading any element, at any index, invalidates the previous one,
    which then silently reads wrong values:

    ```cpp
    Number a = coll.Get(0);   // a IS the view — no copy happens
    Number b = coll.Get(1);   // accessing another element invalidates a!
    // a now silently reads garbage or b's value

    Number x = coll.Get(0).Clone();   // stable snapshot — safe to retain
    Number y = coll.Get(1).Clone();
    ```

    Consume each element immediately inside the loop (the common case — perfectly
    fine), or `Clone()` the ones you need to keep. This mirrors the C rule "pulled
    elements are borrowed", but it is a bigger trap in C++ because the returned
    objects *look* like ordinary value types.

## Putting it together — the typical sequence

Collections are array-typed columns — VARRAYs and nested tables:

1. **Describe the collection type** — `OCI_TypeInfoGet` on the collection type
   itself.
2. **Create or fetch** — `OCI_CollectionCreate` for building, `Get<Collection<T>>`
   on a fetched column.
3. **Walk elements** — `OCI_CollectionGetCount`, `OCI_CollectionGetElementByIndex`
   per index, or an iterator for sequential traversal.
4. **Mutate** — `OCI_CollectionAppend`, `OCI_CollectionDeleteElementByIndex`,
   `OCI_CollectionSetElementByIndex` for writes; fetched
   collections are borrowed.
5. **Bind** — `OCI_StatementBindCollection` for passing a collection as a parameter.

!!! tip "Hints"
    elements pulled by index are borrowed — mutate them
    in place through the element setters; the iterator is the traversal
    idiom — walk it back with `OCI_IteratorGetPrev` or recreate it; and
    VARRAYs are bounded (max size in the type), nested tables aren't —
    `OCI_CollectionGetMax` reports the bound or 0 for unbounded.

## Try it yourself

1. Build a `table of varchar2` of employee names and insert it.
2. Fetch a `product_varray_t` column and print size vs max.
3. `Trim` the last two elements and re-insert.

## Common pitfalls

- **Element indexing** — 0-based, like everything OCILIB.
- **Freeing pulled elements** — only `OCI_ElementCreate`d elements are freed; iterator/index-pulled ones are borrowed (the iterator reuses one internal handle — freeing it corrupts the iteration).
- **Nested-table vs VARRAY max** — `GetMax` is 0 for unbounded nested tables.

## Recap

- `TypeInfo` → `OCI_CollectionCreate` → `OCI_ElementCreate`+fill → `OCI_CollectionAppend` → `OCI_StatementBindCollection`;
  fetched via `OCI_ResultsetGetCollection` + `OCI_CollectionGetElementByIndex`.

**Next:** iterating collections with `OCI_Iterator` and nested collections.
