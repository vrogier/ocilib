@defgroup cpp_lifetime C++ lifetime
@{

@section cpp_lifetime_value Value of automatic lifetime management

The C++ API manages OCILIB handles through shared control blocks, an
environment-scoped handle store, and parent/child lifetime links.

This machinery provides the following guarantees:

- each owned handle is released exactly once: through explicit invalidation,
  parent cascade teardown, or release of the last wrapper share;
- wrappers for the same raw handle share one owner instead of double-freeing it;
- children are invalidated when their parent is released instead of dereferencing
  freed Oracle handles;
- dependent resources are released in the correct ownership order;
- copies and clones receive the correct environment or connection lifetime.

These guarantees are not zero-overhead. They require reference counting,
control-block allocation, handle-store registration/removal, parent/child
registration/removal, and synchronization in threaded environments.

@section cpp_lifetime_machinery How the machinery works

Every C++ wrapper object holds a `shared_ptr` share of a small control block
(88 bytes for scalar types) rather than the raw Oracle handle itself:

- the control block stores the raw `OCI_*` handle in an atomic slot. The
  first release operation swaps it to null atomically, so release is
  idempotent and race-free: `Close()`, explicit release, parent cascade and
  destruction of the last wrapper share can overlap in any order and the
  Oracle handle is still released exactly once;
- a single-shot parent claim links the control to its parent the first time
  a parented wrapper is created. Parent back-links are weak references, so a
  child does not keep its parent alive merely by navigating upward;
- each parent tracks its live children in a compact indexed vector guarded
  by a small mutex, with O(1) slot removal. The environment, which is the
  parent of every environment-created scalar and is therefore linked into by
  all threads at once, splits its child list into 8 cacheline-padded shards,
  each with its own mutex; each thread links into its own shard, and a child
  always unlinks from the shard it was linked into, whichever thread destroys
  it. When a parent is released, it cascades: every live child handle is
  nulled in the correct ownership order before the parent's own Oracle handle
  is released. Child entries are weak, so children can die in any order
  without being kept alive by the parent's tracking list;
- the environment owns a handle store: a table mapping raw `OCI_*` handles to
  their control blocks, split into 32 independently locked shards so that
  concurrent wrappers for distinct handles never serialize on one
  environment-wide lock. Whenever the C++ layer wraps a raw handle, the store
  deduplicates it: two wrappers for the same underlying object share one
  control block instead of double-owning it. Entries are weak references, so
  the store never extends object lifetimes;
- controls reach the store through a raw non-owning pointer. This is safe
  because the store strictly outlives every control that can reference it:
  environment destruction first cascades the whole object tree, then drains
  the store by invalidating every remaining registered handle, and only then
  releases the store itself (see the teardown precondition below).

The store and the parent/child tree are internal machinery. They never
change the public value semantics of wrappers.

@section cpp_lifetime_volatile Volatile views: fetched and collection object values

Object values returned by `Resultset::Get<T>()`, `Row::Get<T>()` and
`Collection<T>::Get()` — `Number`, `Date`, `Timestamp`, `Interval`, `Object`,
`Collection`, `Vector`, `Json`, the Lob types, `File` and `Reference` — are
volatile views, not snapshots. They borrow memory owned by the resultset or
collection:

- a resultset keeps one reusable wrapper per column, backed by fetch buffers
  that are overwritten as the fetch window advances. The returned object is a
  live view of the current row: fetching another row, reading the same column
  again, or releasing the resultset invalidates it.
- a collection reuses a single internal element object across accesses: reading
  any element invalidates the object returned by the previous access.

A retained view then silently reads wrong values — no exception, no crash
(while the owner lives). This mirrors the documented C borrowing rules, but
it is a sharper trap in C++ because the returned objects look like ordinary
value types. In particular, `Number n = rs.Get<Number>(0);` performs no copy:
move construction (or copy elision) transfers the view itself into `n`.

The retention rule: consume the value immediately, or call `Clone()` on the view
while it is still valid:

```cpp
Number n = rs.Get<Number>(0).Clone();
```

`Clone()` exists on `Number`, `Date`, `Timestamp`, `Interval`, `Object`,
`Collection`, `Vector` and `Json`, and produces an independent object parented
to the environment or connection — never to the transient resultset. For the
locator types (`Clob`, `NClob`, `Blob`, `File`, `Reference`), which have no
`Clone()` and whose plain copy shares the single locator handle, use `Assign()`:
it duplicates the locator into a client handle you own, still addressing the same
content. `XmlType`, Long types and cursor columns have no copy support: consume
them within the row scope only. Scalar types (integer, floating point, boolean,
`String`, `Raw`) are returned by value and are not affected.

@section cpp_lifetime_close Explicit invalidation and unrelated close operations

`Connection::Close()` and `Pool::Close()` are explicit operations on the
underlying shared resource. They invalidate the shared control immediately:
every wrapper copy observes a closed/null object, while the control-block
machinery still releases the Oracle resource exactly once.

For a standalone connection, closure closes the physical server session. For
a pooled connection, closure returns the session to its pool. Closing a pool
invalidates the pool and cascades to live child objects belonging to it.

`Lob::Close()` and `File::Close()` are unrelated Oracle object-state
operations. They close an opened LOB or server file but do not destroy the
C++ wrapper, free the locator handle, or invalidate other wrappers.

@section cpp_lifetime_cost Measured overhead

Reference measurements were made during OCILIB v5 development with the
repeatable benchmark in `scripts/benchmark/cpp-auto-lifetime-management`.
They are indicative orders of magnitude, not guarantees: results depend on the
machine, compiler, allocator, Oracle client/server, and workload.

Measurement environment: Windows 11 x64, Intel Core i7-10875H, MSVC 19.52,
Oracle client runtime 23.26.4, Oracle Database 23ai Free 23.6, release build.

Per-operation cost, single thread (median of 8 benchmark runs of the final
v5 code):

| Operation | raw C cost | C++ RAII cost | C++ overhead |
|---|---:|---:|---:|
| transient scalar resultset access | 0.02 µs | 0.06 µs | about 0.04 µs per access |
| owned scalar create/free | 0.27 µs | 0.59 µs | about 0.32 µs per object |
| scalar clone/free | 0.29 µs | 0.63 µs | about 0.34 µs per object |
| shared `Connection` copy/destroy | negligible | 0.01 µs | about 11 ns per copy |

The same overhead seen inside complete operations that include Oracle work:

| Workload | raw C | C++ RAII | C++ overhead |
|---|---:|---:|---:|
| fetch 10000 rows, 3 typed getters per row (local database) | 7.66 ms | 8.59 ms | about 12% |
| create 1000 temporary CLOBs (one server round trip each) | 83.9 ms | 85.5 ms | about 2% |
| full mass ownership tree (creation and teardown) | 88.2 ms | 90.7 ms | about 3% |

Concurrent cost (aggregate wall-clock time per operation, all threads together):

| Operation | threads | raw C | C++ RAII | C++ overhead |
|---|---|---:|---:|---:|
| transient scalar access, shared environment | 1 | 0.036 µs | 0.075 µs | 0.04 µs |
| transient scalar access, shared environment | 4 | 0.013 µs | 0.023 µs | 0.01 µs |
| owned scalar create/free, shared environment | 1 | 0.25 µs | 0.56 µs | 0.30 µs |
| owned scalar create/free, shared environment | 4 | 0.96 µs | 1.38 µs | 0.42 µs |
| owned scalar create/free, one environment per thread | 4 | 0.07 µs | 0.21 µs | 0.13 µs |

On a shared environment the 4-thread rows are dominated by serialization in the
Oracle client layer itself (raw C alone degrades from 0.25 to 0.96 µs); see
the scaling section below.

Transient scalar access is nearly free since v5 pinning (see below): the
resultset reuses the control block of a stable raw child handle instead of
rebuilding a wrapper on every access, cutting the cost by about an order of
magnitude compared with early v5 development. Even without pinning, the raw C
getter merely returns a borrowed pointer whereas the C++ expression
constructs and destroys a complete lifetime-managed wrapper.

A diagnostic decomposition of the transient-wrapper overhead gives
approximately:

| Component | Typical cost |
|---|---:|
| control-block allocation/destruction | about 0.12 µs |
| handle-store registration/removal increment | about 0.12–0.16 µs |
| parent/child registration/removal increment | about 0.08–0.11 µs |

These components are measured with diagnostic probes and carry amplified
run-to-run noise; they are orders of magnitude, not precise figures. The
control block itself shrank from 112 to 88 bytes during v5 development.

@section cpp_lifetime_scaling Scaling and cascade teardown

The cost is approximately linear in the number of live objects. In a stress
ownership tree containing thousands of environment-owned dates and
connection-owned temporary CLOBs, stable client-side measurements were
approximately:

| Mass-tree phase | Typical overhead per child object |
|---|---:|
| date creation/registration | about 0.27 µs |
| environment cascade and date release | about 0.21 µs |
| destruction of post-cascade null wrapper shells | about 0.06 µs |
| aggregate child teardown | about 0.27 µs |

Increasing the number of live child objects did not show superlinear growth.
The per-object cost stayed in the same range.

The handle store is internally sharded so that concurrent wrappers for
distinct handles do not serialize on one environment-wide lock. In an extreme
probe where threads continuously created and destroyed transient scalar
wrappers, aggregate C++ cost decreased from roughly 0.07 µs per access with
one thread to about 0.023 µs with four threads: the machinery scales well in
that probe. The transient-access overhead under concurrency collapses to a
few nanoseconds per access, because pinning (below) lets the C++ layer reuse
control blocks where repeated raw C access cannot. The sharded store also
has a small fixed per-environment memory cost.

Children of one shared parent scale less well than children of distinct
parents. Every scalar created from an environment (`Date`, `Number`,
`Timestamp`, `Interval`, and their copies and clones) is a child of that
environment, so in an application with one environment and many threads all
of them link into the same parent. The environment's sharded child list
removes most of the lock contention; what remains is the update of the
parent's reference counts on each link. Measured with no Oracle work at all,
the link-and-unlink cycle costs about 0.18 µs with one thread; four threads
sharing the environment cost about 0.15–0.16 µs aggregate per object (before
sharding: about 0.35 µs), against about 0.05 µs with distinct parents. Other
parents (connections, statements, resultsets) keep a single child-list lock:
they are normally used from one thread at a time.

In end-to-end object creation this C++ cost is partly hidden by a larger one
below the C++ API: object allocation on a shared environment serializes inside
the client layer itself. Raw C creation and destruction degrades from about
0.24 µs per object with one thread to 0.92 µs with four, with no C++ code
involved.

@section cpp_lifetime_env_teardown Environment teardown precondition

Destroying an `Environment` object while other threads are still using any
objects that belong to it is unsupported, exactly as in the underlying OCI
layer. When the environment is destroyed, it cascades its whole object
subtree and then invalidates every remaining registered handle; any wrapper
that outlives its environment becomes an inert shell that throws if used.
Dropping such shells after the environment is gone is safe and cheap.

@section cpp_lifetime_pinning Resultset transient pinning

Resultset column getters (for scalar object types such as `Date`, `Number`,
`Timestamp`, `Interval`, LOBs, objects, collections, references, vectors and
JSON) rely on a C-layer behavior: the getter of a given column returns the
same raw Oracle object handle for the whole life of the resultset. The C++
layer takes advantage of this stability by pinning one control block per
column handle on the resultset, so repeated access to the same column reuses
the existing control instead of allocating, registering and destroying a new
wrapper each time. In the lifetime benchmark this reduces the transient
access overhead by roughly an order of magnitude.

This is an internal optimization only. Correctness never depends on the C
reuse behavior: pin lookups are keyed by the exact raw handle and the pins
are dropped before the resultset define objects are released, so if the C
layer ever changed that behavior the only effect would be a fallback to the
regular creation path. The dedicated `ResultsetGetter_*` tests act as a
tripwire for this dependency.

Pinning does not change value semantics: because the underlying raw object
is shared, a wrapper held across `Resultset::Next()` follows the current
row, which is the pre-existing behavior for resultset objects.

@section cpp_lifetime_guidance Practical guidance

For ordinary database applications, network and server execution normally
dominate these sub-microsecond costs. The overhead becomes visible mainly in
tight client-side loops creating large numbers of short-lived wrappers.

In such code, fetch or copy a value once and reuse it rather than repeatedly
constructing wrappers for the same underlying handle. Do not bypass or weaken
the ownership model to avoid this cost: the tracking machinery is what makes
the C++ lifetime guarantees possible.

The C and C++ APIs remain alternative programming interfaces. Applications
requiring absolute manual control may choose the C API, but the two APIs must
not be mixed on objects belonging to the same environment.
@}
