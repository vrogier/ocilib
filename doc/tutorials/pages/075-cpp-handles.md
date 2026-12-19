---
title: How the C++ API manages handles
navtitle: C++ handle management
part: 0
level: beginner
---

# How the C++ API manages handles

**Objectives** — by the end of this page you will be able to:

- explain what happens when you copy a `ocilib::Connection` (or any wrapper)
- tell owned handles from borrowed ones in the C++ API
- predict when the underlying `OCI_*` handle actually gets freed
- explain the cost of automatic lifetime management and what it buys
- use `Close()` for early release without breaking the sharing model
- know which types can really copy or clone their content

## From manual frees to shared ownership

In the C API every handle follows the rule from the
[architecture page](architecture.html): whoever creates it frees it, exactly
once, before its parent goes away. The C++ API keeps the same ownership tree
but takes the bookkeeping off your hands — there is no `Free()` to call, and
leaving scope is enough:

```cpp
{
    ocilib::Environment env;
    ocilib::Connection con(ocilib::AuthInfo(env, usr, pwd), db);
    ocilib::Statement   stmt(con);
}   // stmt's OCI_Statement, con's OCI_Connection and env's OCI_Environment
    // are freed here — in reverse construction order, for free
```

What makes it work is that each wrapper does not own the handle directly — it
owns a *share* of a small control block that knows how to free it.

## The layers under every C++ object

```
ocilib::Connection ─┐
ocilib::Connection ─┼─ shared_ptr ──► HandleControl ──► OCI_Connection*
   (copies)         │                    │  raw OCI handle (atomic)
                    │                    │  owned or borrowed flag
                    │                    │  parent / children links
                    │                    │  free-notification hook
                    └─ the last shared_ptr out triggers the free
                       (unless Close()/parent cascade already did)
```

- **`HandleHolder<T>`** — what every public class (`Connection`, `Statement`,
  `Lob`, `Date`, …) contains: a `std::shared_ptr` to a control block.
- **`HandleControl<T>`** — the control block: the atomic raw `OCI_*` handle, an
  *owned/borrowed* flag, parent/child links, and an optional free-notification
  hook. Its destructor releases the Oracle handle (through the matching
  `OCI_*Free` call), removes it from the handle store, unlinks it from its
  parent — and frees live children first.

**Copying a C++ object normally copies the share, not the handle.** Two
`Connection` variables hold one `OCI_Connection`; the handle is freed when the
*last* copy is released — which is why passing wrappers by value to functions
is safe. Only `Date`, `Timestamp`, `Interval`, and `Number` override copying
to produce independent values. Some other types provide an explicit `Clone()`,
but cloning is neither universal nor always deep — see
[copying and cloning](copy-clone.html).

## Owned vs borrowed handles

Not every wrapper frees its handle — the control block records whether the C++
side *created* the object or merely *observed* it:

| Kind | Created when | Freed by the wrapper? |
|------|--------------|------------------------|
| **Owned** (`AcquireAllocated`) | the wrapper ran `OCI_*Create`/`OCI_*Get`-style construction — `Connection(env, …)`, `Statement(con)` | yes — on last release |
| **Borrowed** (`AcquireTransient`) | the handle came *from* another object — `Column` of a resultset, `TypeInfo` from a describe, `Resultset` from a statement, or a constructor taking a raw `OCI_*` pointer | no — its owner manages it |

Borrowed handles mirror the C rule "don't free what you didn't create" — the
wrapper stays valid only while its owner lives.

!!! warning "Fetched object values are volatile views — not ordinary objects"
    Borrowed handles have a sharper edge for the object *values* read out of
    resultsets and collections (`Number`, `Date`, `Timestamp`, `Interval`,
    `Object`, `Collection`, `Vector`, `Json`, LOBs, `File`, `Reference`):
    the memory backing them is **reused** by the owning resultset or collection.
    What `rs.Get<Number>(0)` or `coll.Get(0)` returns is a live view of the
    current row/element — retaining it silently reads wrong values later.
    Consume the value immediately or take a snapshot with `.Clone()` while the
    view is still valid. The full rules and per-type recipes are in
    [Fetching rows](fetch-getters.html), [Collections basics](collections-basics.html)
    and [Copying and cloning](copy-clone.html).

