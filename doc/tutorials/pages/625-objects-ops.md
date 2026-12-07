---
title: Object ops — assign, compare, inheritance
navtitle: Object operations
part: 6
level: advanced
demos: [super_types.c, super_types.cpp]
sql: suber_types.sql
---

# Object ops — assign, compare, inheritance

**Objectives** — by the end of this page you will be able to:

- copy and compare objects
- work with type hierarchies (`under`, `not final`)
- use `GetReference` and `ObjectToText` for identity and debugging

## Copy & compare

Copying replicates object content deeply — nested objects and collections included — subject to the LOB and REF caveats in [copying and cloning](copy-clone.html):

:::sample
```c
OCI_Object *copy = OCI_ObjectCreate(OCI_ObjectGetTypeInfo(obj));
OCI_ObjectCopy(copy, obj);          /* copy object content              */
```

```cpp
Object copy = obj.Clone();             /* explicit copy of object content  */
```
:::

`OCI_ObjectGetStruct` is a low-level escape hatch: it returns pointers to the underlying OCI/OTT object and indicator structures rather than copying attributes into an application-defined struct. Prefer the typed attribute accessors unless you deliberately interoperate with raw OCI object memory.

Per-attribute `IsNull` checks are the compare primitive.

## Self references

A fetched object's **self-REF** is what you'd bind into a `REF` column elsewhere —
the link between object values and object identity covered in [REFs](refs.html):

:::sample
```c
OCI_Reference *self = OCI_ReferenceCreate(OCI_ObjectGetTypeInfo(obj));
OCI_ObjectGetSelfReference(obj, self);   /* a REF pointing at obj */
```

```cpp
Reference self = obj.GetReference();
```
:::

## Inheritance — super types

```sql
create type t_person as object (name varchar2(30)) not final;
create type t_employee under t_person (empno number, salary number);
```

The chain is inspectable through the TypeInfo:

:::sample
```c
OCI_TypeInfo *ti  = OCI_TypeInfoGet(cn, OCI_TEXT("t_employee"), OCI_TIF_TYPE);
OCI_TypeInfo *sup = OCI_TypeInfoGetSuperType(ti);            /* → t_person   */
OCI_Boolean final = OCI_TypeInfoIsFinalType(ti);             /* FALSE here   */
```

```cpp
TypeInfo sup = obj.GetTypeInfo().GetSuperType();             /* → t_person   */
bool final   = obj.GetTypeInfo().IsFinalType();
```
:::

Fetched subtype objects carry **all** attributes (own + inherited) — attribute
getters read `NAME` on a `t_employee` because it's inherited from `t_person`. The
demos `super_types.c`/`suber_types.sql` build a full hierarchy to play with.

## Debugging

`ToText` renders the whole nested structure — the single most useful call when
learning this API:

:::sample
```c
OCI_Char buf[4096];
OCI_Size len = sizeof(buf) / sizeof(buf[0]);
OCI_ObjectToText(obj, buf, &len);    /* "t_sale(1, 'x', t_vendor(134,…))" */
printf("%s\n", buf);
```

```cpp
std::cout << obj.ToString() << "\n";
```
:::

## Putting it together — the typical sequence

Object operations beyond plain get/set:

1. **`ObjectAssign`** — copy one object's state into another.
2. **`ObjectGetType`** — which TypeInfo backs this instance.
3. **`ObjectGetSelfReference`** — mint a `REF` pointing at this object, for
   binding into REF columns.
4. **`ObjectIsNull`** — NULL objects are legal column values too.

!!! tip "Hints"
    `GetSelfReference` fills a `OCI_Reference` you created first — caller
    provides the output handle; assigning copies *values*, not identity — two
    objects, one REF each; and a NULL object attribute reads as
    `IsAttributeNull` TRUE — distinguish from a zeroed attribute, which is a real
    value.

## Try it yourself

1. Assign one sale to another handle, change an attr on the copy, verify the
   original is untouched.
2. Build the `t_person`/`t_employee` hierarchy; describe `t_employee` and confirm
   `NAME` appears via `GetSuperType`.
3. `ObjectToText` a deeply nested object and compare with the describe tree.

## Common pitfalls

- **Assuming shallow copy** — object copying replicates structured content; see the LOB/REF caveats in [copying and cloning](copy-clone.html).
- **`GetReference` on un-fetched objects** — a created-not-yet-inserted object has no
  persistent REF.
- **Subtype attr not found** — inherited attrs are fetched through the *declared*
  column type; check `GetSuperType` when an attr looks missing.

## Recap

- `Assign`/`Clone()` copies object content; `GetReference` yields the REF; `GetSuperType`/`IsFinalType`
  walk inheritance; `ToText` dumps everything.

**Next:** collections — VARRAYs and nested tables.
