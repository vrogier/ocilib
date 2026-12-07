---
title: Row materialization — structs & tuples
navtitle: Row materialization
part: 3
level: intermediate
demos: [fetch_struct.c]
---

# Row materialization — structs & tuples

**Objectives** — by the end of this page you will be able to:

- recognize when a fixed SELECT list can be materialized instead of read column by column
- use C `OCI_ResultsetGetStruct()` with the correct struct layout and NULL indicators
- use C++ `Row::As<T...>()`, `Rows().As<T...>()`, and structured bindings
- understand the ownership and lifetime differences between the two models

## One concept, two implementations

Getter-based fetching treats a row as a sequence of independent columns. Row
materialization is the opposite point of view: the SELECT list has a fixed shape,
so one fetched row can become one structured value.

Both OCILIB APIs use **positional mapping**: the first selected column maps to the
first element of the shape, the second column to the second element, and so on.

| | C struct materialization | C++ tuple materialization |
|---|---|---|
| API | `OCI_ResultsetGetStruct(rs, &row, &ind)` | `row.As<T...>()`, `rs.Rows().As<T...>()` |
| Shape | C struct member order | template argument list |
| Result | memory written directly into your struct | a `std::tuple<T...>` returned by value |
| NULLs | separate indicator struct | `std::optional<T>` |
| Strings | `OCI_Char*` is borrowed row memory | `String` copies the text |
| Safety | no compile-time layout checking | compile-time typed elements |

They are parallel APIs designed for their respective languages. `Row::As()` is not
implemented through `OCI_ResultsetGetStruct()` and does not use C struct layout
rules.

## The same row shape in C and C++

Both examples use this fixed SELECT list:

```sql
select empno, ename, comm from employees order by empno
```

:::sample
```c
typedef struct employee_row_t
{
    OCI_Int32  empno;
    OCI_Char  *ename;
    OCI_Double comm;
} employee_row_t;

typedef struct employee_ind_t
{
    OCI_Boolean empno;
    OCI_Boolean ename;
    OCI_Boolean comm;
} employee_ind_t;

OCI_ResultsetSetStructNumericType(rs, 0, OCI_NUM_INT32);
OCI_ResultsetSetStructNumericType(rs, 2, OCI_NUM_DOUBLE);

while (OCI_ResultsetFetchNext(rs))
{
    employee_row_t employee;
    employee_ind_t ind;

    OCI_ResultsetGetStruct(rs, &employee, &ind);

    printf("%d %s", employee.empno, employee.ename);

    if (ind.comm)
    {
        printf(" comm=%.2f", employee.comm);
    }

    printf("\n");
}
```

```cpp
for (auto [empno, ename, comm] :
     rs.Rows().As<Int32, String, std::optional<Double>>())
{
    std::cout << empno << ' ' << ename;

    if (comm)
    {
        std::cout << " comm=" << *comm;
    }

    std::cout << '\n';
}
```
:::

The C struct and the C++ type list declare the same row shape:

```
empno : integer      ename : text      comm : nullable floating-point number
```

The important difference is where the shape lives. In C it is a memory-layout
contract that the compiler cannot compare with the SQL select list. In C++ it is
part of the type system.

## C: rows as native structs

In C, declare one struct whose members match the select list exactly and in the
same order. Member names do not matter; positions do.

For the example query:

```c
typedef struct employee_row_t
{
    OCI_Int32  empno;   /* column 0: empno */
    OCI_Char  *ename;   /* column 1: ename */
    OCI_Double comm;    /* column 2: comm  */
} employee_row_t;
```

Fetch first, then materialize the current row:

```c
employee_row_t employee;
employee_ind_t ind;

while (OCI_ResultsetFetchNext(rs))
{
    OCI_ResultsetGetStruct(rs, &employee, &ind);
    /* use employee and ind here */
}
```

`OCI_ResultsetGetStruct()` does not advance the cursor. It reads the row made
current by `OCI_ResultsetFetchNext()` or one of the scrollable fetch calls.

## Numeric members in the C struct

`NUMBER` is not one C type. The effective struct-mapping representation is the
type configured with `OCI_ResultsetSetStructNumericType()` when present,
otherwise the numeric subtype inferred from column metadata when OCILIB has one,
otherwise `OCI_Int64`. Because inferred metadata is not a stable application-level
contract, declare the representation explicitly before fetching:

```c
OCI_ResultsetSetStructNumericType(rs, 0, OCI_NUM_INT32);
OCI_ResultsetSetStructNumericType(rs, 2, OCI_NUM_DOUBLE);
```

The column index is 0-based. Do this for every numeric member so the C struct
layout does not depend on implicit inference.

Available mappings include `OCI_NUM_INT16`, `OCI_NUM_UINT16`, `OCI_NUM_INT32`,
`OCI_NUM_UINT32`, `OCI_NUM_INT64`, `OCI_NUM_UINT64`, `OCI_NUM_FLOAT`,
`OCI_NUM_DOUBLE`, and `OCI_NUM_NUMBER`.

## NULL indicators in C

The indicator struct has one `OCI_Boolean` member per column, in the same column
order:

```c
typedef struct employee_ind_t
{
    OCI_Boolean empno;
    OCI_Boolean ename;
    OCI_Boolean comm;
} employee_ind_t;
```

After `OCI_ResultsetGetStruct()`:

- `TRUE` means the corresponding column is **not NULL**;
- `FALSE` means it **is NULL**, and the value member must not be interpreted.

Member names are irrelevant here too — the indicator is processed as a sequence
of `OCI_Boolean` values. Always use an indicator when any selected column can be
NULL.

## C struct layout is a binary contract

OCILIB writes the members according to standard C sizes and alignment: fixed-size
numeric members by value and most non-numeric SQL types as pointers or handles.
The library cannot use reflection or member names to discover mistakes.

Therefore:

- member order must exactly match the select-list order;
- numeric member types must match the configured numeric mapping;
- do not use packed structs or compiler-specific layout pragmas;
- do not insert extra members before or between the mapped columns;
- a wrong layout can overwrite unrelated memory rather than fail cleanly.

For non-numeric columns, the expected member is usually a pointer or handle:
`OCI_Char*` for character columns, `OCI_Date*` for dates, `OCI_Timestamp*` for
timestamps, `OCI_Lob*` for LOBs, `OCI_Object*` for objects, and so on. These
pointers are borrowed row memory unless the type is independently owned and
documented otherwise. Copy anything that must outlive the current row.

!!! important "Do not confuse row structs with object structs"
    Despite the similar name, `OCI_ObjectGetStruct()` is a different API: it
    returns pointers to the underlying OCI/OTT object data and indicator
    structures. It does not copy object attributes into an application-defined
    row struct. Resultset struct mapping is purely positional: the SELECT list
    order is the contract.

## C++: rows as typed tuples

`rs.Rows().As<T...>()` adapts the row iterator so each iteration produces a
`std::tuple<T...>`:

```cpp
for (auto [empno, ename, comm] :
     rs.Rows().As<Int32, String, std::optional<Double>>())
{
    use(empno, ename, comm);
}
```

When you already have a `Row`, call `row.As<T...>()` instead:

```cpp
for (auto&& row : rs.Rows())
{
    auto [empno, ename, comm] =
        row.As<Int32, String, std::optional<Double>>();

    use(empno, ename, comm);
}
```

Rules to remember:

- Mapping starts at column index `0` and follows the template argument order.
- `auto [a, b, c]` is ordinary C++17 structured binding syntax over the tuple.
- The tuple is a value owned by your loop iteration. Unlike a `Row`, it does not
  become invalid on the next fetch.
- `std::optional<T>` is the NULL mapping: SQL NULL becomes `std::nullopt`.
- Without `std::optional`, there is no explicit NULL channel in the tuple
  element. Do not use a plain numeric type for a nullable numeric column unless
  you have constrained it `NOT NULL` or applied `NVL` in SQL.
- `String` copies character data. `StringView` avoids the copy but is borrowed
  row memory; use it only inside the current iteration.

The tuple type list is still a positional contract. The compiler checks the C++
types, but it cannot know whether the SQL select list order is correct.

## Choosing the right model

Use row materialization when:

- the SELECT list is fixed and application-controlled;
- row shape is part of the program design;
- you want compact C record processing or concise C++ structured bindings.

Prefer ordinary getters when:

- columns are discovered dynamically;
- the SELECT list can vary;
- you need explicit metadata-driven conversion;
- a C struct layout mistake would be difficult to diagnose in the surrounding code.

Avoid `select *` with either mechanism. A table definition can change underneath
the program; list the columns explicitly so the positional contract is visible in
SQL.

## Try it yourself

1. Select `empno, ename, sal` and materialize `sal` as a nullable value in both
   C and C++.
2. Deliberately remove one column from the SELECT list but keep the original C++
   struct or C++ type list. Observe why explicit SELECT lists matter.
3. In C, print `sizeof(employee_row_t)` and `offsetof()` for every member, then
   compare that layout with the configured numeric types.
4. In C++, compare `String` and `StringView` in a tuple and print each inside the
   loop. Which one is safe to store after the loop?

## Common pitfalls

- **Forgetting `OCI_ResultsetSetStructNumericType()` in C** — the effective
  numeric representation then depends on metadata inference or the `OCI_Int64`
  fallback, not necessarily on your member type.
- **Assuming every tuple element is a cursor view** — scalar and `String`
  elements are owned by the tuple. Explicitly borrowed types such as `StringView`
  still follow view lifetime rules.
- **Using plain `Double` for a nullable C++ column** — use
  `std::optional<Double>` or make the SQL expression non-nullable.
- **Reordering SQL without reordering the struct/type list** — the mapping is
  positional and neither API can detect the mismatch from names.
- **Keeping C string members after the next fetch** — they point into row memory.
  Copy them if they must survive.

## Recap

- Row materialization turns one fetched row into one structured value.
- C writes directly into user memory with `OCI_ResultsetGetStruct()`.
- C++ uses typed tuples: `Row::As<T...>()` or `Rows().As<T...>()`.
- Both are positional, but their safety and ownership models are different.
- They are parallel language-specific APIs, not a wrapper/wrapped pair.

**Next:** inspect column metadata when the row shape is not fixed at compile time.
