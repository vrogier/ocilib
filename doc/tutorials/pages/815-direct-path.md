---
title: Direct path loading — OCI_DirectPath
navtitle: Direct path loading
part: 8
level: advanced
demos: [directpath.c, directpath_complete.c]
sql: directpath.sql
---

# Direct path loading — the `DirectPath` loader

**Objectives** — by the end of this page you will be able to:

- bulk-load rows faster than conventional INSERTs via direct path
- run the set-column → prepare → convert → load cycle
- handle conversion/load errors and tune buffers

## The DirectPath

A `DirectPath` bypasses the SQL engine and writes blocks directly into the table segment — the same path `SQL*Loader` uses.

It's created **from the table's TypeInfo** (a table or partition, not a query). You describe the input columns, prepare the server-side arrays, fill them with input text/binary values, convert them to the direct-path stream, load the stream, and finish the operation.

:::sample
```c
OCI_TypeInfo   *tbl = OCI_TypeInfoGet(cn, OCI_TEXT("dirpath_data"), OCI_TIF_TABLE);
OCI_DirectPath *dp  = OCI_DirectPathCreate(tbl, NULL, NUM_COLS, MAX_ROWS);
```

```cpp
TypeInfo tbl(con, "dirpath_data", TypeInfo::Table);
DirectPath dp(tbl, NUM_COLS, MAX_ROWS);
```
:::

Optional load attributes — buffer size, date cache, parallel mode, logging mode, conversion mode, default date format — must be set before `Prepare`.

## The cycle

Row and column indexes are **zero-based** in both C and C++. Input values for scalar columns are normally text: Oracle/OCILIB converts them using the column format or the default date format. In C++, `SetEntry` takes a `String` or `Raw` object rather than a raw pointer/length pair.

:::sample
```c
/* optional attributes, before prepare */
OCI_DirectPathSetBufferSize(dp, 64000);
OCI_DirectPathSetConvertMode(dp, OCI_DCM_DEFAULT);

/* 1. describe input columns: zero-based positions */
OCI_DirectPathSetColumn(dp, 0, OCI_TEXT("val_int"),  20, NULL);
OCI_DirectPathSetColumn(dp, 1, OCI_TEXT("val_str"),  30, NULL);
OCI_DirectPathSetColumn(dp, 2, OCI_TEXT("val_date"),  8, OCI_TEXT("YYYYMMDD"));

/* 2. prepare → OCI allocates the row array and may adjust row capacity */
OCI_DirectPathPrepare(dp);
OCI_UInt32 max = OCI_DirectPathGetMaxRows(dp);

/* 3. fill one batch, convert it, then load it */
OCI_DirectPathReset(dp);
for (row = 0; row < max && more_data; row++)
{
    /* sizes are character counts for text input, bytes for binary input */
    OCI_DirectPathSetEntry(dp, row, 0, ival, len1, TRUE);
    OCI_DirectPathSetEntry(dp, row, 1, sval, len2, TRUE);
    OCI_DirectPathSetEntry(dp, row, 2, dval, len3, TRUE);
}

OCI_DirPathResult state = OCI_DirectPathConvert(dp);

if (state == OCI_DPR_ERROR)
{
    OCI_Int32 bad_row = OCI_DirectPathGetErrorRow(dp);
    OCI_Int32 bad_col = OCI_DirectPathGetErrorColumn(dp);
    /* correct the input row and convert again, or abort */
}
else if (state == OCI_DPR_FULL)
{
    /* Load the converted stream, then re-present the rows not yet converted.
       Continuation is application-visible bookkeeping: use GetAffectedRows()
       and the complete demo rather than assuming the whole array was consumed. */
    if (OCI_DirectPathLoad(dp) == OCI_DPR_ERROR)
    {
        /* enumerate OCI_DirectPathGetErrorRow(dp) until it returns -1 */
    }
}
else if (state == OCI_DPR_COMPLETE)
{
    if (OCI_DirectPathLoad(dp) == OCI_DPR_ERROR)
    {
        /* enumerate OCI_DirectPathGetErrorRow(dp) until it returns -1 */
    }
}

/* 4. terminate the operation */
OCI_DirectPathFinish(dp);         /* commit the load */
OCI_DirectPathFree(dp);
```