## The handle store — one control block per OCI handle

Each `ocilib::Environment` keeps a registry (the `HandleStore`) mapping raw
`OCI_*` handles to their control blocks. When the C++ layer wraps a handle it
consults the store first:

- **already wrapped?** → the existing control block is *shared*, never
  duplicated. If `OCI_StatementGetConnection` returns the connection you
  already hold as a `ocilib::Connection`, `stmt.GetConnection()` gives you a
  wrapper sharing *that same* control block — not a second owner that would
  double-free it.
- **new?** → a fresh control block is created, registered, and linked under its
  parent.

Two implementation details matter for understanding the cost model:

- **Store entries are weak references.** The store can *find* a control block
  but never *keeps it alive* — lifetimes stay decided by wrapper shares and the
  ownership tree alone. When a control block dies, its store entry simply goes
  stale and is dropped.
- **The store is sharded.** The table is split into 32 independently locked
  shards keyed by the raw handle value, so two threads wrapping *different*
  handles almost never touch the same lock. This is what makes concurrent
  wrapper creation scale instead of serializing on one environment-wide mutex.

!!! warning "Environments must come from the C++ API"
    Deduplication requires the `OCI_Environment` to have been created through
    `ocilib::Environment` — the C++ object registers itself so any raw handle
    can find its store. Wrapping handles that belong to a *C-created*
    environment (`OCI_EnvironmentCreate`) is unsupported and can double-free.

## The parent/child tree

The C ownership tree exists in C++ too — every control block links to its
parent and tracks live children (Environment → Connection → Statement →
Resultset):

- **cascade on free** — freeing a parent control block frees its children that
  are still alive: closing a `Connection` releases the statements, resultsets
  and handles built on it, in the right order. This does not relax the root rule:
  the `Environment` must still outlive every object belonging to it.
- **navigation** — the parent links are how `Statement::GetConnection()` or
  `Resultset::GetStatement()` reach upward without owning what they find.
- **children are weak references** — a parent does not extend a child's
  lifetime; if you drop every wrapper of a statement, it is freed even though
  its connection outlives it.

A control block is linked to its parent exactly once, the first time a
parented wrapper is created — a single atomic claim prevents racing threads
from double-linking a shared control. The parent's child list is a compact
vector with O(1) removal, so teardown cost stays flat even for hubs with
thousands of children. The environment — parent of every scalar you create
from it, from every thread — goes one step further: its child list is split
into 8 independently locked shards, one per thread, so threads creating dates
and numbers concurrently do not queue on a single lock.

Freeing is **idempotent and thread-safe**: the raw handle is swapped out
atomically, so the first `Free()`/`Close()` wins and racing wrappers see a
no-op — no double-free even under `OCI_ENV_THREADED`.

## What happens when the environment dies

The root rule bears repeating: the `Environment` must outlive everything
created from it — destroying it while other threads still use its objects is
unsupported, exactly as in the underlying OCI layer. But because real programs
do occasionally let wrappers outlive their environment by mistake, it is worth
knowing what the machinery does in that situation.

Teardown happens in a fixed order:

1. **the cascade walks the ownership tree** — every live child handle is
   invalidated in the correct order, deepest objects first;
2. **the handle store is drained** — any remaining registered handle that was
   not reachable through the tree is invalidated too;
3. only then is the store itself released.

The result is a safety net rather than a crash: a wrapper that outlives its
environment becomes an *inert shell* — it cannot touch Oracle memory anymore,
throws if you try to use it, and is cheap to destroy. The machinery can
guarantee this because control blocks reach the store through a non-owning
link whose ordering is fully controlled by the steps above — one of the small
deliberate design decisions that keep the per-object cost down without
sacrificing safety.

## The cost of automatic lifetime management

This machinery is not zero-overhead. Every C++ wrapper share participates in reference counting, handle-store registration, and parent/child tracking. That cost is deliberate: it is what allows the API to invalidate children safely instead of leaving dangling Oracle handles.

