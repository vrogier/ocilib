---
title: Connection pooling
part: 5
level: intermediate
demos: [pool.c, pool.cpp]
---

# Connection pooling

**Objectives** — by the end of this page you will be able to:

- create a connection or session pool with `OCI_Pool`
- check out and release connections correctly
- size a pool with min/max/increment

## The pool

Creating an Oracle session is expensive — network handshake, authentication, server process.

A **pool** keeps a set of sessions warm so your app *borrows* a connection instead of connecting: checkout is instant, release returns the session to the pool alive and ready for the next borrower.

You create it once with an authentication object (see
[authentication methods](authentication.html)), a pool type and sizing, then hand
out connections on demand:

:::sample
```c
OCI_AuthInfo *auth = OCI_AuthInfoCreate(env);
OCI_AuthInfoSetCredentials(auth, usr, pwd);

OCI_Pool *pool = OCI_PoolCreate(
    auth, db,
    OCI_POOL_CONNECTION,       /* pool type          */
    2,                         /* min connections    */
    10,                        /* max connections    */
    1);                        /* grow by            */

OCI_AuthInfoFree(auth);        /* retained as copies at creation — safe to release */
```

```cpp
ocilib::Pool pool(
    ocilib::AuthInfo(env, usr, pwd), db,
    Pool::ConnectionPool,      // pool type
    2, 10, 1);                 // min, max, increment
```
:::

The pool reads its session mode from the authentication object **at creation
time** — it governs all pooled sessions uniformly; there is no per-checkout mode.

:::sample
```c
OCI_Connection *cn = OCI_PoolGetConnection(pool, NULL, NULL);  /* tag = NULL */
/* … work … */
OCI_ConnectionFree(cn);        /* returns to the pool — does NOT disconnect! */

OCI_PoolFree(pool);            /* closes all pooled sessions */
```

```cpp
{
    auto cn = pool.GetConnection();       /* check out */
    /* … work … */
}                                          /* released at scope exit */
// pool destructor closes the sessions
```
:::

## Two pool types

| C enum | C++ enum | What it pools | Pick when |
|--------|----------|---------------|-----------|
| `OCI_POOL_CONNECTION` | `Pool::ConnectionPool` | physical connections to the server | most apps — simple, server-agnostic |
| `OCI_POOL_SESSION` | `Pool::SessionPool` | server-side sessions (OCI session pool) | shared credentials + session tagging |

## Session tags — reuse the right session

Checkout accepts a **tag** — asking for a session *tagged* previously ([session tags](connection-attrs.html)) brings back that exact session: temp tables, PL/SQL package state survive the checkout.

An empty tag means "any free session".

## Per-checkout authentication

Checkout accepts an optional trailing authentication object — the session-specific
part of the configuration, while the pool carries the shared part. Sharding keys
are the simple case: routing directives differ per checkout, so they travel here
(see [sharding](sharding.html)).

The headline use is the n-tier middle-tier pattern: each checkout multiplexes a
*different end-user identity* through the proxy setters — one pool, many users,
full per-user auditing (see [authentication methods](authentication.html)).
Oracle only supports proxy sessions on heterogeneous pools, which inverts where
the credentials live:

:::sample
```c
/* no credentials at creation — the pool is heterogeneous */
OCI_AuthInfo *empty = OCI_AuthInfoCreate(env);
OCI_Pool *pool = OCI_PoolCreate(empty, db, OCI_POOL_SESSION, 2, 10, 1);
OCI_AuthInfoFree(empty);

/* each checkout: application server credentials + end-user identity */
OCI_AuthInfo *auth = OCI_AuthInfoCreate(env);
OCI_AuthInfoSetCredentials(auth, appserver_user, appserver_pwd);
OCI_AuthInfoSetProxyClientName(auth, OCI_TEXT("alice"));

OCI_Connection *cn = OCI_PoolGetConnection(pool, NULL, auth);
OCI_AuthInfoFree(auth);
```

