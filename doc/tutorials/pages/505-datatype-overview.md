---
title: Oracle data types — the complete map
navtitle: Type overview
part: 2
level: beginner
---

# Oracle data types — the complete map

**Objectives** — by the end of this page you will be able to:

- name the OCILIB C type and C++ class for any Oracle type
- tell scalar types from handle types — and predict the lifecycle consequences
- know which Oracle version introduced each type

## Two families: scalars and handles

Every Oracle type reaches your program in one of two ways:

- **Scalar types** are plain values — booleans, integers, floating-point numbers, text strings,
  raw bytes. No handle, no lifecycle: you read them out of the resultset or bind
  them by value, and there is nothing to free.
- **Handle types** are opaque `OCI_<Type>` objects (RAII classes in C++) with a
  create/free lifecycle — because the underlying value lives inside the Oracle
  client, not in your memory. They follow the ownership rules of
  [the architecture page](architecture.html): freed if you created them, borrowed
  if a parent lent them to you.

`NUMBER` straddles both families: most of the time you want it as a scalar
(`OCI_Int32`, `OCI_Double`…), but when exact 38-digit precision matters it becomes the
handle type `OCI_Number` — see [numbers](numbers.html).

## The complete type table

| Oracle type | Since | C API type | C subtype constant | C++ API | Scalar or handle |
|-------------|-------|------------|--------------------|---------|------------------|
| `NUMBER` as small integer | 7.x | `OCI_Int16`/`OCI_UInt16`/`OCI_Int32`/`OCI_UInt32` | — | `ocilib::Int16`/`UInt16`/`Int32`/`UInt32` | scalar |
| `NUMBER` as big integer | 7.x | `OCI_Int64`/`OCI_UInt64` | — | `ocilib::Int64`/`UInt64` | scalar |
| `NUMBER` as floating point | 7.x | `OCI_Float`/`OCI_Double` | — | `ocilib::Float`/`Double` | scalar |
| `NUMBER` exact decimal | 7.x | `OCI_Number*` | `OCI_NUM_NUMBER` in `OCI_NumberGet/SetValue` | `ocilib::Number` | handle |
| `BINARY_FLOAT` | 10g | `OCI_Float` | — | `ocilib::Float` | scalar |
| `BINARY_DOUBLE` | 10g | `OCI_Double` | — | `ocilib::Double` | scalar |
| `BOOLEAN` (SQL columns) | 23ai | `OCI_Boolean` | — | `bool` | scalar |
| `BOOLEAN` (PL/SQL only) | 7.x | `OCI_Boolean` | — | `bool` | scalar |
| `CHAR`/`VARCHAR2` | 7.x | `OCI_Char*` string | — | `ocilib::String` | scalar |
| `NCHAR`/`NVARCHAR2` | 9i | `OCI_Char*` string | — | `ocilib::String` | scalar |
| `ROWID`/`UROWID` | 7.x/8i | `OCI_Char*` string | — | `ocilib::String` | scalar |
| `RAW`/`VARRAW` | 7.x | `void*` + length | — | `ocilib::Raw` | scalar |
| `LONG`/`LONG VARCHAR` | 7.x | `OCI_Long*` | `OCI_CLONG` | `ocilib::Clong` | handle |
| `LONG RAW` | 7.x | `OCI_Long*` | `OCI_BLONG` | `ocilib::Blong` | handle |
| `DATE` | 7.x | `OCI_Date*` | — | `ocilib::Date` | handle |
| `TIMESTAMP` | 9i | `OCI_Timestamp*` | `OCI_TIMESTAMP` | `ocilib::Timestamp` (`NoTimeZone`) | handle |
| `TIMESTAMP WITH TIME ZONE` | 9i | `OCI_Timestamp*` | `OCI_TIMESTAMP_TZ` | `ocilib::Timestamp` (`WithTimeZone`) | handle |
| `TIMESTAMP WITH LOCAL TIME ZONE` | 9i | `OCI_Timestamp*` | `OCI_TIMESTAMP_LTZ` | `ocilib::Timestamp` (`WithLocalTimeZone`) | handle |
| `INTERVAL YEAR TO MONTH` | 9i | `OCI_Interval*` | `OCI_INTERVAL_YM` | `ocilib::Interval` (`YearMonth`) | handle |
| `INTERVAL DAY TO SECOND` | 9i | `OCI_Interval*` | `OCI_INTERVAL_DS` | `ocilib::Interval` (`DaySecond`) | handle |
| `CLOB` | 8.0 | `OCI_Lob*` | `OCI_CLOB` | `ocilib::Clob` | handle |
| `NCLOB` | 8.0 | `OCI_Lob*` | `OCI_NCLOB` | `ocilib::NClob` | handle |
| `BLOB` | 8.0 | `OCI_Lob*` | `OCI_BLOB` | `ocilib::Blob` | handle |
| `BFILE` | 8.0 | `OCI_File*` | `OCI_BFILE` | `ocilib::File` | handle |
| `CFILE` | 8.0 | `OCI_File*` | `OCI_CFILE` | `ocilib::File` | handle |
| `XMLTYPE` | 9i | `OCI_XmlType*` | — | `ocilib::XmlType` | handle |
| `JSON` | 21c | `OCI_Json*` | — | `ocilib::Json` | handle |
| `VECTOR` | 23ai | `OCI_Vector*` | — | `ocilib::Vector` | handle |
| object types (`CREATE TYPE`) | 8.0 | `OCI_Object*` | — | `ocilib::Object` | handle |
| PL/SQL `RECORD` | 7.x | `OCI_Object*` | — | `ocilib::Object` | handle |
| `VARRAY` | 8.0 | `OCI_Collection*` | `OCI_COLL_VARRAY` | `ocilib::Collection<T>` (`Varray`) | handle |
| nested table | 8.0 | `OCI_Collection*` | `OCI_COLL_NESTED_TABLE` | `ocilib::Collection<T>` (`NestedTable`) | handle |
| PL/SQL index-by table | 7.x | scalar arrays — or `OCI_Collection*` (`OCI_COLL_INDEXED_TABLE`) when returned from PL/SQL | — | `ocilib::Collection<T>` (`IndexedTable`) | scalar / handle |
| `REF` | 8.0 | `OCI_Reference*` | — | `ocilib::Reference` | handle |
| `REF CURSOR` / cursor column | 7.x | `OCI_Statement*` | — | `ocilib::Statement` | handle |

