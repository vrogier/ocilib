---
title: Advanced Queuing — queues & queue tables
navtitle: Queues & queue tables
part: 7
level: intermediate
demos: [queue.c]
sql: queue.sql
---

# Advanced Queuing — queues & queue tables

**Objectives** — by the end of this page you will be able to:

- define a payload type and queue table
- create, start, alter, stop and drop queues
- understand what `Enqueue`/`Dequeue` objects bind to

## What Oracle AQ is

**Advanced Queuing (AQ)** is Oracle's message-queuing system built *into the
database itself* — no external broker, no extra server, no additional product.
A queue is a database object, a message is a row, and sending or receiving a
message is database work like any other: transactional, durable, backed up,
replicated by Data Guard, and visible to SQL inspection.

The big idea is **decoupling**: a producer posts a message and commits — it does
not know or care who consumes it or when. A consumer picks the message up later
— seconds or days later, in the same database or from another machine. The
database guarantees the message survives crashes, restarts, and consumer
absence, because *it is just data in a table*. This makes AQ a natural fit for
asynchronous jobs, event propagation, workflow hand-off, and integration
patterns where a broker would otherwise be a separate infrastructure piece.

### The core concepts

- **Message** — the unit of communication. It has a *payload* (the business data)
  plus *properties* (priority, expiration, delivery delay, correlation id…).
  The payload is either a **typed object** (a schema `CREATE TYPE`, so messages
  are structured and self-describing), a **JSON document** (Oracle 21c+ native
  `JSON` type), or opaque **`RAW` bytes** for free-form content.
- **Producer / consumer** — roles, not objects. Any session can enqueue (produce)
  or dequeue (consume). **Agents** name producers/consumers explicitly in
  publish-subscribe scenarios.
- **Queue** — the named channel producers post to and consumers read from.
- **Queue table** — the underlying table where messages physically live. One
  queue table can host several queues, but every queue is tied to one payload
  type. Because messages are rows, their lifecycle is queryable: a message is
  `READY` (awaiting delivery), `WAITING` (delayed or being retried),
  `PROCESSED` (consumed, possibly retained for history), or `EXPIRED`.
- **Transactional semantics** — enqueue and dequeue are part of your database
  transaction. A posted message only becomes visible at `COMMIT`; a consumed
  message only disappears at `COMMIT`. Roll back, and the dequeue never
  happened — the message stays in the queue. No message is ever lost or
  duplicated by crashes *within* this model, which is the main reason to
  choose AQ over ad-hoc table polling.
- **Point-to-point vs publish-subscribe** — a *single-consumer* queue delivers
  each message to exactly one consumer; a *multi-consumer* queue (decided when
  the queue table is created) broadcasts each message to every subscriber,
  optionally filtered by per-consumer rules.
- **Exception queue** — the dead-letter destination. Messages that expire
  undelivered or fail too many dequeue attempts land there instead of
  vanishing, so poison messages can be inspected rather than silently lost.
- **Retention** — queues can keep already-consumed messages for a configurable
  time, giving you an audit/history trail for free.

### Where OCILIB fits

Oracle exposes AQ through the PL/SQL packages `DBMS_AQADM` (administration) and
`DBMS_AQ` (operations). OCILIB wraps the OCI-native AQ interface instead: queue
administration lives on the connection, and typed endpoint objects
(`Enqueue`/`Dequeue`) post and fetch messages without writing any PL/SQL — that
is what the rest of this part covers.

### The two server objects

Every queue needs two server-side objects:

1. **Queue table** — storage for messages of a given payload type (an object type,
   `JSON` for native JSON documents, or `RAW` for opaque payloads).
2. **Queue** — the logical channel over the table; must be *started* before use.

```sql
create type message_t as object (title varchar2(50), content varchar2(100));
```

## Creating the plumbing

In C the connection carries the queue-admin calls — create the storage table, then the
queue over it, then start it. In C++ they are **static** methods of the `Queue`/
`QueueTable` classes taking the connection as first argument:

:::sample
```c
OCI_QueueTableCreate(con, OCI_TEXT("message_queue_table"), OCI_TEXT("message_t"),
                     NULL, NULL, FALSE, OCI_AGM_NONE, NULL, 0, 0, NULL);
OCI_QueueCreate(con, OCI_TEXT("message_queue"), OCI_TEXT("message_queue_table"),
                OCI_AQT_NORMAL, 0, 0, 0, FALSE, NULL);
OCI_QueueStart(con, OCI_TEXT("message_queue"), TRUE, TRUE);   /* enqueue+dequeue */
```

