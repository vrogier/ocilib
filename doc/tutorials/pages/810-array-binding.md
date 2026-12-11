---
title: Array binding — bulk DML
navtitle: Array binding
part: 8
level: intermediate
demos: [array.c, array.cpp]
---

# Array binding — bulk DML

**Objectives** — by the end of this page you will be able to:

- bind whole arrays to one placeholder
- size the batch before binding and shrink it before later executes
- find bad rows in a batch (error row info)

## Concepts

One array-bind call links an **array of host variables** to a single placeholder — one execute then performs the DML for *every* array element.

That's the classic "insert 10k rows in one round-trip" trick. The order matters: after preparing, set the **maximum** array size before registering the array binds. For regular DML array binds, the `nbelem` parameter is `0` — it is reserved for PL/SQL table binding.

:::sample
```c
#define N 1000
#define NAME_LEN 30

OCI_Int32  ids[N];
OCI_Char   names[N][NAME_LEN + 1];
OCI_Double sals[N];

OCI_StatementPrepare(st, OCI_TEXT("insert into employees(empno, ename, sal) values(:i, :e, :s)"));
OCI_StatementBindArraySetSize(st, N);                    /* maximum, before binding */
OCI_StatementBindInt32Array (st, OCI_TEXT(":i"), ids,                  0, OCI_BDM_IN);
OCI_StatementBindStringArray(st, OCI_TEXT(":e"), (OCI_Char *)names, NAME_LEN, 0, OCI_BDM_IN);
OCI_StatementBindDoubleArray(st, OCI_TEXT(":s"), sals,                 0, OCI_BDM_IN);

/* fill the first N elements of every array here */
OCI_StatementExecutePrepared(st);                        /* N insert attempts, one call */
printf("%llu rows\n", OCI_StatementGetAffectedRows(st));
```

```cpp
constexpr UInt32 N = 1000;
constexpr UInt32 NameLen = 30;

std::vector<Int32> ids(N);
std::vector<String>  names(N);
std::vector<Double>  sals(N);

st.Prepare("insert into employees(empno, ename, sal) values(:i, :e, :s)");
st.SetBindArraySize(N);                                  /* maximum, before binding */
st.Bind(":i", ids,   BindInfo::In);
st.Bind(":e", names, NameLen, BindInfo::In);
st.Bind(":s", sals,  BindInfo::In);

/* fill the first N elements of every vector here */
st.ExecutePrepared();                                    /* N insert attempts, one call */
```
:::

## The array-bind family

The exact C names follow the type: `OCI_StatementBindNumberArray`, `Int16Array`, `UInt16Array`, `Int32Array`, `UInt32Array`, `Int64Array`, `UInt64Array`, `FloatArray`, `DoubleArray`, `BooleanArray`, `StringArray`, `RawArray`, `DateArray`, `TimestampArray`, `IntervalArray`, `JsonArray`, `LobArray`, `FileArray`, `ObjectArray`, `VectorArray`, `CollectionArray`, and `ReferenceArray`.

`OCI_StatementBindBooleanArray` is the exception to the batch model described above: Oracle does not support arrays of booleans for PL/SQL index-by table parameters, so it is only usable for SQL DML batch operations on BOOLEAN columns — an Oracle 23ai or later server.

Scalar arrays are contiguous memory. Handle-based types use arrays of object handles/pointers. In C++, bind a `std::vector<T>`; the regular-DML vector type is `BindInfo::AsArray` (the default). Types whose elements need extra size or subtype information — strings, raws, timestamps, intervals, objects, references, collections — use the corresponding overload with that extra argument.

| C function | C++ method | Purpose |
|------------|------------|---------|
| `OCI_StatementBindArraySetSize` | `SetBindArraySize` | maximum before binding; current count before later executes |
| `OCI_StatementBindArrayGetSize` | `GetBindArraySize()` | read the current count |
| `OCI_BindSetNullAtPos` | `BindInfo::SetDataNull(true, i)` | NULL flag at a zero-based row position |
| `OCI_BindSetNotNullAtPos` | `SetDataNull(false, i)` | back to NOT NULL |
| `OCI_BindIsNullAtPos` | `IsDataNull(i)` | read the flag |
| `OCI_StatementGetAffectedRows` | `GetAffectedRows()` | rows successfully processed |

## Batch errors

