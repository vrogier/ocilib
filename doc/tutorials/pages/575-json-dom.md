---
title: JSON DOM — OCI_JsonNode
navtitle: JSON DOM
part: 2
level: intermediate
oracle: "21"
demos: [json.c, json.cpp]
---

# JSON DOM — the `JsonNode` object

**Objectives** — by the end of this page you will be able to:

- navigate a JSON document node-by-node
- read and write every scalar node type
- manipulate objects and arrays
- query by path, compare and deep-copy nodes

## In context — the DOM under the document

The previous page treated a JSON document as one opaque value you load, bind,
and validate. `OCI_JsonNode` opens it up: every node in the parsed tree —
objects, arrays, strings, numbers, booleans, nulls — is a node you can inspect,
navigate (`GetParent`, `GetFieldByName`, `GetItem`), and, on a mutable
document, rewrite (`Set*` family, `SetField`, `AppendItem`).

The model matches the JSON spec exactly, which makes the mental mapping easy:
`JSON_VALUE` in SQL extracts a scalar the way `GetInt32`/`GetString` do on a
node; `JSON_QUERY` returns a fragment the way `GetObject`/`GetArray` return a
subtree. The difference is *where* the work happens — SQL filters rows
server-side, while the DOM API operates on the one document you already fetched,
with no round-trip. OCILIB keeps the DOM strictly client-side. Every node handle the API hands
you in C — root included — is a caller-owned wrapper you release with
`OCI_JsonNodeFree` (freeing a wrapper never alters the tree; in C++ RAII does
it for you) — and the document's mutability flag gates every setter. The edit workflow is therefore
always: clone the fetched doc → `SetMutable` → navigate and modify → bind back.

## The JsonNode

A `Json` document is a tree of **nodes** — each node is one value (object, array,
string, number, boolean, binary, date/timestamp/interval, or null) carrying a type
tag (`OCI_JNT_*`). The document owns the root; nodes you *extract* or *create*
(`GetFieldByName`, `GetItem`, `GetByPath`, `Create*`) are yours to free. Ask the
document for its root and walk from there:

:::sample
```c
OCI_JsonNode *root = OCI_JsonGetRoot(json);
OCI_JsonNode *emp  = OCI_JsonNodeGetFieldByName(root, OCI_TEXT("employee"));
OCI_JsonNode *name = OCI_JsonNodeGetFieldByName(emp,  OCI_TEXT("name"));

printf("%s\n", OCI_JsonNodeGetString(name, NULL));
OCI_JsonNodeFree(name);
OCI_JsonNodeFree(emp);
OCI_JsonNodeFree(root);  /* every node handle is caller-owned, root included */
```

```cpp
JsonNode root = doc.GetRoot();
JsonNode emp  = root["employee"];                 /* or GetFieldByName        */
JsonNode name = emp["name"];

std::cout << name.GetString() << "\n";            /* RAII — nothing to free   */
```
:::

## Scalars — get & set

| Type | C | C++ |
|------|---|-----|
| ints | `OCI_JsonNodeGetInt16/UInt16/Int32/UInt32/Int64/UInt64` + `Set…` | `GetNumeric<T>()` / `SetNumeric<T>()` |
| decimals | `OCI_JsonNodeGetFloat`/`GetDouble` + `SetFloat`/`SetDouble` | `GetNumeric<Float/Double>()` / `SetNumeric` |
| exact | `OCI_JsonNodeGetNumber` (`OCI_Number*`) / `SetNumber` | `GetNumeric<Number>()` / `SetNumeric` |
| string | `OCI_JsonNodeGetString` / `SetString` | `GetString()` / `SetString` |
| bool | `OCI_JsonNodeGetBoolean` / `SetBoolean` | `GetBoolean()` / `SetBoolean` |
| date/time | `OCI_JsonNodeGetDate`/`GetTimestamp`/`GetInterval` + `Set…` | `GetDate()`/`GetTimestamp()`/`GetInterval()` + `Set…` |
| binary | `OCI_JsonNodeGetBinary` / `SetBinary` | `GetBinary()` / `SetBinary` |
| null | `OCI_JsonNodeIsNull` / `SetNull` | `IsNullValue()` / `SetNull` |

The C integer/decimal getters are conversion wrappers over the number value:
they return `TRUE`/`FALSE` and write the converted value through an output
parameter.

## Objects & arrays

:::sample
```c
/* object ops */
OCI_JsonNodeGetFieldCount(node);
OCI_JsonNodeGetFieldByName(node, OCI_TEXT("key"));
OCI_JsonNodeGetFieldByIndex(node, i);         /* 0-based */
OCI_JsonNodeGetFieldName(node, i);
OCI_JsonNodeHasField(node, OCI_TEXT("key"));
OCI_JsonNodeSetField(node, OCI_TEXT("key"), value_node);
OCI_JsonNodeRemoveField(node, OCI_TEXT("key"));
OCI_JsonNodeRenameField(node, OCI_TEXT("old"), OCI_TEXT("new"));

/* array ops */
OCI_JsonNodeGetItemCount(node);
OCI_JsonNodeGetItem(node, i);                 /* 0-based */
OCI_JsonNodeSetItem(node, i, item);
OCI_JsonNodeAppendItem(node, item);
OCI_JsonNodeInsertItem(node, i, item);
OCI_JsonNodeRemoveItem(node, i);
OCI_JsonNodeRemoveItems(node, start, count);  /* range delete */
```

