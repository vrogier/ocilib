---
title: Mapping rows into C structs
part: 3
level: intermediate
demos: [fetch_struct.c]
---

# Mapping rows into C structs

**Objectives** — by the end of this page you will be able to:

- fetch a whole row into a C `struct` in one call with `OCI_ResultsetGetStruct`
- write the companion *indicator struct* that captures NULLs
- control how NUMBER columns map to C numeric types

## Concepts

Struct mapping is a **C-only** convenience (the C++ side has `Get<T>` instead): one
call copies the whole current row into *your* `struct`. Two companion structs do
the work:

1. **Row struct** — one member per result-set column, **in the same order as the
   SELECT list**. The mapping is purely positional: OCILIB walks your struct
   sequentially, computing each member's offset from the column types using standard
   C layout rules (member sizes + natural alignment padding). **Member names are
   irrelevant** — OCILIB never looks at them, only at order, types and layout. Member types:
   - character columns → `OCI_Char*` (a borrowed pointer — copy if you keep it)
   - numeric columns → the C type you declare via `OCI_ResultsetSetStructNumericType`
   - DATE/TIMESTAMP/LOB/OBJECT… → the matching `OCI_*` handle pointer
2. **Indicator struct** — one `OCI_Boolean` member per column, same order;
   `TRUE` = the value is NOT NULL. Technically optional (you may pass `NULL`),
   but without it a NULL column is indistinguishable from a real zero/empty value —
   pass it whenever the schema has nullable columns.

## Example — employee row → struct

```c
typedef struct
{
    OCI_Int32  empno;
    OCI_Char     *ename;          /* char* on MBCS builds — a borrowed pointer */
    OCI_Float  sal;
    OCI_Float  comm;
} employee_t;

typedef struct
{
    OCI_Boolean empno;
    OCI_Boolean ename;
    OCI_Boolean sal;
    OCI_Boolean comm;
} employee_ind_t;
```

```c
OCI_StatementExecute(st,
    OCI_TEXT("select empno, ename, sal, comm from employees order by empno"));
OCI_Resultset *rs = OCI_StatementGetResultset(st);

/* tell OCILIB how NUMBER maps to the C members */
OCI_ResultsetSetStructNumericType(rs, 0, OCI_NUM_INT32);   /* empno — 0-based indexes */
OCI_ResultsetSetStructNumericType(rs, 2, OCI_NUM_FLOAT);     /* sal   */
OCI_ResultsetSetStructNumericType(rs, 3, OCI_NUM_FLOAT);     /* comm  */
/* …or by name: OCI_ResultsetSetStructNumericTypeByName(rs, OCI_TEXT("SAL"), OCI_NUM_FLOAT); */

employee_t     e;
employee_ind_t ind;
while (OCI_ResultsetFetchNext(rs))
{
    OCI_ResultsetGetStruct(rs, &e, &ind);
    printf("%d %-10s %8.2f", e.empno, e.ename, e.sal);
    if (!ind.comm)            /* indicator FALSE → column was NULL */
    {
        printf("  (no comm)");
    }
    printf("\n");
}
```

## The `OCI_NUM_*` mapping flags

| Flag | struct member should be |
|------|------------------------|
| `OCI_NUM_INT16` / `OCI_NUM_UINT16` | `OCI_Int16` / `OCI_UInt16` |
| `OCI_NUM_INT32` / `OCI_NUM_UINT32` | `OCI_Int32` / `OCI_UInt32` |
| `OCI_NUM_INT64` / `OCI_NUM_UINT64` | `OCI_Int64` / `OCI_UInt64` |
| `OCI_NUM_FLOAT` / `OCI_NUM_DOUBLE` | `OCI_Float` / `OCI_Double` |
| `OCI_NUM_NUMBER` | `OCI_Number*` (exact decimal — see Part 2) |

Call `OCI_ResultsetSetStructNumericType` once per numeric column **before** the fetch loop.

!!! warning "The layout must match exactly"
    OCILIB reproduces standard C struct layout: it places each member at the offset
    the compiler would, based on the **column** types and natural alignment. If your
    member types don't match the expected mapping table exactly — wrong size, wrong
    order, missing member — every subsequent write lands at the wrong offset and
    **silently corrupts memory**. There is no type check possible at runtime; the
    struct is just a memory layout to the library.

## When to use it

- Fixed, known column shapes — one call per row instead of N getters.
- Not for dynamic SQL — the layout is compile-time.
- No direct C++ equivalent: `Row`/`Get<T>` is the idiomatic C++ way.

## Putting it together — the typical sequence

Struct mapping turns a row into a C struct — the workflow:

1. **Define the struct** to mirror the SELECT list — same member count, same
   order, exact mapping types.
2. **Declare the numeric mapping** — `OCI_ResultsetSetStructNumericType` per
   numeric column before the fetch loop (default is `OCI_Int64` otherwise).
3. **Call `OCI_ResultsetGetStruct(rs, &row, &ind)`** inside the fetch loop —
   OCILIB walks the struct positionally and fills each member.
4. **Check the indicator struct** — it tells you which fields came back NULL
   vs actually filled.

!!! tip "Hints"
    The struct must match column *order, count and types* — OCILIB can't verify
    your layout, it just walks memory with C alignment rules; member *names* mean
    nothing — position is everything; `GetStruct` is C-only because C++ uses
    `Get<T>` + a struct constructor instead — don't look for a `GetStruct` method
    on `Resultset`; and indicator variables matter most when the schema has nullable
    columns — `GetStruct` without indicators can't tell a real zero from a NULL.

## Try it yourself

1. Add `hiredate` (`OCI_Date*`) and `job` (`OCI_Char*`) to the struct and re-run.
2. Drop the `OCI_ResultsetSetStructNumericType` call for `sal` and watch the mismatch error —
   that's the API telling you it needs the hint.

## Common pitfalls

- **Dangling `ename` pointers** — string members point into the row buffer; copy with
  your string function if you store them.
- **Skipping the indicator struct** — legal, but NULL numerics then read as real
  zeros and NULL strings as null pointers, indistinguishable from real values.
- **Wrong member count, order or types** — members are positional: every column needs
  its struct member **in SELECT order** with the exact expected type. Padding differs
  per type mix — get it wrong and the write offsets shift silently.

## Recap

- `OCI_ResultsetGetStruct(rs, &row, &ind)` + `OCI_ResultsetSetStructNumericType` = row → struct.
- Indicator struct reports NULLs; string members are borrowed pointers.

**Next:** column metadata — `OCI_Column` attributes for building generic tools.