```cpp
/* optional attributes, before prepare */
dp.SetBufferSize(64000);
dp.SetConversionMode(DirectPath::Default);

/* 1. describe input columns: zero-based positions */
dp.SetColumn(0, "val_int",  20);
dp.SetColumn(1, "val_str",  30);
dp.SetColumn(2, "val_date",  8, "YYYYMMDD");

/* 2. prepare → OCI allocates the row array and may adjust row capacity */
dp.Prepare();
UInt32 max = dp.GetMaxRows();

/* 3. fill one batch, convert it, then load it */
dp.Reset();
for (row = 0; row < max && more_data; row++)
{
    dp.SetEntry(row, 0, ival);    /* ival/sval/dval are ocilib::String values */
    dp.SetEntry(row, 1, sval);
    dp.SetEntry(row, 2, dval);
}

DirectPath::Result state = dp.Convert();

if (state == DirectPath::ResultError)
{
    Int32 bad_row = dp.GetErrorRow();
    Int32 bad_col = dp.GetErrorColumn();
    /* correct the input row and convert again, or abort */
}
else if (state == DirectPath::ResultFull)
{
    /* Load the converted stream, then re-present the rows not yet converted.
       Continuation is application-visible bookkeeping: use GetAffectedRows()
       and the complete demo rather than assuming the whole array was consumed. */
    dp.Load();
}
else if (state == DirectPath::ResultComplete)
{
    dp.Load();                    /* conversion/load errors raise Exception */
}

/* 4. terminate the operation */
dp.Finish();                      /* RAII frees the handle */
```
:::

Always pass `TRUE`/`true` for the complete flag. Piecewise LONG/LOB input was part of the original design but is **not implemented** by the current OCILIB direct-path layer.

`OCI_DPR_FULL` means the internal stream is full, not necessarily that all input rows were consumed. Do not treat it as completion and do not blindly convert the same array again: load the converted stream, use `GetAffectedRows()` to determine how much was consumed, and re-present the remaining rows. `demo/samples/c/directpath_complete.c` exercises this continuation path.

## Tuning & errors

| C function | C++ method | Purpose |
|------------|------------|---------|
| `OCI_DirectPathSetBufferSize` | `SetBufferSize` | internal stream transfer buffer, default 64 KB |
| `OCI_DirectPathSetCacheSize` | `SetCacheSize` | date conversion cache size |
| `OCI_DirectPathSetNoLog` | `SetNoLog` | request `NOLOGGING` load (speed vs recoverability!) |
| `OCI_DirectPathSetParallel` | `SetParallel` | allow parallel direct-path sessions |
| `OCI_DirectPathSetDateFormat` | `SetDateFormat` | default date format for text→date conversion |
| `OCI_DirectPathSetConvertMode` | `SetConversionMode` | stop on conversion error or force/discard erred rows |
| `OCI_DirectPathSetCurrentRows` | `SetCurrentRows` | rows to process in the current array, ≤ max rows |
| `OCI_DirectPathGetCurrentRows` | `GetCurrentRows()` | read the current row count |
| `OCI_DirectPathSetEntry` | `SetEntry` | one zero-based row/column cell |
| `OCI_DirectPathFlushRow` | `FlushRow` | flush a partially loaded server row |
| `OCI_DirectPathSave` | `Save` | server-side data savepoint (not for LOBs) |
| `OCI_DirectPathGetRowCount` | `GetRowCount()` | total rows successfully loaded so far |
| `OCI_DirectPathGetAffectedRows` | `GetAffectedRows()` | rows converted/loaded by the last convert/load call |
| `OCI_DirectPathGetErrorRow` | `GetErrorRow()` | next zero-based faulting row, or -1 when exhausted |
| `OCI_DirectPathGetErrorColumn` | `GetErrorColumn()` | next zero-based faulting column, or -1 when exhausted |
| `OCI_DirectPathReset` | `Reset` | reset arrays/streams for another batch |
| `OCI_DirectPathAbort` | `Abort` | terminate without committing pending loaded data |
| `OCI_DirectPathFinish` | `Finish` | terminate and commit the load |

