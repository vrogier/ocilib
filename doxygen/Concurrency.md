# Concurrency

This page is the authoritative contract for using OCILIB from multithreaded
applications: what each environment threading tier guarantees, which objects
may be shared or used concurrently, and how errors behave per thread.

## Environment threading tiers

The threading behavior of OCILIB is scoped to the environment: it is fixed
at `OCI_EnvironmentCreate()` time from the mode flags and cannot change
afterwards. Three tiers exist:

| Tier | Mode flags | Guarantee | Cost |
|---|---|---|---|
| Non-threaded | `OCI_ENV_DEFAULT` | single-threaded use of the environment | none |
| Serialized threaded | `OCI_ENV_THREADED` \| `OCI_ENV_NO_MUTEX` | cross-thread use valid only under full external serialization of the whole environment | lowest of the threaded tiers |
| Shared threaded | `OCI_ENV_THREADED` | concurrent use of independent objects and domains | per-call synchronization internally |

Non-threaded mode is the right choice for single-threaded applications and
the fastest tier: OCI is created without threading support and OCILIB
engages no synchronization. Using such an environment from multiple threads
is outside the supported contract, even if the application believes it is
serializing accesses.

Serialized threaded mode is an advanced tier for multithreaded processes
whose environments are not shared concurrently. Oracle mutexes nothing, so
the whole environment serialization domain - the environment and every
handle derived from it - must be externally serialized by the application.
Within that constraint, synchronized cross-thread handoff is valid, and
distinct serialized environments may be used concurrently, normally one per
worker thread. Events, subscriptions and HA callbacks are incompatible with
this tier because OCI-owned callback threads violate external serialization.

Shared threaded mode is the general answer for multithreaded applications:
Oracle mutexes its own handles and OCILIB gives concurrent operations the
isolation they require. The sharing rules below apply to this tier.

Events imply shared threaded mode: creating an environment with
`OCI_ENV_EVENTS` engages threading even without `OCI_ENV_THREADED`, because
notification delivery is inherently concurrent. Note also Oracle's
process-wide rule: once any environment in the process is threaded, OCI
threading applies process-wide.

Oracle 21c introduced an improved client multithreading mode that
significantly reduces client-side mutex CPU cost under concurrency (it first
appears in the 21.3 client — there is no 21.2 — so it requires compiling
against a 21.3+ client SDK and running a 21.3+ client). It is enabled by
setting the `OCILIB_ENABLE_THREADED_V2` environment variable (measured: ~60%
throughput gain on concurrent pooled workloads; the concurrency contract is
unchanged — it is purely an implementation improvement).

**Most multithreaded production applications should enable it.** The typical
production shape — create the environment(s) once at startup, destroy at
process exit — is fully unaffected by the restriction below, and the gain is
free throughput on every concurrent workload.

**Restriction:** current clients corrupt their process-wide state when an
environment using the new mode that owned a connection is destroyed and
another environment is created afterwards — the recreation crashes inside
the Oracle client. The hazard is environment *recreation*, even strictly
sequential: applications that destroy an environment and create another one
afterwards (test harnesses, repeatedly connecting tools, plugin hosts) must
not enable it. OCILIB therefore keeps the classic implementation by default
rather than risk crashing the minority pattern.

## Object sharing rules

In shared threaded mode:

| Object | Shareable across threads | Concurrent use |
|---|---|---|
| Environment | yes, after construction and publication | as a root for independent operations |
| Connection/type pools | yes | concurrent checkout/return of distinct connections |
| Connection and everything derived from it | yes, but see the connection rule | no - one thread at a time |
| Distinct environment-created values (dates, timestamps, intervals, numbers, vectors, JSON) | yes | yes - distinct objects may be created, used and destroyed concurrently |

Two definitions matter:

- the **connection domain** is a connection plus every object derived from
  it or associated with its server session: statements, resultsets, columns,
  transactions, LOBs, files, longs, type information, object instances,
  collections, AQ objects, direct-path objects, SODA objects, subscriptions
  created from it, and dependent transient values;
