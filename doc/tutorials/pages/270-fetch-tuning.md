---
title: Tuning fetches — array size, prefetch, LONG mode
navtitle: Fetch tuning
part: 3
level: intermediate
demos: [scroll.c]
---

# Tuning fetches — array size, prefetch, LONG mode

**Objectives** — by the end of this page you will be able to:

- cut round-trips with `OCI_StatementSetFetchSize`
- tune OCI prefetch memory/rows
- handle `LONG`/`LONG RAW` columns with long modes and piece size

## The problem

Fetching looks like "one row per call" — under the hood the client fetches rows in
batches per round-trip. The batch size is the knob, set on the statement **before**
executing:

:::sample
```c
OCI_Statement *st = OCI_StatementCreate(cn);
OCI_StatementSetFetchSize(st, 500);                 /* rows per round-trip */
OCI_StatementExecute(st, OCI_TEXT("select * from employees"));
```

```cpp
Statement st(con);
st.SetFetchSize(500);                      /* rows per round-trip */
st.Execute("select * from employees");
```
:::

The default is **100 rows per round-trip** (`OCI_FETCH_SIZE` — same default for the
prefetch size, `OCI_PREFETCH_SIZE`). Call `OCI_StatementGetFetchSize` on a fresh
statement and you'll read 100 back.

## Why the batch size matters — and why bigger isn't better

A fetch round-trip costs network *latency*, not just bandwidth. On a LAN a round-trip
is ~0.1–1 ms; on a WAN or cloud database it can be 5–50 ms. Fetching row-by-row means
paying that latency **once per row** — 10,000 rows at 1 ms latency = 10 wasted seconds.
Batching amortizes it: with 100 rows per batch the same query pays only 100 round-trips.

But the payoff curve flattens fast, because of how Oracle Net transmits the batch:

- The client and server exchange data in **packets** (SQL*Net SDU — session data unit,
  ~8 KB by default). Whether your batch fits in one packet or fifty, it is still
  *one round-trip*: once the server starts streaming the batch back, packets flow
  back-to-back without extra latency.
- So the only thing that matters is that the batch be **big enough that latency stops
  dominating**. Once batch bytes exceed what the pipe delivers in one round-trip time,
  you are bandwidth-bound — larger batches buy nothing network-wise.

Meanwhile the costs keep growing linearly with batch size:

- **Client memory**: OCI allocates `rows × worst-case row width` per statement — and the
  width is the column's *declared* size. Ten `VARCHAR2(4000)` columns mean ~40 KB *per
  row*; a 1,000-row batch on such a query allocates ~40 MB whether the rows are full or not.
- **Time to first row**: the first `FetchNext` returns only once the first batch has
  arrived. Interactive screens feel snappier with moderate batches and incremental display.

The arithmetic, at 1 ms round-trip latency for 10,000 rows:

| rows/batch | round-trips | latency cost | verdict |
|-----------|-------------|--------------|---------|
| 1 | 10,000 | 10 s | disaster |
| 20 | 500 | 0.5 s | fine for small results |
| 100 | 100 | 0.1 s | sweet spot starts here |
| 500 | 20 | 20 ms | still cheap on memory |
| 5,000 | 2 | 2 ms | no gain left — pure memory cost |

Rule of thumb: **100–500 rows** covers nearly every bulk-read case; beyond that you are
spending client memory to save milliseconds. On high-latency networks (WAN, cloud) lean
toward the upper end, on LANs the lower end is plenty.

## The tuning knobs

| C function | C++ method | Role |
|------------|------------|------|
| `OCI_StatementSetFetchSize` | `SetFetchSize` | rows fetched per round-trip |
| `OCI_StatementGetFetchSize` | `GetFetchSize()` | read it back |
| `OCI_StatementSetPrefetchSize` | `SetPrefetchSize` | rows prefetched on the first fetch |
| `OCI_StatementGetPrefetchSize` | `GetPrefetchSize()` | read it back |
| `OCI_StatementSetPrefetchMemory` | `SetPrefetchMemory` | prefetch memory ceiling — whichever limit hits first wins |
| `OCI_StatementGetPrefetchMemory` | `GetPrefetchMemory()` | read it back |
| `OCI_StatementSetLongMode` | `SetLongMode` | how LONG columns materialize (below) |
| `OCI_StatementGetLongMode` | `GetLongMode()` | read it back |
| `OCI_StatementSetPieceSize` | `SetPieceSize` | streaming chunk size for piecewise reads |
| `OCI_StatementGetPieceSize` | `GetPieceSize()` | read it back |

All are per-statement and must be set **after** create, **before** execute — they
shape the upcoming execute, not the current resultset.