```cpp
QueueTable::Create(con, "message_queue_table", "message_t", false);
Queue::Create(con, "message_queue", "message_queue_table");
Queue::Start(con, "message_queue", true, true);   // static admin methods
```
:::

| C function | C++ method | Purpose |
|------------|------------|---------|
| `OCI_QueueTableCreate` | `QueueTable::Create(con, …)` (static) | create storage |
| `OCI_QueueTableAlter` | `QueueTable::Alter` (static) | alter storage |
| `OCI_QueueTableDrop` | `QueueTable::Drop` (static) | drop storage |
| `OCI_QueueTableMigrate` | `QueueTable::Migrate` (static) | migrate storage |
| `OCI_QueueTablePurge` | `QueueTable::Purge` (static) | purge storage |
| `OCI_QueueCreate` | `Queue::Create(con, …)` (static) | create the queue |
| `OCI_QueueStart` | `Queue::Start` (static) | enable enqueue/dequeue |
| `OCI_QueueStop` | `Queue::Stop` (static) | stop it |
| `OCI_QueueAlter` | `Queue::Alter` (static) | alter it |
| `OCI_QueueDrop` | `Queue::Drop` (static) | drop it |

| C enum | C++ enum | Meaning |
|--------|----------|---------|
| `OCI_AQT_NORMAL` | `Queue::NormalQueue` | durable queue |
| `OCI_AQT_EXCEPTION` | `Queue::ExceptionQueue` | exception queue |
| `OCI_AQT_NON_PERSISTENT` | `Queue::NonPersistentQueue` | non-persistent |
| `OCI_AGM_NONE` | `QueueTable::None` | no grouping |
| `OCI_AGM_TRANSACTIONNAL` | `QueueTable::Transactionnal` | grouped by transaction |

## The client-side trio

Three objects bridge your program to a queue — and all hang off the payload's
`TypeInfo` (Part 6 pays off here: **AQ payloads are objects**):

- **TypeInfo** — the payload descriptor (`TypeInfo(con, "message_t", TypeInfo::Type)`).
- **Enqueue / Dequeue** — endpoints bound to the queue, one per direction
  (`EnqueueCreate(ti, name)` / `Enqueue(ti, name)`).
- **Msg / Message** — a message shell carrying an `Object` payload, a `Json`
  document (JSON queues), or raw bytes (RAW queues).

!!! note "JSON payloads (Oracle 21c+)"
    AQ queues can be declared with the native `JSON` payload type
    (`DBMS_AQADM.CREATE_QUEUE_TABLE(..., queue_payload_type => 'JSON')`). On the
    OCILIB side, describe the payload with `TypeInfoGet(con, "SYS.JSON", TypeInfo::Type)`
    — the canonical `SYS.JSON` spelling is required (user-defined synonyms of
    `SYS.JSON` are not recognized). Messages then carry `OCI_Json` documents
    instead of objects — see the enqueue/dequeue pages. Array dequeue operations
    are not supported for JSON payloads (OCI limitation).

## Putting it together — the typical sequence

AQ needs server setup before any client call:

1. **Create the server objects** — `OCI_QueueTableCreate` + `OCI_QueueCreate`
   + `OCI_QueueStart`, straight from the client (no PL/SQL needed).
2. **Create the endpoints** — `OCI_EnqueueCreate` / `OCI_DequeueCreate` bind to
   the queue by name, typed by the payload's `TypeInfo`.
3. **Enqueue/dequeue** — the two verbs, detailed on the next pages.

!!! tip "Hints"
    The queue must be *started* — `OCI_QueueStart` is the
    commonly-forgotten step; the payload type determines which OCILIB calls
    apply — `OCI_Object` payloads for typed queues, `OCI_Raw`/text for generic;
    and dequeue without a started queue hangs or errors — `GET_QUEUE_STATUS`
    server-side is the health check.

## Try it yourself

1. Create queue table + queue, start it, then `QueueAlter` the retention time.
2. `Purge` a test queue table after playing (careful — destructive).
3. Describe `user_queues` in SQL to confirm your OCILIB calls took effect.

## Common pitfalls

- **Queue not started** — `EnqueuePut`/`DequeueGet` fail until `QueueStart`.
- **Multiple consumers** — must be set at `QueueTableCreate`; can't be added later.
- **`OCI_AGM_TRANSACTIONNAL`** — message grouping needs it for group dequeues.

## Recap

- TypeInfo(payload) → QueueTable → Queue → Start → Enqueue/Dequeue endpoints.

**Next:** enqueue — building and posting messages.
