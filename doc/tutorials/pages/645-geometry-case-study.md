---
title: Case study — a nested object graph (geometry demo)
navtitle: Case study object graph
part: 6
level: advanced
demos: [geometry.c, geometry.cpp]
sql: geometry.sql
---

# Case study — a nested object graph (geometry demo)

**Objectives** — by the end of this page you will be able to:

- combine TypeInfo → Object → Coll → Elem → Ref on a real schema
- read a deeply nested object structure
- write one back as a single bind

## The schema (from `demo/samples/sql/geometry.sql`)

```sql
create type point_t as object (x number, y number);
create type points_t as varray(10) of point_t;
create type polygon_t as object (id number, name varchar2(30), points points_t);
create table shapes (id number, shape polygon_t);
```

Three layers: `shapes` row → `polygon_t` object → `points_t` varray → `point_t`
objects. Exactly the nesting the API was built for.

## Reading the graph

:::sample
```c
OCI_StatementExecute(st, OCI_TEXT("select shape from shapes"));
OCI_Resultset *rs = OCI_StatementGetResultset(st);
while (OCI_ResultsetFetchNext(rs))
{
    OCI_Object *poly = OCI_ResultsetGetObject(rs, 0);
    printf("polygon %d (%s):\n",
           OCI_ObjectGetInt32(poly, OCI_TEXT("ID")),
           OCI_ObjectGetString(poly, OCI_TEXT("NAME")));

    OCI_Collection *pts = OCI_ObjectGetColl(poly, OCI_TEXT("POINTS")); /* borrowed — cached in the parent object */
    OCI_Iterator *it  = OCI_IteratorCreate(pts);
    OCI_Element *e;
    while ((e = OCI_IteratorGetNext(it)))      /* borrowed — the iterator reuses ONE element handle */
    {
        OCI_Object *pt = OCI_ElementGetObject(e);                /* borrowed */
        printf("   (%d, %d)\n",
               OCI_ObjectGetInt32(pt, OCI_TEXT("X")),
               OCI_ObjectGetInt32(pt, OCI_TEXT("Y")));
        /* nothing to free here: poly, pts, pt and e are all owned by parents */
    }
    OCI_IteratorFree(it);   /* only the iterator itself is yours — you created it */
}
```

```cpp
st.Execute("select shape from shapes");
for (auto &&row : st.GetResultset().Rows())
{
    Object poly = row.Get<Object>(0);
    std::cout << "polygon " << poly.Get<int>("ID") << " ("
              << poly.Get<String>("NAME") << "):\n";

    Collection<Object> pts = poly.Get<Collection<Object>>("POINTS");
    for (auto &&pt : pts)                           /* iteration yields the Object values directly */
    {
        std::cout << "   (" << pt.Get<int>("X") << ", "
                  << pt.Get<int>("Y") << ")\n";
    }
}
```
:::

## Writing the graph

:::sample
```c
OCI_TypeInfo *ti = OCI_TypeInfoGet(cn, OCI_TEXT("polygon_t"), OCI_TIF_TYPE);
OCI_Object *poly = OCI_ObjectCreate(ti);
OCI_ObjectSetInt32(poly, OCI_TEXT("ID"), 1);
OCI_ObjectSetString(poly, OCI_TEXT("NAME"), OCI_TEXT("triangle"));

OCI_TypeInfo *cti = OCI_TypeInfoGet(cn, OCI_TEXT("points_t"), OCI_TIF_TYPE);
OCI_Collection *pts = OCI_CollectionCreate(cti);
/* append point_t elems built via OCI_ElementCreate + OCI_ElementGetObject + OCI_ObjectSetInt32 */
OCI_ObjectSetColl(poly, OCI_TEXT("POINTS"), pts);

OCI_StatementPrepare(st, OCI_TEXT("insert into shapes values(:i, :p)"));
OCI_StatementBindObject(st, OCI_TEXT(":p"), poly, OCI_BDM_IN);
OCI_StatementExecutePrepared(st);
```

```cpp
TypeInfo ti(con, "polygon_t", TypeInfo::Type);
Object poly(ti);
poly.Set<int>   ("ID", 1);
poly.Set<String>("NAME", "triangle");

TypeInfo cti(con, "points_t", TypeInfo::Type);
Collection<Object> pts(cti);
/* build point_t objects, fill their X/Y attrs, pts.Append(pt) per point */
poly.Set("POINTS", pts);

st.Prepare("insert into shapes values(:i, :p)");
st.Bind(":p", poly);
st.ExecutePrepared();
```
:::

## The takeaway pattern

```text
TypeInfo (describe) → OCI_ObjectCreate / OCI_CollectionCreate / OCI_ElementCreate
   → OCI_ObjectSet* / OCI_ElementSet* / OCI_CollectionAppend / OCI_ObjectSetColl
   → one OCI_StatementBindObject → one execute
```

And on the way back: `OCI_ResultsetGetObject` → `OCI_ObjectGetColl` → `OCI_IteratorGetNext` →
`OCI_ElementGetObject` → `OCI_ObjectGet*` — every one of those handles is borrowed
(resultset-, parent- or iterator-owned); only handles you `Create` are yours
to free.

## Putting it together — the typical sequence

The geometry case study shows the object API earning its keep:

1. **Describe `MDSYS.SDO_GEOMETRY`** — `TypeInfoGet` on the spatial type.
2. **Build the object** — `ObjectCreate` + `Set` attributes per field.
3. **Handle the nested types** — `SDO_POINT`, `SDO_ELEM_INFO_ARRAY` are
   objects/collections *inside* the outer object — `ObjectGetColl` reaches
   them.
4. **Bind into spatial queries** — `SDO_*` operators in SQL take the bound
   object directly.

!!! tip "Hints"
    `SDO_ELEM_INFO`/`SDO_ORDINATES` are VARRAYs of number — the collection
    API fills them, not `Set` on a flat struct; the SDO type is nested 3 deep —
    describe once, reuse the TypeInfos; and typed attribute accessors are the
    supported object walk — `OCI_ObjectGetStruct` is a low-level raw-OCI escape
    hatch, not a general-purpose object reader.

## Try it yourself

1. Extend `polygon_t` with a `REF` to a `materials` object table and deref it.
2. Re-implement the reader with `OCI_ObjectToText` — compare effort vs the walk.

## Recap

- Nested object graphs are just the same four primitives composed — the demo schema
  proves the whole API in one page.

**Next:** Checkpoint 5 — model departments/employees as objects and collections.