## Fetch size vs prefetch — two independent layers

They sound like the same knob twice; they are not. They live in **different layers** of
the client stack and buffer rows in different memory:

| | Fetch size | Prefetch size/memory |
|---|---|---|
| Set by | `OCI_StatementSetFetchSize` | `OCI_StatementSetPrefetchSize` + `OCI_StatementSetPrefetchMemory` |
| Who buffers the rows | **OCILIB's internal arrays** — allocated per statement, sized `rows × row width` | the **OCI client library itself**, in its own memory |
| When rows travel | every `OCIStmtFetch` round-trip, for the whole life of the resultset | starting with the **execute round-trip itself** — rows piggyback on the execute response, before you even ask |
| Default | 100 rows | 100 rows (memory cap unset) |

The two compose like this:

1. You execute the query. OCI prefetch kicks in immediately: the server already sends
   the first rows **with the execute response** — no extra round-trip at all.
2. When OCILIB needs rows, it calls `OCIStmtFetch` asking for *fetch size* rows. If the
   OCI client still holds prefetched rows locally, the call is answered **from client
   memory — zero network**. Only when the prefetch stock is exhausted does the call
   turn into a server round-trip, pulling the next batch of fetch-size rows.

So the practical reading:

- **Fetch size** is the structural knob — it sizes the batches for the whole fetch
  loop and costs OCILIB memory. This is the one you tune for bulk reads.
- **Prefetch** is the head-start knob — it makes the first rows (or the whole result,
  when it fits) arrive for free with the execute, at the cost of OCI-client memory
  rather than OCILIB arrays. Small/medium resultsets often complete in a **single
  round-trip total** thanks to prefetch alone.
- `SetPrefetchMemory` caps the bytes rather than the rows — whichever limit (rows or
  memory) is hit first wins. Setting **both** size and memory to 0 disables
  prefetching entirely.

!!! note "When prefetch does nothing for you"
    Once your fetch size is large, the first `OCIStmtFetch` already pulls a big batch
    in one round-trip — prefetching a similar number of rows on top adds client memory
    without saving additional round-trips. Prefetch shines when fetch size stays small
    or moderate; fetch size is what you raise for genuine bulk reads.

## LONG / LONG RAW columns

Legacy `LONG`/`LONG RAW` don't arrive in normal row buffers — choose how the
statement materializes them:

| C enum | C++ enum | Meaning |
|--------|----------|---------|
| `OCI_LONG_EXPLICIT` | `Statement::LongExplicit` | get a `Long` object via the LONG getter and [stream it](longs.html) |
| `OCI_LONG_IMPLICIT` | `Statement::LongImplicit` | LONG columns arrive as strings (LONG RAW can't use this) |

For new schemas prefer LOBs — but `LONG` still lives in `USER_TAB_COLUMNS`, `V$`
views and old apps.

## Putting it together — the typical sequence

Fetch performance is three tunables, applied in order:

1. **`OCI_StatementSetFetchSize`** — how many rows come back per
   round-trip; the single biggest fetch win. Default is 100; raise it further on
   very large bulk reads.
2. **`OCI_StatementSetPrefetchSize`/`SetPrefetchMemory`** — how much data the
   client buffers ahead; bigger = fewer round-trips at more RAM.
3. **Bind/output buffer strategy** — reuse buffers across fetches rather than
   reallocating per row.

!!! tip "Hints"
    Array size is a trade-off — the default 100 rows is a good general value,
    very large bulk reads can use a few hundred rows, and beyond that you spend memory without saving
    round-trips; LOB and LONG columns don't prefetch — their content streams
    regardless; and measure before tuning — timing in your own wrapper beats
    guessing.

## Try it yourself

1. Benchmark `select * from employees` (or a big table) with fetch size 1, 100, 1000 —
   print elapsed time.
2. Select `data_default from user_tab_columns` (a LONG) with both long modes and
   compare what the getter returns.
3. Read `OCI_StatementGetFetchSize` on a fresh statement and confirm the documented
   default (100).

## Common pitfalls

- **Setting after execute** — silently does nothing for that resultset.
- **Giant fetch sizes on wide rows** — `rows × row_size` is allocated client-side.
- **Assuming prefetch = fetch size** — they are different layers: prefetch is OCI
  client memory filled from the execute round-trip onward; fetch size is OCILIB's own
  arrays sizing every batch of the fetch loop.

## Recap

- `SetFetchSize` = rows per round-trip in OCILIB's arrays; prefetch = OCI-client
  head-start buffering piggybacked on the execute; long mode + piece size = legacy
  LONG strategy.

**Next:** scrollable resultsets — fetch backwards, jump to absolute rows.
