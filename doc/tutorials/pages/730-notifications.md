---
title: Database change notification — OCI_Subscription & OCI_Event
navtitle: Change notification
part: 7
level: advanced
demos: [notification.c, notification.cpp]
---

# Database change notification — `Subscription` & `Event`

**Objectives** — by the end of this page you will be able to:

- register for change notifications on objects and rows (CQN)
- read event contents: type, object, rowid, operation
- scope notifications to specific statements

## The subscription and the event

**Continuous Query Notification** lets the database *push* events to your app when
data changes — no polling.

A `Subscription` is a registered interest: you subscribe on a connection, attach statements to scope it, and your handler fires when the watched objects change.

Each firing hands the handler an `Event` — a transient record telling you what changed. The event and the strings it returns are valid only while the callback is running; copy anything you need to keep.

The **events flag** at environment creation is mandatory. A subscription port is optional: configure one with `OCI_EnvironmentSetSubscriptionPort` before the first registration when you need a fixed port, or let the Oracle client assign one automatically.

:::sample
```c
void event_handler(void *ctx, OCI_Event *event)
{
    (void) ctx;

    const OCI_Char *rowid = OCI_EventGetRowid(event);

    printf("type=%u db=%s obj=%s\n",
           OCI_EventGetType(event), OCI_EventGetDatabase(event),
           OCI_EventGetObject(event));
    if (rowid)
    {
        printf("rowid=%s\n", rowid);
    }
}

OCI_Environment *env = OCI_EnvironmentCreate(err, NULL, NULL, OCI_ENV_EVENTS);
/* … connect … */
OCI_EnvironmentSetSubscriptionPort(env, 5468);   /* optional fixed port */

OCI_Subscription *sub = OCI_SubscriptionCreate(
    con, OCI_TEXT("sub-00"), OCI_CNT_ALL, event_handler, NULL, OCI_SRM_DEFAULT, 0);

OCI_StatementPrepare(st, OCI_TEXT("select * from employees"));
OCI_SubscriptionAddStatement(sub, st);       /* watch objects this stmt touches */

/* … when done … */
OCI_SubscriptionFree(sub);
```

```cpp
void event_handler(Event& event)
{
    std::cout << "type=" << static_cast<UInt32>(event.GetType())
              << " db=" << event.GetDatabaseName()
              << " obj=" << event.GetObjectName() << "\n";

    if (event.GetType() == Event::ObjectChanged)
    {
        std::cout << "operation=" << static_cast<UInt32>(event.GetObjectEvent())
                  << " rowid=" << event.GetRowID() << "\n";
    }
}

Environment env(Environment::Events);
/* … connect … */
env.SetSubscriptionPort(5468);          /* optional fixed port */

Subscription sub(con, "sub-00", Subscription::AllChanges, event_handler);
sub.Watch("select * from employees");   /* watch objects this query touches */

/* the subscription is unregistered and freed when its last owner goes away */
```
:::

## What an event carries

| C function | C++ method | Returns |
|------------|------------|---------|
| `OCI_EventGetType` | `Event::GetType()` | `OCI_ENT_OBJECT_CHANGED`, startup/shutdown, drop-database, or deregister event |
| `OCI_EventGetDatabase` | `GetDatabaseName()` | database that generated the event |
| `OCI_EventGetObject` | `GetObjectName()` | object that changed (`schema.object`) |
| `OCI_EventGetRowid` | `GetRowID()` | changed rowid when row-level detail is requested and available |
| `OCI_EventGetOperation` | `GetObjectEvent()` | insert/update/delete/alter/drop/generic operation — object-change events only |
| `OCI_EventGetSubscription` | `GetSubscription()` | owning subscription |

## Notification levels

| C enum | C++ enum | Granularity |
|--------|----------|-------------|
| `OCI_CNT_OBJECTS` | `Subscription::ObjectChanges` | object-level: "employees changed" |
| `OCI_CNT_ROWS` | `Subscription::RowChanges` | row-level: which ROWIDs changed |
| `OCI_CNT_DATABASES` | `Subscription::DatabaseChanges` | db-level events (startup/shutdown/drop) |
| `OCI_CNT_ALL` | `Subscription::AllChanges` | everything |

With row-level notifications, OCILIB invokes the handler once per changed row;
without them, object-change events are reported per changed object. The event
operation is meaningful only for `OCI_ENT_OBJECT_CHANGED` / `Event::ObjectChanged`.

The secure-notification mode flag (19.4+) requests client-initiated secure
notification — **wide builds hit a known Oracle client bug** on it; MBCS builds
are fine. In secure mode, do **not** configure a notification address or port on
the environment: the Oracle client rejects that combination with ORA-24912.

## Subscription management

- Attach prepared, not-yet-executed `SELECT` statements to scope the
  subscription to the objects they reference; `OCI_SubscriptionAddStatement`
  executes and registers the statement.
- Name/timeout/connection inspect the registration.
- In C, `OCI_SubscriptionFree` releases the server-side registration and the
  OCILIB handle. In C++, subscription wrappers share ownership; the last owning
  wrapper release performs the same teardown automatically. Environment cleanup
  unregisters subscriptions left behind.

## Putting it together — the typical sequence

Database change notification is a subscription + callback model:

1. **Create the subscription** — `OCI_SubscriptionCreate(con, name, type,
   callback, ctx, mode, timeout)`.
2. **Add statements** — prepare each `SELECT`, then pass it to
   `OCI_SubscriptionAddStatement` before executing it yourself; in C++,
   `Subscription::Watch(sql)` wraps that pattern.
3. **Get callbacks** — your handler fires when the data changes; the transient
   `OCI_Event` tells you what.
4. **Release** — `OCI_SubscriptionFree` cleans up server-side and client-side
   state in C; in C++ the last owning `Subscription` wrapper does it automatically.

!!! tip "Hints"
    The environment needs `OCI_ENV_EVENTS` at creation for notifications
    to work; callbacks are invoked by Oracle client notification machinery —
    treat them as concurrent and don't block them; and registration is
    query-scoped — you watch specific statements, not an abstract table name.

## Try it yourself

1. Register `OCI_CNT_ROWS` on `employees`, then `update` a row from SQL*Plus —
   watch the event arrive.
2. Subscribe with `OCI_CNT_DATABASES` and bounce a test instance (if you can).
3. Add a second statement and confirm both tables' events fire.

## Common pitfalls

- **No `OCI_ENV_EVENTS`** — registration fails; flag first.
- **Firewall blocks callback delivery** — in default server-initiated mode, the
  database must reach the client listener port whether you chose it or the
  Oracle client assigned it.
- **Expecting rowid on `OCI_CNT_OBJECTS`** — row-level data needs `OCI_CNT_ROWS`.
- **Keeping event strings after the callback** — copy them first; the event is transient.
- **wide + `OCI_SRM_SECURE_NOTIFICATION`** — known Oracle client limitation (v5 notes).

!!! tip "See it in a real application"
    `dbmonitor` — a live monitoring console (`demo/apps/dbmonitor/`) — combines connection pooling, continuous query notification and multi-threaded event handling into a refreshing dashboard. See the
    [demo applications appendix](appendix-demo-apps.html) for how to build and run it.

## Recap

- `OCI_SubscriptionCreate` + `OCI_SubscriptionAddStatement` →
  `event_handler(void *ctx, OCI_Event*)` receives matching changes; the event carries
  type/database/object/operation and, for row-level events, rowid.

**Next:** Checkpoint 6 — a job queue with workers and notifications.