Notes on reading the table:

- **"Since"** is the Oracle server version that introduced the type — the actual
  availability in your program also depends on the client version, see the
  [Oracle version matrix](appendix-oracle-matrix.html).
- Several logical types share one handle type, distinguished by a **subtype
  constant** passed at creation or bind time (`OCI_CLOB` vs `OCI_BLOB`,
  `OCI_TIMESTAMP_TZ` …). In C++ the subtype is a constructor argument or a
  typedef (`Clob`, `NClob`, `Blob`, `Clong`, `Blong`).
- PL/SQL `BOOLEAN` and index-by tables exist only inside PL/SQL — you bind them,
  but they never appear as column types.

!!! note "Why `OCI_Boolean` is an `int` typedef"
    ISO C `bool`/`_Bool` has no guaranteed size or representation across
    implementations, so OCILIB does not expose it in the C API: `OCI_Boolean`
    is a typedef of `int` with the `TRUE`/`FALSE` constants, keeping the ABI
    fixed everywhere. In C++ the wrapper converts to native `bool` for you —
    `Get<bool>()` and `Bind` with a `bool` just work.

## Why the distinction matters

- **Scalars are copied.** `OCI_ResultsetGetString` copies characters into your
  buffer; the value is yours, no cleanup.
- **Handles are borrowed or owned.** A `Date` you fetched is owned by the
  resultset row; a `Date` you created with `OCI_DateCreate` is yours to free.
  The details — including why mistakes are harmless — are in
  [the ownership rules](architecture.html).
- **Scalars convert, handles compute.** Anything beyond simple storage
  (arithmetic, format models, piecewise streaming) is a method of the handle
  type — which is what the rest of this part of the tutorial covers, one type
  family per page.

## Recap

- Oracle types map either to plain C/C++ scalar types or to opaque `OCI_*`
  handles with C++ RAII twins
- one handle type can cover several SQL types — the subtype constant/
  constructor argument decides
- every page in this part of the tutorial drills into one family: strings,
  dates, timestamps, intervals, numbers, raw, vectors, LOBs, BFILEs, XML, JSON
  and user-defined types