```cpp
// no credentials at creation — the pool is heterogeneous
Pool pool(AuthInfo(env), db, Pool::SessionPool, 2, 10, 1);

// each checkout: application server credentials + end-user identity
AuthInfo auth(env, appserver_user, appserver_pwd);
auth.SetProxyClientName(OCI_TEXT("alice"));
Connection cn = pool.GetConnection("", auth);
```
:::

Validation rejects silently wrong usage up front:

- **credential overrides are rejected on connection pools and homogeneous
  session pools** — pools created with base credentials — because Oracle would
  silently ignore them;
- **proxy identities are rejected on homogeneous session pools** — Oracle does
  not support proxy sessions from them;
- **a non-default session mode is rejected** at checkout — the pool mode governs
  all its sessions;
- **sharding keys and proxy identities are rejected at pool creation** — they
  are inherently per-checkout material.


Use this table to choose where authentication material belongs:

| Scenario | Pool type | Material at pool creation | Material at checkout |
|---|---|---|---|
| Same database user, many reusable sessions | connection pool, or session pool when tagging/session reuse matters | base user/password | none |
| Application server proxying end users | session pool created **without** base credentials | none — heterogeneous pool | application-server credentials + proxy client identity |
| Shard-routed acquisition | pool type appropriate for the application topology | base credentials when identity is fixed; no sharding keys | sharding key / super-sharding key only |
| Token-authenticated pool | session pool | initial token and optional renewal callback | none — token material is pool-wide |
| Different database users through one pool | session pool created **without** base credentials | none — heterogeneous pool | user/password for the acquired identity |

Rule of thumb: **shared identity and pool-wide security material belong at creation;
routing directives and end-user identity belong at checkout.**

## Rules

- Freeing a pooled connection = **release**, not close. The same session can come
  back on the next checkout.
- Statements/resultsets die with the checkout as usual.
- The pool reports occupancy: `OCI_PoolGetBusyCount`/`OCI_PoolGetOpenedCount` /
  `GetBusyConnectionsCount()`/`GetOpenedConnectionsCount()`.

## Putting it together — the typical sequence

Connection pooling replaces "connect per operation" with "borrow, use,
return":

1. **Create the pool** — `OCI_PoolCreate` with connect string, min, max,
   increment — the pool owns the real connections.
2. **Get a session** — `OCI_PoolGetConnection` borrows one (blocks or fails at
   max); pass an authentication object as the trailing argument for per-checkout
   proxy identity or sharding keys (see
   [authentication methods](authentication.html)).
3. **Use it** — the borrowed `OCI_Connection` is a real session; run
   statements normally.
4. **Return it** — `OCI_ConnectionFree` on a pooled handle *returns* it to
   the pool, doesn't close it — that's the whole point.
5. **Free the pool** — `OCI_PoolFree` at shutdown drains the real
   connections.

!!! tip "Hints"
    `PoolGetConnection` blocks when the pool is empty — that's backpressure,
    not a bug; returned sessions keep their state — clear session attributes you
    set, or the next borrower inherits them; and pools are per-environment — one
    pool per database service, not per query.

## Try it yourself

1. Check out 3 connections, print `GetBusyConnectionsCount`/`GetOpenedConnectionsCount` after each.
2. Set a session tag, release, re-checkout with the tag — prove state persisted.
3. Compare 100 sequential `OCI_ConnectionCreate` vs 100 `PoolGetConnection` timings.

## Common pitfalls

- **Freeing the pool while connections are out** — check `BusyCount` first or release
  them all.
- **Expecting `ConnectionFree` to close** — pooled sessions stay open by design.
- **Pool per request handler vs one global pool** — one pool per process, shared.

## Recap

- `OCI_PoolCreate(auth, …)` → `OCI_PoolGetConnection(pool, tag, NULL)` → `OCI_PoolFree(pool)`
  releases.
- CONNECTION pools for speed, SESSION pools for stateful reuse via tags.

**Next:** tuning the pool — timeouts, no-wait, statement cache.