- **independent objects** do not share a connection domain and are not
  copies, views or wrappers of the same underlying object. Distinct
  connections and distinct environment-created scalar values are the
  canonical examples.

The same mutable object must never be used concurrently, even for operations
that look read-only: OCI handles are opaque and OCILIB objects carry cached
mutable state. Cross-thread handoff is valid when the transfer is
synchronized so that all prior use happens-before any later use - mutexes,
queues, thread join, and pool checkout/return, which is the idiomatic
handoff mechanism.

## One connection, one thread at a time

Concurrent operations in the same connection domain are unsupported. This
specifically means no concurrent statements on one connection. A database
session carries transaction state, session state, failover state and
statement cache state, and Oracle's own blocking semantics serialize rather
than parallelize shared connections - so there is no parallelism to gain.
Parallel server work requires parallel sessions: the canonical threaded
design is one connection per worker thread, typically checked out of a
shared pool.

Configuration and mutation follow ownership: object properties may be
mutated by the thread currently owning the domain; environment-wide and pool
settings are configuration and should be established before worker threads
start; destruction of any object must not overlap any use of the object or
its domain.

There is one deliberate narrow exception: `OCI_ConnectionBreak()` may be
called from another thread while a thread is blocked inside the connection
domain - in shared threaded mode only. That is its designed purpose, and it
is the only intentional cross-thread operation on a busy connection.

## Environment-created values

Distinct scalar/value objects created from the environment - dates,
timestamps, intervals, numbers, vectors, JSON values - may be created, used
and destroyed concurrently in shared threaded mode. They have no connection
domain and no shared mutable state.

Environment format slots are the one refinement to the configuration rule:
distinct `OCI_FormatType` slots are independent storage slots and may be
updated concurrently, but the same slot remains an ordinary mutable object -
concurrent update of one slot is invalid, and a pointer returned by
`OCI_EnvironmentGetFormat()` is borrowed and must not be used after that
slot is changed.

## Error model

Application-facing error reporting is thread-local by design:

- each thread has its own last-error object: `OCI_GetLastError()` never
  reports another thread's error;
- the returned `OCI_Error` pointer is borrowed: it must not be shared
  across threads or retained beyond its documented lifetime;
- a registered error handler runs synchronously on the thread that raised
  the error.

Implementation note: internally, OCILIB gives each concurrent operation its
own OCI error handle for the duration of the call, as Oracle requires.
Concurrent operations therefore never overwrite each other's diagnostics -
which is what makes the sharing rules above meaningful in practice.

## Callbacks

Notification, AQ, high-availability and token-renewal callbacks are
concurrent callback contexts:

- they may be invoked on OCI-created threads or on arbitrary application
  threads acquiring objects, never on a thread the application chooses;
- they must be short and must not assume any application thread state;
- transient callback objects remain valid only for their documented
  callback lifetime;
- a callback must not use the parent connection domain concurrently with
  application threads. If callback work needs the parent connection (for
  example an AQ dequeue), the application must ensure no other thread is
  using that connection at the same time - otherwise use an independent
  connection. Connections dedicated to asynchronous subscriptions are best
  reserved for that purpose;
- a callback may freely use independent objects and connections, subject to
  the same contract;
- the lifetime and synchronization of user context data passed to callbacks
  is the application's responsibility: quiesce callbacks before freeing
  their context.

## C++ API notes

The C++ API inherits exactly the same object and domain rules. The automatic
lifetime machinery described in [C++ lifetime](CppLifetime.md) is thread-aware in
threaded mode, but changes nothing about operation concurrency:

- distinct wrapper objects sharing one control block follow normal
  `shared_ptr` ownership rules: copying and destroying distinct wrappers may
  race safely at the ownership-reference level;
- concurrent access to the same wrapper object remains invalid, as with any
  ordinary C++ object;
- lifetime coordination does not make concurrent member calls on the same
  underlying object valid: copies referring to one C handle are the same
  object for operation-concurrency purposes;
- if releasing the last wrapper share destroys the underlying object, that
  destruction must not overlap active use of the object.
