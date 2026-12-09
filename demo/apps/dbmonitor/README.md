# dbmonitor

Live database monitoring console, demonstrating OCILIB connection pools,
continuous query notification and multi-threaded event handling.

## Usage

```
dbmonitor user[/pwd]@db [--interval seconds] [--notify table ...]
```

## Features

- refreshing console dashboard: instance/session info, session counts
  by status (requires SELECT privilege on `v$session` — degrades gracefully
  without it), pool statistics
- optional continuous query notification: `--notify emp dept` prints change
  events (object, operation, rowid) as they happen
- connections are served from an OCILIB connection pool
- runs until Ctrl-C

## Examples

```
dbmonitor usr/pwd@//localhost:1522/freepdb1
dbmonitor usr/pwd@//localhost:1522/freepdb1 --interval 5 --notify employees departments
```

## Notes

The environment is created in threaded + events mode: notification callbacks
fire on Oracle client threads while the main thread refreshes the dashboard.
Console output is serialized with a lock (critical section on Windows,
pthread mutex elsewhere).

## Flavors

- `c/`   - C API version
- `cpp/` - C++ API version

## Demonstrated OCILIB APIs

| Area | C | C++ |
|---|---|---|
| Threaded + events mode | `OCI_ENV_THREADED`, `OCI_ENV_EVENTS` | `Environment` constructor mode flags |
| Connection pool | `OCI_PoolCreate`, `OCI_PoolGetConnection`, pool stats | `Pool` |
| Notifications | `OCI_SubscriptionCreate`, `OCI_Event*` notification callbacks | `Subscription` |
| Dashboard queries | `OCI_StatementExecute` on `v$instance`, `v$session` | `Statement` |
| Errors | error handler callback | exceptions |
