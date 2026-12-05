---
title: Scrollable resultsets — fetch in any direction
navtitle: Scrollable resultsets
part: 3
level: intermediate
demos: [scroll.c, scroll.cpp]
---

# Scrollable resultsets — fetch in any direction

**Objectives** — by the end of this page you will be able to:

- enable scrollable mode and use all fetch directions
- jump to absolute or relative row positions
- use scrollable navigation through the C++ `RowIterator` without mistaking it for independent random access

## Enabling it

Fetch mode is a statement property set **before** execute — scrollable tells the
server to keep the whole result addressable:

:::sample
```c
OCI_StatementSetFetchMode(st, OCI_SFM_SCROLLABLE);
OCI_StatementExecute(st, OCI_TEXT("select empno, ename from employees order by empno"));
OCI_Resultset *rs = OCI_StatementGetResultset(st);
```

```cpp
st.SetFetchMode(Statement::FetchScrollable);
st.Execute("select empno, ename from employees order by empno");
auto rs = st.GetResultset();
```
:::

| C enum | C++ enum | Meaning |
|--------|----------|---------|
| `OCI_SFM_DEFAULT` | `Statement::FetchForward` | forward-only fetch |
| `OCI_SFM_SCROLLABLE` | `Statement::FetchScrollable` | bidirectional, seekable resultset |

!!! warning "Scrollable is slower and costs more — use it only when you need it"
    Forward-only resultsets *stream*: rows cross the network once and the server
    forgets them. A scrollable resultset must stay **random-access**, so the server
    keeps the whole result addressable in temporary storage for the life of the
    cursor — more server memory and temp I/O, more client bookkeeping, and extra
    round-trips when you jump around (seeking backwards can force the server to
    re-send rows it already sent). For plain top-to-bottom reads — the overwhelming
    majority of queries — forward-only is strictly faster and cheaper. Enable
    scrollable only when you truly navigate backwards, jump to positions, or need
    `Last()`/total-count-upfront behavior.

## The fetch verbs

| C function | C++ method | Movement |
|------------|------------|----------|
| `OCI_ResultsetFetchNext` | `Next()` | next row |
| `OCI_ResultsetFetchPrev` | `Prev()` | previous row |
| `OCI_ResultsetFetchFirst` | `First()` | jump to row 1 |
| `OCI_ResultsetFetchLast` | `Last()` | jump to last row — also reveals the total |
| `OCI_ResultsetFetchSeek` | `Seek(mode, offset)` | absolute or relative jump |

Seek directions:

| C enum | C++ enum | Meaning |
|--------|----------|---------|
| `OCI_SFD_ABSOLUTE` | `Resultset::SeekAbsolute` | jump to row `n` |
| `OCI_SFD_RELATIVE` | `Resultset::SeekRelative` | move `k` rows from current (±) |

:::sample
```c
OCI_ResultsetFetchLast(rs);                                  /* land on last row        */
printf("total rows: %llu\n", OCI_ResultsetGetRowCount(rs));    /* full count now known    */

OCI_ResultsetFetchSeek(rs, OCI_SFD_ABSOLUTE, 2);             /* row 3                   */
OCI_ResultsetFetchSeek(rs, OCI_SFD_RELATIVE, -1);            /* back one → row 2        */
while (OCI_ResultsetFetchPrev(rs))                           /* walk to the top         */
{
    printf("%s\n", OCI_ResultsetGetString(rs, 1));
}
```

```cpp
rs.Last();
std::cout << "total rows: " << rs.GetRowCount() << "\n";

rs.Seek(Resultset::SeekAbsolute, 2);
rs.Seek(Resultset::SeekRelative, -1);
while (rs.Prev())
{
    std::cout << rs.Get<String>(1) << "\n";
}
```
:::

In scrollable mode the row count is *complete* right after a jump to the last row —
unlike default mode where it grows as you read.

## The C++ way — real iterators

Beyond mirroring the C verbs, the `RowIterator` from `begin()`/`end()` becomes
**bidirectional** in scrollable mode — random-access-style navigation over rows:

```cpp
rs.Last();
std::cout << "total: " << rs.GetRowCount() << "\n";

auto it = rs.Rows().begin();
it += 2;              // absolute-ish navigation
--it;                 // relative backwards
it[0];                // seek to a row — std::input_iterator + extras
```

## Putting it together — the typical sequence

Scrollable cursors add backward and seek navigation to the forward-only default:

1. **Set the mode** — `OCI_StatementSetFetchMode(st, OCI_SFM_SCROLLABLE)` at
   prepare time, before execute.
2. **Fetch in any direction** — `FetchNext`, `FetchPrev`, `FetchFirst`,
   `FetchLast`, `FetchSeek` to an absolute row.
3. **Pay the cost** — scrollable cursors buffer rows server-side; they're for
   UI grids and jump-around tools, not bulk pipelines.

!!! tip "Hints"
    Forward-only is the default and the fastest — only opt into scrolling
    when you actually need `Prev`/`Seek`; `FetchSeek` takes a 0-based row index —
    jumping past the end returns FALSE, not an error; and scrollable mode is a
    statement property — set it *before* `Execute`, changing it after has no
    effect on the current cursor.

## Try it yourself

1. Print employees in reverse order with `FetchLast` + `FetchPrev`.
2. Implement "page 3 of 10 rows per page" with `OCI_SFD_ABSOLUTE` seeks.
3. Compare `OCI_ResultsetGetRowCount` before/after `FetchLast` in both fetch modes.

## Common pitfalls

- **Setting scrollable *after* execute** — no effect; it shapes the next execute.
- **Scrollable for giant tables** — server-side cursor keeps more state; use it for
  paged UIs, not bulk exports.
- **Switching mode back to default mid-resultset** — create a new statement instead.

## Recap

- Scrollable fetch mode + first/last/prev/seek = navigation in any direction.
- C++ iterators go bidirectional in scrollable mode (`--`, `+=`, `[]`).

**Next:** ROWID and DML `RETURNING` — round-trip-friendly row identity.
