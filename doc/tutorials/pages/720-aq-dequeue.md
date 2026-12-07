---
title: AQ — dequeueing messages
navtitle: Dequeueing messages
part: 7
level: intermediate
demos: [queue.c]
---

# AQ — dequeueing messages

**Objectives** — by the end of this page you will be able to:

- pull messages off a queue
- tune dequeue behavior: wait, navigation, visibility, consumer, correlation
- inspect message state and metadata

## The Dequeue endpoint

The `Dequeue` is the consuming endpoint — bound to the queue's TypeInfo+name like `Enqueue`, it pulls `Msg` objects off the queue.

Pulls are transactional by default: consuming a message marks it removed *inside your transaction* — commit to make it stick, rollback puts it back. With `OCI_AMV_IMMEDIATE`, a remove-mode dequeue is an independent transaction; browse mode never consumes the message.

:::sample
```c
OCI_Dequeue *deq = OCI_DequeueCreate(inf, OCI_TEXT("message_queue"));
OCI_Message *msg = OCI_DequeueGet(deq);               /* blocks per wait settings */
if (msg)
{
    OCI_Object *obj = OCI_MessageGetObject(msg);      /* payload as object */
    printf("%s\n", OCI_ObjectGetString(obj, OCI_TEXT("TITLE")));
    /* msg belongs to deq: it is reset/reused by the next OCI_DequeueGet() */
    OCI_ConnectionCommit(con);          /* finalize removal with default visibility */
}
```

```cpp
Dequeue deq(inf, "message_queue");
Message msg = deq.Get();                          /* blocks per wait settings */
if (msg)
{
    Object obj = msg.GetPayload<Object>();
    std::cout << obj.Get<String>("TITLE") << "\n";
    con.Commit();                      /* finalize removal with default visibility */
}
```
:::

## Dequeue options