OCILIB executes regular array DML in Oracle's batch-error mode: Oracle attempts the rows, collects row errors, and processes the rows that did not fail. The C execute reports failure if the batch contains errors; `OCI_StatementGetAffectedRows` still tells you how many rows were successfully processed. In C++, batch errors are collected on the statement as an out-of-band result: inspect `GetBatchErrors()` after `ExecutePrepared()` whether or not the call throws.

Read the count with `OCI_StatementGetBatchErrorCount`, then call `OCI_StatementGetBatchError` repeatedly until it returns `NULL`. `OCI_ErrorGetRow` is the zero-based input-array position of the failing row. Batch error handles belong to the statement and are reset by the next execution.

```c
if (!OCI_StatementExecutePrepared(st))
{
    OCI_Error *err;

    printf("%u batch error(s)\n", OCI_StatementGetBatchErrorCount(st));
    while ((err = OCI_StatementGetBatchError(st)) != NULL)
    {
        printf("row %d: %s\n", OCI_ErrorGetRow(err), OCI_ErrorGetString(err));
    }
}
```

```cpp
std::vector<Exception> errors;

try
{
    st.ExecutePrepared();
    errors = st.GetBatchErrors();
}
catch (const Exception&)
{
    errors = st.GetBatchErrors();
    if (errors.empty())
    {
        throw;  // not a batch error
    }
}

for (const Exception& err : errors)
{
    std::cout << "row " << err.GetRow() << ": " << err.what() << "\n";
}
```

## Sizing rules

- The first `SetBindArraySize` call must be **after prepare and before array binds**; it establishes the maximum capacity known to the statement.
- Before a later execute you may call it again with a smaller value to use only part of the arrays. Passing a larger value than the initial maximum fails.
- For regular DML array binds, pass `nbelem = 0` in C. Non-zero element counts are for PL/SQL index-by table binds, covered with PL/SQL tables.
- Populate at least the current count in every bound array/vector before executing.
- Keep array storage and C++ vector objects alive for the lifetime of the statement binding. The C++ wrapper synchronizes vector contents into contiguous bind buffers at execute time.
- For string arrays, the length argument is the per-element character capacity **excluding** the terminator. C storage is contiguous rows of `capacity + 1` `OCI_Char` elements.

## Putting it together — the typical sequence

Array binds batch N rows per round-trip — the biggest everyday DML speedup in OCILIB:

1. **Prepare once** — the DML with `:bind` placeholders.
2. **Set the maximum array size** — `OCI_StatementBindArraySetSize` before binding.
3. **Bind arrays** — `OCI_StatementBind*Array` with `nbelem = 0` for regular array DML.
4. **Fill and execute** — one call attempts the DML for the current element count.
5. **Inspect batch errors** — valid rows may have succeeded even when other rows failed.

!!! tip "Hints"
    `GetAffectedRows` reports the rows successfully processed, not necessarily the requested array length when errors occurred; `GetBatchErrorCount` plus repeated `GetBatchError` calls gives the per-row story; and shrinking the array size lets you reuse one prepared statement for the final partial batch.

## Try it yourself

1. Insert 500 employees in one execute; verify `GetAffectedRows` and elapsed time vs row-by-row.
2. Set a NULL `comm` only at positions 3 and 7 via `OCI_BindSetNullAtPos` / `BindInfo::SetDataNull`.
3. Force one bad row (duplicate empno) and print its zero-based input position.
4. Bind capacity 500, insert 450 rows, then shrink to 37 for the final execute.

## Common pitfalls

- **Binding before `SetBindArraySize`** — the first sizing call establishes capacity and must precede array binds.
- **Passing the array length as `nbelem`** — for regular DML that parameter must be `0`; non-zero means PL/SQL table binding.
- **Assuming the batch is atomic** — batch-error mode attempts all rows; successful rows remain part of your transaction unless you roll it back.
- **String capacity overflow** — every element must fit in the declared per-element capacity, including its terminator in the underlying storage.
- **Short C++ vectors** — make every vector at least as long as the current bind-array count.

!!! tip "See it in a real application"
    `datatransfer` — a JSON export/import utility (`demo/apps/datatransfer/`) — bulk array binds in both directions, batch error collection, typed JSON round-trips and incremental commits. See the
    [demo applications appendix](945-appendix-demo-apps.md) for how to build and run it.

## Recap

- Prepare → `OCI_StatementBindArraySetSize` → `OCI_StatementBind*Array(..., 0, ...)` → fill → execute.
- Batch errors are per-row, zero-based, and do not erase the rows that succeeded.

**Next:** direct path loading — the fastest bulk ingest of all.