Indicative release-build measurements on one Windows x64 machine, using the repeatable benchmark in `scripts/benchmark/cpp-auto-lifetime-management`, show the following order of magnitude:

| Operation | raw C cost | C++ RAII cost | C++ overhead |
|---|---:|---:|---:|
| transient scalar resultset access | 0.02 µs | 0.06 µs | about 0.04 µs per access |
| owned scalar create/free | 0.27 µs | 0.59 µs | about 0.32 µs per object |
| scalar clone/free | 0.29 µs | 0.63 µs | about 0.34 µs per object |
| shared `Connection` copy/destroy | negligible | 0.01 µs | about 11 ns per copy |

Those per-operation figures look large in ratio, but they shrink quickly once real Oracle work is involved:

| Workload | raw C | C++ RAII | C++ overhead |
|---|---:|---:|---:|
| fetch 10000 rows, 3 typed getters per row (local database) | 7.66 ms | 8.59 ms | about 12% |
| create 1000 temporary CLOBs (one server round trip each) | 83.9 ms | 85.5 ms | about 2% |
| full mass ownership tree (creation and teardown) | 88.2 ms | 90.7 ms | about 3% |

The fetch loop is the worst realistic case: the database is local, the rows are tiny, and every row builds three typed values. With a remote server or wider rows, the network and the server dominate even more.

The transient-access comparison still has the largest relative difference — roughly 2.5–3× in that benchmark — because the raw C getter only returns a borrowed pointer while the C++ expression constructs and destroys a complete lifetime-managed wrapper. The absolute cost is small: since v5 resultset pinning, repeated access to the same column reuses a pinned control block instead of rebuilding a wrapper every time, which cut the transient cost by about an order of magnitude during v5 development.

A diagnostic decomposition of that transient-wrapper cost gives approximately:

| Component | Typical cost |
|---|---:|
| control-block allocation/destruction | about 0.12 µs |
| handle-store registration/removal increment | about 0.12–0.16 µs |
| parent/child registration/removal increment | about 0.08–0.11 µs |

The control block itself is compact — 88 bytes for scalar types, down from 112 in early v5 development.

The cost remains linear with the number of live objects. In a stress tree containing thousands of environment-owned dates and connection-owned temporary CLOBs, the stable client-side measurements were approximately:

| Mass-tree phase | Typical overhead per child object |
|---|---:|
| date creation/registration | about 0.27 µs |
| environment cascade and date release | about 0.21 µs |
| destruction of post-cascade null wrapper shells | about 0.06 µs |
| aggregate child teardown | about 0.27 µs |

Increasing the number of live child objects did not show superlinear growth. The per-object cost stayed in the same range.

Multithreaded transient churn scales well. In an extreme test where threads continuously created and destroyed transient scalar wrappers, aggregate C++ cost *decreased* from roughly 0.07 µs per access with one thread to about 0.023 µs with four threads — the sharded store and pinning do their job.

Children of one shared parent scale less well. Every scalar you create from an environment — `Date`, `Number`, `Timestamp`, `Interval`, and their copies and clones — is a child of that environment. With one environment and many threads, which is the usual layout, all of those objects link into the same parent. The environment's sharded child list removes most of the lock contention; what remains is the update of the parent's reference counts on every link. Measured with no Oracle work at all, linking and unlinking costs about 0.18 µs with one thread; four threads sharing the environment cost about 0.15–0.16 µs aggregate per object (about 0.35 µs before sharding), against about 0.05 µs with distinct parents.

In real object creation this C++ cost is partly hidden by a larger one underneath: object allocation on a shared environment serializes inside the Oracle client layer itself. Raw C creation and destruction, with no C++ code involved, degrades from about 0.24 µs per object with one thread to 0.92 µs with four.

What this overhead buys is substantial:

- child wrappers are invalidated instead of dereferencing freed Oracle handles;
- parent destruction releases dependent resources in the correct order;
- duplicate wrappers for the same raw handle share one owner instead of double-freeing it;
- copies and clones receive the correct environment or connection lifetime;
- explicit cleanup remains deterministic even when wrapper objects outlive their parent.

