---
title: AQ — async dequeue & named agents
navtitle: Async dequeue & agents
part: 7
level: advanced
demos: [queue_async.c]
---

# AQ — async dequeue & named agents

**Objectives** — by the end of this page you will be able to:

- register dequeue callbacks instead of polling
- create named `OCI_Agent` consumers/producers
- unsubscribe cleanly

## Concepts

Polling wastes round-trips.

**Subscribing** your dequeues once lets Oracle call your callback when a message arrives — needs the environment's events flag (like all async features):

:::sample
```c
void on_message(void *ctx, OCI_Dequeue *deq)
{
    (void) ctx;

    OCI_Message *msg = OCI_DequeueGet(deq);        /* the message that woke us */
    if (msg)
    {
        OCI_Object *obj = OCI_MessageGetObject(msg);
        printf("got: %s\n", OCI_ObjectGetString(obj, OCI_TEXT("TITLE")));
        /* msg belongs to deq — do not call OCI_MessageFree() */
    }
}
```

```cpp
void on_message(Dequeue& deq)
{
    Message msg = deq.Get();                     /* the message that woke us */
    if (msg)
    {
        Object obj = msg.GetPayload<Object>();
        std::cout << "got: " << obj.Get<String>("TITLE") << "\n";
    }
}
```
:::

The examples below set immediate dequeue visibility, so each remove-mode dequeue inside the callback is an independent transaction. With the default on-commit visibility, the consumer workflow must commit the dequeue instead.

:::sample
```c
OCI_Environment *env = OCI_EnvironmentCreate(err, NULL, NULL, OCI_ENV_EVENTS);
/* … multi-consumer queue table/queue started, dequeues created … */

OCI_DequeueSetConsumer(deq1, OCI_TEXT("C1"));
OCI_DequeueSetNavigation(deq1, OCI_ADN_FIRST_MSG);
OCI_DequeueSetVisibility(deq1, OCI_AMV_IMMEDIATE);

OCI_DequeueSetConsumer(deq2, OCI_TEXT("C2"));
OCI_DequeueSetNavigation(deq2, OCI_ADN_FIRST_MSG);
OCI_DequeueSetVisibility(deq2, OCI_AMV_IMMEDIATE);

OCI_Dequeue *deqs[2] = { deq1, deq2 };
OCI_EnvironmentSetSubscriptionPort(env, 9998);      /* optional fixed port */
OCI_DequeueSubscribe(con, deqs, 2, 0, on_message, NULL);  /* async! */

/* … later … */
OCI_DequeueUnsubscribe(deq1);
OCI_DequeueUnsubscribe(deq2);
```

```cpp
Environment env(Environment::Events);               /* events required */
/* … multi-consumer queue table/queue started, dequeues created … */

deq1.SetConsumer("C1");
deq1.SetNavigation(Dequeue::FirstMessage);
deq1.SetVisibility(Dequeue::Immediate);

deq2.SetConsumer("C2");
deq2.SetNavigation(Dequeue::FirstMessage);
deq2.SetVisibility(Dequeue::Immediate);

std::vector<Dequeue> deqs{deq1, deq2};
env.SetSubscriptionPort(9998);                      /* optional fixed port */
Dequeue::Subscribe(con, deqs, 0, on_message);       /* async! */

/* … later … */
for (auto& dq : deqs) dq.Unsubscribe();
```
:::

## The Agent — named endpoints

An `Agent` is a named producer/consumer identity. You do **not** need an agent object merely to consume as `"C1"` — `OCI_DequeueSetConsumer` takes the consumer name directly. Agent objects are needed when identity must be passed as a handle: sender, recipient list, or listen list.