| C function | C++ method | Meaning |
|------------|------------|---------|
| `OCI_DequeueSetWaitTime` | `SetWaitTime` | block this long for a message (0 = don't wait, -1 = forever) |
| `OCI_DequeueGetWaitTime` | `GetWaitTime()` | read it |
| `OCI_DequeueSetNavigation` | `SetNavigation` | `OCI_ADN_FIRST_MSG`/`OCI_ADN_NEXT_MSG`/`OCI_ADN_NEXT_TRANSACTION` — cursor behavior |
| `OCI_DequeueGetNavigation` | `GetNavigation()` | read it |
| `OCI_DequeueSetMode` | `SetMode` | remove, browse, lock, or remove-without-data |
| `OCI_DequeueGetMode` | `GetMode()` | read it |
| `OCI_DequeueSetVisibility` | `SetVisibility` | on-commit transaction vs immediate independent transaction |
| `OCI_DequeueGetVisibility` | `GetVisibility()` | read it |
| `OCI_DequeueSetConsumer` | `SetConsumer` | named consumer on multi-consumer queues |
| `OCI_DequeueGetConsumer` | `GetConsumer()` | read it |
| `OCI_DequeueSetCorrelation` | `SetCorrelation` | correlation pattern (`%`/`_` wildcards) |
| `OCI_DequeueSetRelativeMsgID` | `SetRelativeMsgID` | dequeue a specific message id |
| `OCI_DequeueSetAgentList` | `SetAgents` | candidate consumers for `Listen` |
| `OCI_DequeueListen` | `Listen` | which agent should dequeue (multi-consumer) |
| `OCI_DequeueSubscribe` | `Dequeue::Subscribe` | async callback (next page) |

## JSON payloads

For JSON queues, the payload comes back as a ready-to-use `OCI_Json` document —
no parsing step. Same ownership rules as object payloads: the document belongs to
the message, which itself belongs to the dequeue and is reset/reused by the next
`OCI_DequeueGet()` — extract what you need (or copy the document) before dequeuing
again.

:::sample
```c
OCI_Dequeue *deq = OCI_DequeueCreate(inf, OCI_TEXT("json_queue"));   /* inf = SYS.JSON */
OCI_Message *msg = OCI_DequeueGet(deq);
if (msg)
{
    OCI_Json *json = OCI_MessageGetJson(msg);
    if (json)
    {
        OCI_Char   buf[1024];
        OCI_Size   len = sizeof(buf) / sizeof(buf[0]);   /* in: capacity, out: written */
        if (OCI_JsonToText(json, 0, buf, &len))
            printf("%s
", buf);
    }
    OCI_ConnectionCommit(con);
}
```

```cpp
Dequeue deq(inf, "json_queue");                   // inf = SYS.JSON
Message msg = deq.Get();
if (msg)
{
    Json json = msg.GetPayload<Json>();
    std::cout << json.ToString() << "\n";
    con.Commit();
}
```
:::

!!! warning "JSON payload limitations"
    - **Dequeue mode `OCI_ADM_REMOVE_NODATA` does not work on JSON queues** — the
      dequeue fails inside the Oracle client with `ORA-21700` (verified on Oracle
      23ai; Oracle's own drivers have the same limitation). Use the default
      `OCI_ADM_REMOVE` or browse modes.
    - **Array dequeue operations are not supported** for JSON payloads (OCI
      limitation for the JSON type).
    - Scalar payload indicators are inert for JSON — OCI neither reads them on
      enqueue nor writes them on dequeue; OCILIB tracks the null-payload state
      internally instead, so `OCI_MessageGetJson()` simply returns `NULL` when
      the message carries no document.

## Which agent — `Listen`

For multi-consumer queues, first give the dequeue an agent list. `Listen` then waits for a message addressed to any of those agents and tells you *which* agent matched. Set that agent's name as the consumer before calling `Get`:

:::sample
```c
OCI_Agent *agents[2] = { c1, c2 };
OCI_DequeueSetAgentList(deq, agents, 2);

OCI_Agent *a = OCI_DequeueListen(deq, 5);   /* wait ≤5s for an agent signal */
if (a)
{
    OCI_DequeueSetConsumer(deq, OCI_AgentGetName(a));
}
```

```cpp
std::vector<Agent> agents{c1, c2};
deq.SetAgents(agents);

Agent a = deq.Listen(5);                    /* wait ≤5s for an agent signal */
if (a)
{
    deq.SetConsumer(a.GetName());
}
```
:::

The returned agent is owned by the dequeue. Do not free it or keep it across the next `Listen` call.

## Message metadata on the way out

Attempt count, enqueue time, state (READY/WAITING/PROCESSED/EXPIRED), id,
correlation, sender, original id, exception queue — everything needed for
poison-message handling and routing logic — see the [message properties table](aq-enqueue.html).

## Putting it together — the typical sequence

Dequeueing pulls a message — the read side:

1. **Dequeue** — `OCI_DequeueGet(deq)` blocks for the next message (or
   times out per `OCI_DequeueSetWaitTime`).
2. **Read the `OCI_Message`** — `OCI_MessageGet*` attributes: payload, sender,
   attempt count. The message belongs to the dequeue and is reused by the next
   `Get`; never call `OCI_MessageFree` on it.
3. **Acknowledge** — dequeue modes (`OCI_ADM_*`) decide whether the message is
   consumed, locked, confirmed without data, or just browsed.
4. **Repeat** — the dequeue loop is the consumer's heartbeat.

!!! tip "Hints"
    `OCI_ADM_REMOVE` marks the message removed (default), `OCI_ADM_BROWSE` peeks — choose
    per consumer role; `OCI_DequeueSetWaitTime` keeps the call from blocking forever —
    a zero wait returns immediately; and a high attempt count means repeated
    delivery — the poison-message signal to watch.

## Try it yourself

1. Dequeue with `SetWaitTime(0)` on an empty queue vs `SetWaitTime(-1)` after an enqueue.
2. Browse (peek) the same message twice with browse mode, then remove-mode get it.
3. Filter by correlation: enqueue two messages with different correlation ids and
   dequeue only one.

## Common pitfalls

- **Freeing the dequeued message** — it belongs to the dequeue, which reuses it
  on the next `OCI_DequeueGet` and releases it in `OCI_DequeueFree`.
- **Consumed message not committed** — with default on-commit visibility,
  rollback puts it back on the queue.
- **Misusing navigation** — `OCI_ADN_FIRST_MSG` positions retrieval at the
  first matching message and is required to start multi-consumer retrieval;
  `OCI_ADN_NEXT_MSG` is the default forward-cursor behavior.
- **Multi-consumer without consumer name** — no message is delivered.

## Recap

- `OCI_DequeueGet` pulls (respecting wait/navigation/mode/visibility/consumer);
  commit finalizes removal with default visibility; `OCI_DequeueListen` routes
  named consumers.

**Next:** async dequeue callbacks and `OCI_Agent` publish/subscribe.