Conversion modes matter:

- `OCI_DCM_DEFAULT` / `DirectPath::Default` — conversion stops at the first error and returns `OCI_DPR_ERROR`. Correct that row and call `Convert` again, or abort.
- `OCI_DCM_FORCE` / `DirectPath::Force` — conversion discards erred rows and can still return `OCI_DPR_COMPLETE`. Enumerate all conversion errors by calling `GetErrorRow`/`GetErrorColumn` until they return -1.
- Load errors are also enumerated with repeated `GetErrorRow` calls until -1.

## Direct path vs array bind

| | `OCI_DirectPath` | `OCI_StatementBind*Array` |
|---|---|---|
| Speed | fastest (direct blocks) | fast (round-trip batching) |
| SQL engine | bypassed | used |
| Triggers | not supported/fired | fired |
| Constraints | check and referential constraints unsupported; other validation/index maintenance still applies | full constraint evaluation |
| Logging | optional `NOLOGGING` request | normal redo generation |
| Best for | ETL / initial loads | everyday bulk DML |

Direct path also inherits SQL*Loader-style restrictions: no object tables, nested tables, user-defined types, remote objects, or clustered tables; LOB columns must come after scalar columns, and LONG columns last.

## Putting it together — the typical sequence

Direct path bypasses SQL entirely — the SQL*Loader fast lane:

1. **Describe the target** — `OCI_TypeInfoGet` + `OCI_DirectPathCreate`.
2. **Set load options** — buffer/cache/logging/parallel/conversion mode before prepare.
3. **Describe input columns** — `OCI_DirectPathSetColumn` at zero-based positions.
4. **Prepare** — allocate server arrays and read back the final `GetMaxRows` capacity.
5. **Fill, convert, load** — `Reset`, `SetEntry`, `Convert`, `Load` for each batch.
6. **Finish** — commit the stream; `Abort` instead to terminate without committing pending data.

!!! tip "Hints"
    The requested row capacity is only a hint — the OCI client can adjust it, so always use `GetMaxRows()` after `Prepare`; conversion input is generally text plus a format, even for numeric and date columns; and `Finish` is the commit point, not each individual `Load` call.

## Try it yourself

1. Load 100k rows via direct path vs array bind — time both.
2. Deliberately convert a bad date → read `GetErrorRow`/`GetErrorColumn`.
3. Repeat in force mode and enumerate every discarded row.
4. Load into a partitioned table passing a partition name to `OCI_DirectPathCreate` / the `DirectPath` constructor.

## Common pitfalls

- **Using one-based column positions** — direct-path row and column indexes are zero-based in both APIs.
- **Calling C++ `SetEntry` with a pointer and length** — the wrapper overload takes a `String` or `Raw` object and derives the size itself.
- **Skipping `Prepare`** — entries cannot be set until the direct-path arrays exist.
- **Setting options too late** — load attributes are rejected after `Prepare`.
- **Forgetting `Finish`** — loaded data remains uncommitted in the direct-path operation.
- **Treating `Abort` as a normal transaction rollback** — it terminates the direct-path operation without committing pending loaded data and skips completion work such as index maintenance.
- **Expecting piecewise LONG/LOB input** — the current implementation requires the complete flag to be true.

## Recap

- `TypeInfo` → `DirectPathCreate` → options → `SetColumn` → `Prepare` → `Reset`/`SetEntry` → `Convert` → `Load` → `Finish`.
- Use zero-based positions, string/raw input values, and enumerate conversion/load error rows until -1.

**Next:** database administration — startup/shutdown and instance info.
