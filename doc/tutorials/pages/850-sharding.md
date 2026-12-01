---
title: Sharding — OCI_ShardingKey
navtitle: Sharding
part: 9
level: advanced
oracle: "12.2"
demos: [sharding.c, sharding.cpp]
sql: sharding.sql
---

# Sharding — the `ShardingKey`

**Objectives** — by the end of this page you will be able to:

- build sharding keys from typed column values
- connect with sharding keys, with or without a pool
- reuse and inspect key objects correctly

## The ShardingKey

Oracle Sharding splits one logical table across multiple physical databases
(**shards**). When a connection is established, the Oracle client can use a
sharding key — and optionally a super-sharding key in composite deployments —
to route the session to the shard holding the requested data.

An `OCI_ShardingKey` is **not** a connection string or opaque text key. It is a
structured, ordered list of typed column values. Append values in the declaration
order of the sharding key:

:::sample
```c
OCI_ShardingKey *skey = OCI_ShardingKeyCreate(env);
OCI_Number *num = OCI_NumberCreate(env);
OCI_NumberSetValue(num, OCI_NUM_INT32, &(int){42});

OCI_ShardingKeyAddNumber(skey, num);                        /* first key column  */
OCI_ShardingKeyAddString(skey, OCI_TEXT("GOLD"));            /* second key column */

/* optional super-sharding key for composite sharding */
OCI_ShardingKey *sskey = OCI_ShardingKeyCreate(env);
OCI_ShardingKeyAddString(sskey, OCI_TEXT("EUROPE"));
```

```cpp
Number num(env, 42);

ShardingKey skey(env);
skey.AddColumn(num);                              /* first key column  */
skey.AddColumn(String(OCI_TEXT("GOLD")));          /* second key column */

ShardingKey sskey(env);
sskey.AddColumn(String(OCI_TEXT("EUROPE")));
```
:::

| C function | C++ method | Purpose |
|------------|------------|---------|
| `OCI_ShardingKeyCreate` | `ShardingKey(env)` | create a key object on the environment (owned handle in C) |
| `OCI_ShardingKeyFree` | — (RAII) | release the key object |
| `OCI_ShardingKeyReset` | `Reset()` | discard all appended column values so the key can be reused |
| `OCI_ShardingKeyAddString` / `AddNumber` / `AddDate` / `AddTimestamp` / `AddRaw` | `AddColumn<T>` | append a typed key column in order |
| `OCI_ShardingKeyToText` | `ToString()` | base64 rendering of the encoded key values, useful for diagnostics |

Use the OCILIB type matching the Oracle key column family:

| Oracle key column family | C input | C++ input |
|---|---|---|
| `CHAR` / `VARCHAR2` / `NCHAR` / `NVARCHAR2` | `OCI_Char` string with `OCI_ShardingKeyAddString` | `String` |
| `NUMBER` / `INTEGER` / `FLOAT` and other numeric key types | `OCI_Number` with `OCI_ShardingKeyAddNumber` | `Number` |
| `DATE` | `OCI_Date` with `OCI_ShardingKeyAddDate` | `Date` |
| `TIMESTAMP` family | `OCI_Timestamp` with `OCI_ShardingKeyAddTimestamp` | `Timestamp` |
| `RAW` | bytes with `OCI_ShardingKeyAddRaw` | `std::vector<unsigned char>` |

C++ `AddColumn<T>` therefore supports exactly `String`, `Number`, `Date`,
`Timestamp`, and `std::vector<unsigned char>`. `ToText`/`ToString` is a rendering
of the already-encoded structured key; it is not how applications normally pass
the key to Oracle.

!!! note "Returned text lifetime"
    In C, the pointer returned by `OCI_ShardingKeyToText` belongs to the key
    object. It remains valid only until the next `ToText`, `Reset`, or `Free`
    call on that same key.

## Connecting with a shard key

The routing decision happens **during connection establishment** — which is why
sharding keys travel on the authentication object: they are part of the logon
material, alongside credentials (see
[authentication methods](authentication.html)). Use a shard-aware connect string
for the topology (typically the shard director/GSM global service); Oracle
performs the actual routing. Once established, the result is an ordinary
`OCI_Connection`:

:::sample
```c
OCI_AuthInfo *auth = OCI_AuthInfoCreate(env);
OCI_AuthInfoSetCredentials(auth, usr, pwd);
OCI_AuthInfoSetShardingKeys(auth, skey, sskey);   /* sskey may be NULL */

OCI_Connection *cn = OCI_ConnectionCreate(auth, db);
OCI_AuthInfoFree(auth);
```

```cpp
AuthInfo auth(env, usr, pwd);
auth.SetShardingKeys(skey, sskey);                // or SetShardingKeys(skey)
Connection cn(auth, db);
```
:::

On a non-sharded database the keys are accepted and the connection is
established normally.

## Pool variant

Sharded routing is inherently **per-checkout**: each acquisition can target a
different shard. The keys therefore go on the acquisition-time authentication
object — the optional trailing argument of the checkout call. The tag argument
follows the usual pool tagging rules (tagging is session-pool-only):

:::sample
```c
OCI_AuthInfo *auth = OCI_AuthInfoCreate(env);
OCI_AuthInfoSetShardingKeys(auth, skey, sskey);

OCI_Connection *cn = OCI_PoolGetConnection(pool, NULL, auth);
OCI_AuthInfoFree(auth);
```

```cpp
AuthInfo auth(env);
auth.SetShardingKeys(skey, sskey);
Connection cn = pool.GetConnection("", auth);
```
:::

Note the acquisition-time object carries **no credentials** here: keys are
routing directives, not authentication — the pool already authenticated its
sessions at creation time. As with regular pool checkouts, release the
connection with `OCI_ConnectionFree` (or C++ RAII) to return it to the pool.

## Putting it together — the typical sequence

Sharding adds routing values to the connection story:

1. **Create a key object** on the environment.
2. **Append typed column values** in the sharding-key declaration order; add a
   super-sharding key only when the topology uses composite sharding.
3. **Set the keys on the authentication object** and create or check out the
   connection with it — standalone or per-acquisition on a pool.
4. **Work normally** — routing has already happened when the session was established.
5. **Reset and reuse** key objects for subsequent connections when convenient.

Key objects are environment-scoped objects owned by the caller and are not single-use. Reuse them when
acquiring connections in a loop instead of allocating a fresh key each time:

:::sample
```c
OCI_ShardingKey *skey = OCI_ShardingKeyCreate(env);

for (int i = 0; i < count; i++)
{
    OCI_ShardingKeyReset(skey);
    OCI_ShardingKeyAddNumber(skey, customer_ids[i]);

    OCI_AuthInfoSetShardingKeys(auth, skey, NULL);
    OCI_Connection *cn = OCI_PoolGetConnection(pool, NULL, auth);
    /* ... use cn, then release it back to the pool ... */
    OCI_ConnectionFree(cn);
}

OCI_ShardingKeyFree(skey);
```

```cpp
ShardingKey skey(env);

for (const Number& customer_id : customer_ids)
{
    skey.Reset();
    skey.AddColumn(customer_id);

    auth.SetShardingKeys(skey);
    Connection cn = pool.GetConnection("", auth);
    // ... use cn; RAII returns it to the pool at the end of the iteration
}
```
:::

Do not mutate or reset a key concurrently while another thread is using it for a
connection acquisition.

## Try it yourself

1. On a sharded sandbox, connect with a key and verify which shard answered
   (for example with the shard-aware session context/views documented for your
   Oracle release).
2. Call `ToText`/`ToString` before and after `Reset` and compare the base64 output.
3. Connect with NULL keys against the same database and compare behavior.

## Common pitfalls

- **Wrong column order or type** — append exactly the key columns, in declaration
  order. Numeric key column types are all supplied through `OCI_Number`/`Number`.
- **Treating the key as text** — the base64 rendering is diagnostic output, not
  the input form expected by the connect calls.
- **Expecting mid-session rerouting** — keys influence connection establishment,
  not subsequent statements on an already established session.
- **Ignoring version requirements** — sharding requires Oracle client 12.2+ and
  a sharded database topology server-side.

## Recap

- `ShardingKey` = ordered typed key values, optionally plus a super-sharding key.
- Both ad-hoc connections and pool checkouts can be routed with keys.
- Routing happens at connect time; after that, use the connection exactly as usual.

**Next:** SODA — documents without SQL.
