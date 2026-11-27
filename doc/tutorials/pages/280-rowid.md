---
title: ROWID — the fastest row address
navtitle: ROWID
part: 3
level: intermediate
demos: [rowid.c]
---

# ROWID — the fastest row address

**Objectives** — by the end of this page you will be able to:

- fetch a row's ROWID and bind it back for pinpoint access
- know exactly when a ROWID is safe to reuse — and when it silently isn't

## Concept — the physical address of a row

Every Oracle row has a `ROWID` pseudo-column: its physical on-disk address
(datafile, block, row slot). No index lookup is faster — selecting by ROWID goes
straight to the block.

There is **no dedicated ROWID type in OCILIB** — a ROWID is handled as a plain
string, exactly like on the SQL side:

- fetched with `OCI_ResultsetGetString()` (or any text output path)
- bound back with `OCI_StatementBindString()`

The buffer needs `OCI_SIZE_ROWID + 1` characters at most — the constant is defined
in `ocilib.h` for exactly this purpose.

## Example — fetch the address, reuse it

:::sample
```c
OCI_Char rid[OCI_SIZE_ROWID + 1];

OCI_ConnectionImmediate(cn,
    OCI_TEXT("select rowid from employees where empno = 7839"),
    OCI_ARG_TEXT, rid);                          /* ROWID arrives as plain text */

OCI_StatementPrepare(st,
    OCI_TEXT("update employees set sal = sal + 100 where rowid = :rid"));
OCI_StatementBindString(st, OCI_TEXT(":rid"), rid,
                        (OCI_UInt32) strlen((const char *) rid), OCI_BDM_IN);
OCI_StatementExecutePrepared(st);
```

```cpp
st.Execute("select rowid from employees where empno = 7839");
std::string rid;
if (st.GetResultset().Next())
{
    rid = st.GetResultset().Get<String>(0);   /* ROWID arrives as a string */
}

st.Prepare("update employees set sal = sal + 100 where rowid = :rid");
st.Bind(":rid", rid, BindInfo::In);
st.ExecutePrepared();
```
:::

A `ROWID` column inside a regular resultset (e.g. `select rowid, empno …`) also
arrives as a string — nothing special to configure.

## When a ROWID is safe — and when it isn't

A ROWID is a *physical* address, not a logical key. It is stable for the life of
the row **as long as the row doesn't move** — but these operations move rows:

- `ALTER TABLE … MOVE`, shrink space, partition moves
- export/import, table recreation — every row gets a **new** ROWID
- flashback / data pump restore scenarios

**Use it** for short-lived, same-session pinpoint access: fetch a row, then update
or re-read *that exact row* within the same unit of work. **Never** store it in
your own tables as a permanent reference, never use it across export/import.

!!! warning "ROWID is not a portable key"
    Any operation that physically moves rows invalidates stored ROWIDs silently —
    the address may later belong to a *different* row or to nothing. If you need a
    stable identity, use the primary key. ROWID is an optimization for immediate
    re-targeting, not an identity.

## Putting it together — the typical sequence

1. **Fetch the ROWID as a string** — `select rowid …` + `OCI_ResultsetGetString`
   or an immediate `OCI_ARG_TEXT` output.
2. **Bind it back** — `where rowid = :rid` for the fastest possible re-access,
   within the same unit of work.
3. **Discard it** — treat the value as a short-lived token, not data.

!!! tip "Hints"
    ROWID access beats even a primary-key index lookup — no index traversal at
    all; keep ROWID usage inside one transaction so a concurrent `MOVE`/shrink
    can't invalidate it behind your back; and remember `UROWID` exists for index-
    organized tables — same string treatment, different beast.

## Try it yourself

1. Run the demo pattern: fetch the ROWID of one employee, update salary by ROWID,
   verify with `OCI_StatementGetAffectedRows` == 1.
2. Compare timing of 10,000 updates `where rowid = :rid` vs `where empno = :n` on
   an indexed table — measure the difference.
3. Select `rowid` for rows of a table, run `alter table … move` in SQL*Plus, and
   observe that your stored values no longer match.

## Common pitfalls

- **Looking for a `GetRowid` getter** — there is none and none is needed: a ROWID
  is plain text, use the string getters.
- **Buffer too small** — use `OCI_SIZE_ROWID + 1`; hard-coding short arrays breaks
  on extended rowids.
- **Treating it as permanent identity** — see the warning above; physical addresses
  don't survive row movement.

## Recap

- ROWID = physical row address, exposed as a plain string — fetch with
  `OCI_ResultsetGetString`, bind with `OCI_StatementBindString`.
- Fastest possible re-targeting *within* a unit of work; never a durable reference.

**Next:** DML `RETURNING` — get generated values back in the same round-trip.
