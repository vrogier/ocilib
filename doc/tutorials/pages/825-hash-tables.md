---
title: Hash tables — OCI_HashTable
navtitle: Hash tables
part: 8
level: beginner
demos: [hashtable.c]
---

# Hash tables — the `HashTable` helper

**Objectives** — by the end of this page you will be able to:

- create and use OCILIB's public hash table helper
- store strings, ints, and pointers keyed by strings
- iterate its slots, entries, and multi-value chains correctly

## The hash table

A small public utility — case-insensitive string keys, values typed as string, int, or pointer — handy for caching metadata, building name→value maps, or deduplication in your app's code.

It's an OCILIB convenience, **not** an Oracle feature — a purely client-side container.

```c
OCI_HashTable *ht = OCI_HashTableCreate(env, 256, OCI_HASH_INTEGER);

OCI_HashTableAddInt32(ht, OCI_TEXT("SMITH"), 7369);
OCI_HashTableAddInt32(ht, OCI_TEXT("ALLEN"), 7499);
printf("%d\n", OCI_HashTableGetInt32(ht, OCI_TEXT("smith")));   /* keys are case-insensitive */
OCI_HashTableFree(ht);
```

| Function | Purpose |
|----------|---------|
| `OCI_HashTableCreate(env, size, type)` | allocate a slot array of `size`; type is `OCI_HASH_STRING`, `OCI_HASH_INTEGER`, or `OCI_HASH_POINTER` |
| `OCI_HashTableAddString` / `AddInt32` / `AddPointer` | append a value for a key |
| `OCI_HashTableGetString` / `GetInt32` / `GetPointer` | fetch the first value for a key |
| `OCI_HashTableLookup(ht, key, create)` | find the key's entry, optionally creating it |
| `OCI_HashTableGetValue` | first `OCI_HashValue` for a key |
| `OCI_HashTableGetSize` | number of slots in the table — **not** the number of stored keys |
| `OCI_HashTableGetType` | table value type |
| `OCI_HashTableGetEntry(ht, i)` → `OCI_HashEntry*` | head of the entry chain in slot `i` |
| `OCI_HashTableFree` | release keys, copied string values, entries, and values |

## Multiple values are appended

Adding the same key twice does **not** replace the old value. The implementation allows multiple values per key and appends each new value to that key's chain; the `Get*` functions return the first value in the chain. There is no public remove or replace API.

Keys and string values are **retained copies** inside the table. Pointer values are **retained borrowed references**: the table stores them as-is and does not own or free the pointed-to objects.

## Iterating

`OCI_HashTableGetSize` is the slot count. Each slot contains a chain of entries (collision chain), and each entry contains a chain of values. Iteration is therefore nested:

```c
for (OCI_UInt32 i = 0; i < OCI_HashTableGetSize(ht); i++)
{
    for (OCI_HashEntry *e = OCI_HashTableGetEntry(ht, i); e; e = e->next)
    {
        printf("key: %s\n", e->key);

        for (OCI_HashValue *v = e->values; v; v = v->next)
        {
            printf("  value: %d\n", v->value.num);   /* integer table */
        }
    }
}
```

The `OCI_HashEntry` and `OCI_HashValue` structures are public for this traversal, but their nodes are owned by the table. Do not free or rewrite them directly.

## Where it earns its keep

- Cache TypeInfo/column metadata per table name (avoid repeated describes).
- Index fetched rows by a key column for in-memory joins.
- Name → handler dispatch tables in tools.

**No C++ twin** — `std::unordered_map` does it better; the C++ API doesn't wrap the hash table.

## Putting it together — the typical sequence

`OCI_HashTable` is OCILIB's own client-side structure — no Oracle involved:

1. **Create** — choose slot count and one value type.
2. **Populate** — call the `Add*` function matching that type.
3. **Query** — call the matching `Get*` function or inspect the `OCI_HashValue` chain.
4. **Iterate** — walk slots, then entry chains, then value chains.
5. **Free the table** — pointer payloads remain your responsibility.

!!! tip "Hints"
    Keys are case-insensitive; `GetSize` is the slot count, not a population count; and choosing a larger slot count only reduces collision chains — it does not reserve or limit the number of keys.

## Try it yourself

1. Load `ename → empno` from `employees` into a hash; look up names in different letter cases.
2. Add two values for one key, iterate the key's value chain, and observe that both are retained.
3. Cache `OCI_ColumnGetName` results per table while building your `qtool` header.

## Common pitfalls

- **Treating `GetSize` as an entry count** — it is the number of hash slots.
- **Expecting replacement semantics** — duplicate adds append another value.
- **Mixing types** — a table created as `OCI_HASH_INTEGER` rejects string/pointer add and get calls.
- **Freeing pointer payloads too early or twice** — the table stores but does not own them.

## Recap

- `OCI_HashTable` = simple public C helper; case-insensitive string keys, string/int/pointer values, chained collisions, multiple values per key.
- Iterate slots → entries → values; free only the table handle.

**Next:** Checkpoint 7 — a CSV bulk loader comparing array binds vs direct path.
