---
title: Describing schema objects — OCI_TypeInfo
navtitle: Describing schema objects
part: 6
level: intermediate
demos: [desc.c, meta.c]
---

# Describing schema objects — the `TypeInfo` descriptor

**Objectives** — by the end of this page you will be able to:

- describe tables, views and object types server-side
- walk `TypeInfo` metadata: name, kind, columns, super type
- use it as the factory key for objects, collections and REFs

## The TypeInfo

A `TypeInfo` is a **server-side description** of a schema object — the same info `describe` gives you in SQL*Plus.

It does double duty: pure introspection, and as the *type descriptor* every object-API constructor needs — objects, collections, REFs and collection elements are all created *from* a TypeInfo, not from a connection directly.

!!! note "TypeInfo ownership"
    `OCI_TypeInfoGet` returns a **borrowed** handle from the connection metadata
    cache. `OCI_TypeInfoFree` is deprecated and does nothing; TypeInfo handles
    remain valid until their connection is freed.

:::sample
```c
OCI_TypeInfo *ti = OCI_TypeInfoGet(cn, OCI_TEXT("employees"), OCI_TIF_TABLE);
/* … use it — borrowed from the connection cache; no free … */
```

```cpp
TypeInfo ti(con, "employees", TypeInfo::Table);
```
:::

## Kinds — what to describe

| C enum | C++ enum | Describes |
|--------|----------|-----------|
| `OCI_TIF_TABLE` | `TypeInfo::Table` | a table — columns via `GetColumn{,Count}` |
| `OCI_TIF_VIEW` | `TypeInfo::View` | a view |
| `OCI_TIF_TYPE` | `TypeInfo::Type` | an object/collection type — attributes become column descriptors |

## The metadata surface

| C function | C++ method | Returns |
|------------|------------|---------|
| `OCI_TypeInfoGetName` | `GetName()` | object/type name |
| `OCI_TypeInfoGetType` | `GetType()` | kind detail (varies by kind flag) |
| `OCI_TypeInfoGetColumnCount` | `GetColumnCount()` | number of columns/attributes |
| `OCI_TypeInfoGetColumn` | `GetColumn(i)` | column descriptor by 0-based index — see [column metadata](column-metadata.html) |
| `OCI_TypeInfoGetColumnByName` | `GetColumn(name)` | column descriptor by case-insensitive name |
| `OCI_TypeInfoGetColumnIndex` | `GetColumnIndex(name)` | 0-based column index, `-1` when absent |
| `OCI_TypeInfoGetSuperType` | `GetSuperType()` | parent type for inherited types |
| `OCI_TypeInfoIsFinalType` | `IsFinalType()` | whether the type can be extended |
| `OCI_TypeInfoGetConnection` | `GetConnection()` | owning connection |

## Describe a table

:::sample
```c
OCI_TypeInfo *ti = OCI_TypeInfoGet(cn, OCI_TEXT("employees"), OCI_TIF_TABLE);
printf("%s has %u columns\n",
       OCI_TypeInfoGetName(ti), OCI_TypeInfoGetColumnCount(ti));

for (OCI_UInt32 i = 0; i < OCI_TypeInfoGetColumnCount(ti); ++i)
{
    OCI_Column *col = OCI_TypeInfoGetColumn(ti, i);
    printf("  %-12s %s\n", OCI_ColumnGetName(col), OCI_ColumnGetSqlType(col));
}
/* ti and col are borrowed — nothing to free */
```

```cpp
TypeInfo ti(con, "employees", TypeInfo::Table);
std::cout << ti.GetName() << " has " << ti.GetColumnCount() << " columns\n";

for (UInt32 i = 0; i < ti.GetColumnCount(); ++i)
{
    Column col = ti.GetColumn(i);
    std::cout << "  " << col.GetName() << " " << col.GetSQLType() << "\n";
}
```
:::

## TypeInfo as factory input

:::sample
```c
OCI_TypeInfo *tt = OCI_TypeInfoGet(cn, OCI_TEXT("t_vendor"), OCI_TIF_TYPE);
OCI_Object *obj = OCI_ObjectCreate(tt);      /* new t_vendor instance */
/* tt is borrowed from the connection cache — do not free it */
```

```cpp
TypeInfo tt(con, "t_vendor", TypeInfo::Type);
Object obj(tt);                              /* new t_vendor instance */
```
:::

## Putting it together — the typical sequence

Schema describe is the dictionary-introspection entry point:

1. **Call `OCI_TypeInfoGet(con, name, kind)`** — table, view or object type.
   (`OCI_StatementDescribe` is a different call — it describes a statement's
   result set, not schema objects.)
2. **Receive the `OCI_TypeInfo`** — the dictionary-level description.
3. **Walk it** — `TypeInfoGet*` gives column/type lists, `ColumnCount`,
   per-attribute info.
4. **Use it to drive code** — describe-once, generate or adapt at runtime.

!!! tip "Hints"
    `TypeInfoGet` results are cached per-connection — the second describe
    of the same object is cheap; fully-qualify with `schema.object` when the
    object isn't in your schema — unqualified misses are silent; and describe a
    *type* (`OCI_TIF_TYPE`) when you want the UDT layout, a *table* (`OCI_TIF_TABLE`)
    when you want the column list — easy to mix up.

## Try it yourself

1. Describe `employees` and `departments` — compare with `describe` in SQL*Plus.
2. Describe an object type (`create type t_point as object(x number, y number)`)
   and print its attribute list.
3. Walk `GetSuperType` on a type created `under` another.

## Common pitfalls

- **`Type` kind on a table** — returns NULL; match the kind flag to the object.
- **Trying to free the handle** — `TypeInfo` is borrowed from the connection metadata cache; `OCI_TypeInfoFree` is deprecated and does nothing.
- **Off-by-one on columns** — `GetColumn` indexes are **0-based** (`0..count-1`), like all OCILIB indexes.

!!! tip "See it in a real application"
    `schemadiff` — a schema comparison utility (`demo/apps/schemadiff/`) — applies `OCI_TypeInfo` metadata introspection and `user_*` view queries across two simultaneous connections to produce a column-level diff report. See the
    [demo applications appendix](945-appendix-demo-apps.md) for how to build and run it.

## Recap

- TypeInfo = schema describe + the key that creates objects, collections, REFs and
  elements.

**Next:** objects — create them from a TypeInfo and fill their attributes.
