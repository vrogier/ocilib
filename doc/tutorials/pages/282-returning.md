---
title: DML RETURNING — generated values without extra queries
navtitle: DML RETURNING
part: 3
level: intermediate
demos: [returning.c, returning.cpp]
---

# DML `RETURNING … INTO` — values back from DML

**Objectives** — by the end of this page you will be able to:

- get back generated keys/values with `RETURNING … INTO` in one round-trip
- declare output targets with the `OCI_StatementRegister*` family
- understand why returned values arrive as a resultset

## Concept — the DML answers back

`INSERT/UPDATE/DELETE … RETURNING col INTO :v` returns post-change values —
generated keys, column defaults, trigger output — in the **same** round-trip as
the DML itself. No `insert` then `select` two-step, no race with other sessions.

The targets are declared as **registered output placeholders** — and the values
come back as a **resultset** you fetch normally:

:::sample
```c
OCI_StatementPrepare(st, OCI_TEXT("update employees set sal = sal * 1.1 "
                      "returning empno, sal into :id, :new_sal"));

OCI_StatementRegisterInt32(st, OCI_TEXT(":id"));
OCI_StatementRegisterDouble(st, OCI_TEXT(":new_sal"));

OCI_StatementExecutePrepared(st);

OCI_Resultset *rs = OCI_StatementGetResultset(st);      /* rows returned by RETURNING */
while (OCI_ResultsetFetchNext(rs))
{
    printf("emp %d → new sal %.2f\n",
           OCI_ResultsetGetInt32(rs, 0), OCI_ResultsetGetDouble(rs, 1));
}
```

```cpp
st.Prepare("update employees set sal = sal * 1.1 "
           "returning empno, sal into :id, :new_sal");
st.Register<Int32>(":id");       // template argument selects the target type
st.Register<Double>(":new_sal");
st.ExecutePrepared();
for (auto &&row : st.GetResultset().Rows())
{
    std::cout << row.Get<int>(0) << " -> " << row.Get<Double>(1) << "\n";
}
```
:::

## The register family — one per type

One `OCI_StatementRegister*` call per type — the same coverage as the bind family, but
declaring an **output** placeholder:

`OCI_StatementRegister{Int16,Int32,UInt16,UInt32,Int64,UInt64,Float,Double,
String,Raw,Number,Date,Timestamp,Interval,Lob,File,Object,Ref,Coll,Json,Vector,
Boolean}` — `RegisterBoolean` / `Register<bool>` covers `BOOLEAN` output
placeholders on 23ai. See [PL/SQL types](plsql-types.html#return-boolean-with-returning)
for a complete boolean `RETURNING` example.

In C++ the same method name covers them, but the target type must be explicit:
`st.Register<Int32>(":id")`, `st.Register<bool>(":flag")`, and so on. Types
that need extra metadata use the corresponding overload — strings/raw sizes,
timestamp/interval subtypes, and object/reference `TypeInfo`.

Why not just an OUT bind? Because `RETURNING` can produce **multiple rows**
(`update … returning` fires once per affected row) — a resultset is the natural
container, so the API models it that way.

!!! important "Register, don't bind"
    `RETURNING … INTO` targets are declared with `OCI_StatementRegister*` — not
    `OCI_StatementBindXxx` with `OCI_BDM_OUT`. The direction-flag OUT binds are for
    PL/SQL procedure parameters; mixing the two families is the classic RETURNING
    mistake.

## Putting it together — the typical sequence

1. **Write the DML** with `returning col[, col…] into :a[, :b…]`.
2. **Register each target** — one `OCI_StatementRegister{Type}` per placeholder.
3. **Execute and fetch** — the returned values arrive as a resultset: one row per
   affected row, one column per `RETURNING` expression.

!!! tip "Hints"
    `RETURNING` beats "insert then select" for generated keys — one trip, one
    value, no concurrency window; don't expect a single row — multi-row DML
    returns one row *per affected row*; and `RETURNING` with array binds returns
    *arrays* of values — the bulk-DML pattern from Part 8.

## Try it yourself

1. Insert a row `returning empno into :id` where `empno` comes from a trigger/sequence —
   read the generated key without a second query.
2. `delete from employees where deptno = :d returning ename into :n` — list who left.
3. Update several rows and count the rows in the RETURNING resultset — compare with
   `OCI_StatementGetAffectedRows`.

## Common pitfalls

- **Using `OCI_StatementBindXxx` + `OCI_BDM_OUT` for RETURNING** — it's `OCI_StatementRegister*`;
  direction-flag OUT binds are for PL/SQL parameters.
- **Forgetting the fetch loop** — registered values live in the resultset, not in
  your variable.
- **Expecting a single row** — `RETURNING` on multi-row DML returns one row **per**
  affected row.

## Recap

- `RETURNING … INTO :x` + `OCI_StatementRegister{Type}` + normal resultset fetch =
  generated values without extra queries.
- One round-trip, no race — the canonical way to read generated keys.

**Next:** piecewise LONG handling with `OCI_Long`.