:::sample
```c
OCI_Agent *agents[2] = {
    OCI_AgentCreate(con, OCI_TEXT("C1"), NULL),
    OCI_AgentCreate(con, OCI_TEXT("C2"), NULL)
};

OCI_MessageSetConsumers(msg, agents, 2);   /* target these recipients */
OCI_EnqueuePut(enq, msg);

/* keep agents alive while the message may be enqueued/reused, then: */
OCI_AgentFree(agents[0]);
OCI_AgentFree(agents[1]);
```

```cpp
std::vector<Agent> agents;
agents.emplace_back(con, "C1", "");
agents.emplace_back(con, "C2", "");

msg.SetConsumers(agents);                  /* target these recipients */
enq.Put(msg);
```
:::

That's pub/sub on a multi-consumer queue: enqueue to a consumer list, and each named consumer gets its copy. Agent names can be up to 30 bytes; addresses use the form `[schema.]queue_name[@dblink]`.

## The async lifecycle

1. Create the environment with `OCI_ENV_EVENTS` / `Environment::Events`.
2. Optionally choose a fixed callback port before the first registration; if you
   do not, the Oracle client assigns one automatically.
3. Create dequeues and set consumer, navigation, visibility, and wait behavior.
4. Subscribe an array of dequeues with one `OCI_DequeueSubscribe` /
   `Dequeue::Subscribe` call. All entries are validated before any dequeue
   state changes; duplicates and already-subscribed dequeues are rejected.
5. When a message arrives, the callback receives the matching dequeue — not an
   `OCI_Event` — and `Get` retrieves the message.
6. Unsubscribe explicitly, or let `OCI_DequeueFree`/RAII unsubscribe the dequeue.
   To replace a subscription, unsubscribe first and then subscribe again; a
   second subscribe without an intervening unsubscribe fails instead of silently
   replacing the first registration.

If batch registration fails, OCILIB does not mark any of the dequeues as
subscribed and performs a best-effort rollback of partially registered Oracle
subscription handles. A failure can therefore be handled by correcting the
input and retrying the batch.

## Putting it together — the typical sequence

Async dequeue is a callback, not a loop:

1. **Register the callback** — `OCI_DequeueSubscribe(con, deqs, count, timeout,
   handler, ctx)` for the whole dequeue set.
2. **Receive the dequeue** — the handler signature is `void (*)(void *ctx, OCI_Dequeue *)`
   in C and `void (*)(Dequeue&)` in C++.
3. **Process the message** — call `OCI_DequeueGet`/`Get`, then use the normal
   message getters. The returned message remains owned by the dequeue.
4. **Unsubscribe or free** — `OCI_DequeueUnsubscribe` stops notifications;
   `OCI_DequeueFree` also unsubscribes automatically.

!!! tip "Hints"
    Callbacks are invoked by the Oracle client notification machinery — treat
    them as concurrent, keep them short, and defer heavy work; subscribe a
    dequeue set once, not once per message; and async notification is for
    consumers — producers still enqueue synchronously.

## Try it yourself

1. Subscribe one dequeue; enqueue 3 messages; count callback invocations.
2. Two named consumers — send targeted messages and verify routing.
3. Unsubscribe mid-stream and confirm callbacks stop.

## Common pitfalls

- **No `OCI_ENV_EVENTS`** — subscription registration fails; the flag is mandatory.
- **Implicitly replacing a subscription** — re-subscribing an already
  subscribed dequeue fails; call unsubscribe first when replacement is intended.
- **Freeing the message in the callback** — `OCI_DequeueGet` returns a
  message owned by the dequeue, not a copy owned by the caller.
- **Callback doing too much** — it's a notification context; dequeue quickly and
  defer heavy work.
- **Port conflicts** — an explicitly configured subscription port must be free
  and reachable; omit it to let the Oracle client assign one.

## Recap

- `OCI_DequeueSubscribe` + `OCI_ENV_EVENTS` → callback-driven consumption;
  consumer names route multi-consumer messages, while `OCI_Agent` handles are
  used for sender/recipient/listen lists.

**Next:** change notification — database events on any table.