For ordinary database code, network and server execution normally dominate these sub-microsecond costs. The overhead becomes visible only in tight client-side loops that create large numbers of short-lived wrappers — for example repeatedly wrapping the same scalar value in a fetch loop. In such code, fetch or copy the value once and reuse it rather than recreating wrappers unnecessarily. Do not work around the tracking model itself: it is the mechanism that makes the lifetime guarantees possible.

## Explicit release — `Close()` on connections and pools

Automatic release happens when the last shared wrapper for a control block is released. `Close()` is different: it is an explicit operation on the underlying resource, not merely the loss of one wrapper share.

For a connection or pool, `Close()` invalidates the shared control immediately. Every wrapper sharing it observes a null/closed object, and the underlying Oracle resource is still released exactly once:

```cpp
ocilib::Connection con(ocilib::AuthInfo(env, usr, pwd), db);
ocilib::Connection alsoCon = con;   // same underlying connection

con.Close();                        // closes/invalidates the shared control now

// con and alsoCon are both null here; neither can use the connection
```

For a connection obtained from a pool, closing the connection returns it to the pool rather than necessarily severing the physical server session. The wrapper invalidation rule is the same: all wrappers sharing that connection control become closed.

Closing a pool invalidates the pool control and cascades to live child objects belonging to it. As always, the control-block machinery ensures that the underlying Oracle resource is released once even when several wrappers exist.

!!! note "LOB and file `Close()` operations are unrelated"
    `Lob::Close()` and `File::Close()` are Oracle object-state operations. They close an opened LOB or server file, but they do not destroy the C++ wrapper, free the locator handle, or invalidate other wrappers. Do not confuse them with `Connection::Close()` or `Pool::Close()`.

## Try it yourself

1. Copy a `Connection` into a second variable, `Close()` the first — verify
   that both wrappers become null, because closing is an operation on the shared
   underlying connection.
2. Call `stmt.GetConnection()` twice and compare with `==` — same underlying
   control block, courtesy of the handle store.
3. Let a `Resultset` outlive… nothing — observe it becomes unusable after its
   `Statement` is released: borrowed handles don't own their parents.

## Common pitfalls

- **"Copies are deep"** — they aren't: `ocilib::Connection b = a` shares the
  session; `b`'s use affects `a` (same transactions, same state). Use `Clone()`
  on value/content types for an independent copy — LOB, BFILE, and REF types
  have no `Clone()` at all; their `Assign()` method duplicates only the
  locator/reference, never the target.
- **Wrapping a C-made environment's handles** — the store only exists under
  `ocilib::Environment`; mixed C/C++ ownership is unsupported.
- **Keeping children after freeing the parent** — the cascade frees them for
  you, but the wrapper objects then hold closed handles; check with
  `if (wrapper)` before reuse.
- **Expecting `Close()` to affect only one wrapper** — for connections and
  pools it invalidates the shared resource control, so every copy becomes closed.
- **Confusing unrelated close operations** — `Lob::Close()` and `File::Close()`
  change Oracle object state; they do not free the wrapper or locator handle.

## Recap

- C++ wrappers share a control block; the last `shared_ptr` out frees the OCI
  handle unless explicit closure or parent cascade teardown already did —
  copies share rather than duplicate, except for the scalar value types
  documented in [copying and cloning](copy-clone.html).
- Owned handles are freed on release; borrowed ones (getters, raw-pointer
  constructors) are never freed by the wrapper.
- The environment's handle store deduplicates wrappers — one control block per
  raw handle — and requires `ocilib::Environment`-created environments.
- Freeing cascades down the parent/child tree; `Connection::Close()` and
  `Pool::Close()` invalidate the shared resource immediately for every wrapper.
- Environment teardown cascades the tree then drains the store; wrappers that
  outlive their environment become inert shells that throw if used.
- Automatic tracking has a measurable but linear sub-microsecond cost per object;
  in exchange, wrappers are invalidated safely instead of dangling.

**Next:** what copying really means for each type —
[copying, assigning, and cloning](copy-clone.html).