```cpp
/* object ops */
node.GetFieldCount();
node["key"];                                    /* field access             */
node.GetFieldByIndex(i);                        /* 0-based                  */
node.GetFieldName(i);
node.HasField("key");
node.SetField("key", value_node);
node.RemoveField("key");
node.RenameField("old", "new");

/* array ops */
node.GetItemCount();
node[i];                                        /* 0-based item access      */
node.SetItem(i, item);
node.AppendItem(item);
node.InsertItem(i, item);
node.RemoveItem(i);
node.RemoveItems(start, count);                 /* range delete             */
```
:::

## Building new nodes

:::sample
```c
OCI_JsonNode *s = OCI_JsonNodeCreateString(json, OCI_TEXT("plsql"), 0);
OCI_JsonNodeAppendItem(skills, s);
OCI_JsonNodeFree(s);            /* tree keeps the node — free your wrapper */
```

```cpp
JsonNode s = doc.CreateString("plsql");
skills.AppendItem(s);           // tree keeps the node — RAII drops your wrapper
```
:::

`OCI_JsonNodeCreate{,Null,Boolean,String,Number,Date,Timestamp,Interval,Binary,
Object,Array}` — build detached nodes then attach them to the tree.

## Navigation & deep ops

| C function | C++ method | Purpose |
|------------|------------|---------|
| `OCI_JsonNodeGetParent` | `GetParent()` | walk up |
| `OCI_JsonNodeGetByPath` | `GetByPath` | JSONPath lookup (`$.employee.skills[0]`; `node["key"]`/`node[i]` are single hops) |
| `OCI_JsonNodeGetJson` | `GetJson()` | owning document |
| `OCI_JsonNodeCopy` | `CopyFrom` | deep copy node → node |
| `OCI_JsonNodeEquals` | `Equals` | deep compare |
| `OCI_JsonNodeClear` | `Clear()` | empty object/array in place |

## The C++ way — the nice syntax

`Json`/`JsonNode` mirror everything, plus sugar:

```cpp
JsonNode root = doc.GetRoot();
JsonNode emp  = root["employee"];          /* field access, not GetFieldByName */
std::cout << emp["name"].GetString() << "\n";

emp["skills"][0].SetString("C++");         /* array indexing + setters */
for (auto&& n : emp)                       /* iterators walk fields/items */
{
    std::cout << n.GetType() << "\n";
}

auto num = emp["sal"].GetNumeric<Number>();/* covers exact Number too */
```

## Putting it together — the typical sequence

DOM work always starts from a document, then navigates down:

1. **Get the root** — `OCI_JsonGetRoot` on a document (yours, or a fetched one).
2. **Ask the node's type first** — `GetType` tells you object, array, string,
   number, boolean, or null. Every getter below depends on getting this right.
3. **Navigate**: `GetFieldByName` for named fields, `GetItem` for
   positional access, `GetFieldCount`/`GetItemCount` to loop, `GetParent` to
   climb back up. In C every returned node handle is yours to free with
   `OCI_JsonNodeFree` — the tree never notices.
4. **Read scalars** with `GetString`/`GetInt32`/`GetBoolean`/… — or `GetNumeric`
   for a `Number` when precision matters.
5. **Edit — only on a mutable document**: `Set*` replaces values, `SetField`/
   `AppendItem` grow containers. The workflow is always clone →
   `SetMutable` → modify → bind back.

!!! tip "Hints"
    In C a `JsonNode` handle is a small caller-owned wrapper — freeing it
    detaches nothing, but *not* freeing it leaks; the tree data itself lives
    and dies with its document; asking a node for the wrong type fails cleanly
    (FALSE / exception), so `GetType` first when the schema isn't fully
    trusted; and use `GetFieldByName` defensively — a missing key returns NULL,
    not an empty node.

## Try it yourself

1. Parse the employee doc; print every field name via `GetFieldName`/`GetFieldByIndex`.
2. `GetByPath("$.employee.skills[1]")` vs manual `GetFieldByName`+`GetItem` — same node?
3. Build a fresh object node, append it into an array, `ToText` the result.

## Common pitfalls

- **Leaking extracted nodes** — every node handle you extract or create, root
  included, is caller-owned in C; free them all. C++ RAII covers this.
- **Editing immutable docs** — mark the document mutable first.
- **Indexing** — `node[i]`, iterators and all index-taking methods
  (`GetItem`, `GetFieldByIndex`) are 0-based uniformly.

## Recap

- `GetRoot` → typed node tree; scalar get/set, object field ops, array item ops,
  `GetByPath`, `CopyFrom`/`Equals`.

**Next:** user-defined types — `OCI_Object` and the object machinery.
