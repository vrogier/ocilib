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
and validate. The node API opens it up: every node in the parsed tree —
objects, arrays, strings, numbers, booleans, nulls — is a node you can inspect,
navigate (`GetParentNode`, `GetFieldByName`, `GetItem`), and, on a mutable
document, rewrite (`Set*` family, `SetField`, `AppendItem`).

The model matches the JSON spec exactly, which makes the mental mapping easy:
`JSON_VALUE` in SQL extracts a scalar the way `GetInt32`/`GetString` do on a
node; `JSON_QUERY` returns a fragment the way `GetObject`/`GetArray` return a
subtree. The difference is *where* the work happens — SQL filters rows
server-side, while the DOM API operates on the one document you already fetched,
with no round-trip. OCILIB keeps the DOM strictly client-side. Node handles have
a precise wrapper/document ownership contract (detailed below), and the
document's mutability flag gates every setter. The edit workflow is therefore
always: clone the fetched doc → `SetMutable` → navigate and modify → bind back.

## The JsonNode

A `Json` document is a tree of **nodes** — each node is one value (object, array,
string, number, boolean, binary, date/timestamp/interval, or null) carrying a type
tag (`OCI_JNT_*`). Ask the document for its root and walk from there:

:::sample
```c
OCI_JsonNode *root = OCI_JsonGetRoot(json);
OCI_JsonNode *emp  = OCI_JsonNodeGetFieldByName(root, OCI_TEXT("employee"));
OCI_JsonNode *name = OCI_JsonNodeGetFieldByName(emp,  OCI_TEXT("name"));

printf("%s\n", OCI_JsonNodeGetString(name, NULL));
OCI_JsonNodeFree(name);
OCI_JsonNodeFree(emp);
OCI_JsonNodeFree(root);  /* every node handle is owned by the caller, root included */
```

```cpp
JsonNode root = doc.GetRoot();
JsonNode emp  = root["employee"];                 /* or GetFieldByName        */
JsonNode name = emp["name"];

std::cout << name.GetString() << "\n";            /* RAII — nothing to free   */
```
:::

## Ownership and lifetime — wrapper versus DOM node

An `OCI_JsonNode*` is **not** the DOM node itself. It is a small wrapper around
a DOM node allocated in a document arena. Every successful C API call returning
an `OCI_JsonNode*` creates a distinct wrapper owned by the caller, including root and
navigation results; release each wrapper exactly once with `OCI_JsonNodeFree`.
Several wrappers may refer to the same underlying DOM node. In C++, `JsonNode`
RAII releases the wrapper for you, but the DOM lifetime rules are the same.
In C, the document must outlive every node wrapper obtained from it:
`OCI_JsonFree` destroys the DOM and invalidates all those wrappers. For an
owned C++ document, structural teardown releases dependent node wrappers before
the document. That teardown ordering does **not** extend the lifetime of a
volatile `Json` view fetched from a resultset: node wrappers obtained from such
a view must be consumed and released before the row advances or the resultset
is destroyed. To keep a fetched document beyond the row scope, call `Clone()`
while the view is valid and navigate the nodes of the clone.

A **detached** or **orphan** node is the root of a subtree that is not reachable
from the document root: it has no parent and is not itself the document root.
Created nodes start in this state. Nodes below an orphan are linked to that
orphan subtree; destroying the orphan destroys the whole subtree.

| Operation or state | Underlying DOM node state | Releasing the wrapper |
|---|---|---|
| `OCI_JsonGetRoot` / `Json::GetRoot` | Document root | Releases only the wrapper; the tree is unchanged |
| Navigation inside the document tree: `GetFieldByName`, `GetFieldByIndex`, `GetItem`, `GetParent`, `GetByPath` | Reachable from the document root | Releases only that navigation wrapper; other wrappers and the tree are unchanged |
| Navigation inside a detached subtree | Linked below the detached root | Releases only that wrapper, but the node dies if the detached root is destroyed |
| Creation: `OCI_JsonNodeCreate*` / `Json::Create*` before insertion | Detached orphan root | Also destroys the orphan DOM node and its descendants |
| Successful insertion or root assignment | Linked into the receiving tree | Releases only the wrapper; the inserted node remains in that tree |
| `OCI_JsonNodeCopy` / `CopyFrom` target | Preserves the target attachment state | The target wrapper remains valid and is repointed at the copy |
| Removed or replaced subtree | Destroyed by the DOM | No wrapper to that subtree remains valid |

Insertion functions (`OCI_JsonSetRoot`, `OCI_JsonNodeSetField`,
`OCI_JsonNodeSetItem`, `OCI_JsonNodeAppendItem`, `OCI_JsonNodeInsertItem` and
their C++ equivalents) **attach the same DOM node; they do not deep-copy it**.
The inserted node must belong to the same document and must be detached. After
a successful insertion you may release the wrapper immediately: the receiving
tree keeps the DOM node. If the receiving container is itself detached, the
inserted node remains part of that detached subtree until the container is
attached to the document. Detachment is enforced: attaching a node obtained by
navigation fails with `OCI_ERR_JSON_NODE_NOT_OWNED`, and attaching a node into
itself or its own subtree fails with `OCI_ERR_JSON_NODE_CYCLE`. If you need the
same value in two places, copy it explicitly — clone it with
`OCI_JsonNodeClone` in C or `Json::CloneNode` in C++ and insert the clone,
or copy into an existing node with `OCI_JsonNodeCopy` / `CopyFrom`.

Replacement and removal are destructive at the DOM level. Replacing the root,
replacing an existing field or array item, removing fields/items, clearing a
container, calling a scalar setter, or copying into a node with
`OCI_JsonNodeCopy` destroys the previous underlying DOM node. Any *other*
wrapper referring to that node or one of its descendants becomes invalid — it
must not be **used** after the mutation (undefined behavior), but it can always
be safely **freed**: wrapper destruction never queries the DOM, so a stale
wrapper going out of scope after the mutation is harmless. Releasing aliases
before the mutation remains good hygiene:

:::sample
```c
OCI_JsonNode *child = OCI_JsonNodeGetFieldByName(root, OCI_TEXT("child"));
/* inspect or update child here */
OCI_JsonNodeFree(child);                 /* released while still attached   */

OCI_JsonNodeRemoveField(root, OCI_TEXT("child"));
```

```cpp
{
    JsonNode child = root.GetField("child");
    // inspect or update child here
}                                        // destroyed while still attached

root.RemoveField("child");
```
:::

The same rule applies to aliases of a scalar node: a scalar setter replaces
the scalar DOM node and repoints only the wrapper on which it was called.
Within a detached subtree, destroying the wrapper that owns the detached root
destroys the whole subtree and invalidates the descendant wrappers: they must
not be used afterwards, though freeing them remains safe in any order.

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

JSON DOM strings are stored as UTF-8 regardless of the application charset.
OCILIB converts them to or from native `OCI_Char` strings and caches converted
getter values in the node wrapper. In wide-character builds this conversion cost
is inherent: in hot paths, reuse a fetched string while it remains valid and
avoid repeatedly rewriting the same node.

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
Object,Array}` — build detached nodes then attach them to a tree. Before
attachment the wrapper owns the detached DOM node; after attachment the
receiving tree owns it. Releasing the wrapper is required in C in both states,
but only the detached state destroys the underlying node.

## Navigation & deep ops

| C function | C++ method | Purpose |
|------------|------------|---------|
| `OCI_JsonNodeGetParent` | `GetParentNode()` | walk up |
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
   climb back up. In C every returned node wrapper is yours to free with
   `OCI_JsonNodeFree`; freeing a wrapper to an attached node leaves the tree
   unchanged.
4. **Read scalars** with `GetString`/`GetInt32`/`GetBoolean`/… — or `GetNumeric`
   for a `Number` when precision matters.
5. **Edit — only on a mutable document**: `Set*` replaces values, `SetField`/
   `AppendItem` grow containers. The workflow is always clone →
   `SetMutable` → modify → bind back.

!!! tip "Hints"
    In C a `JsonNode` handle is a small wrapper owned by the caller — not freeing it
    leaks the wrapper, and for a detached node it can also keep a whole orphan
    subtree alive. Attached tree nodes live and die with their document or with
    the removal/replacement operation that destroys them. Asking a node for the
    wrong type fails cleanly (FALSE / exception), so use `GetType` first when
    the schema isn't fully trusted; and use `GetFieldByName` defensively — a
    missing key returns NULL, not an empty node.

## Try it yourself

1. Parse the employee doc; print every field name via `GetFieldName`/`GetFieldByIndex`.
2. `GetByPath("$.employee.skills[1]")` vs manual `GetFieldByName`+`GetItem` — same node?
3. Build a fresh object node, append it into an array, `ToText` the result.

## Common pitfalls

- **Leaking node wrappers** — every node handle you extract or create, root
  included, is owned by the caller in C; free them all. C++ RAII covers wrapper
  destruction, but not the DOM invalidation rules.
- **Keeping wrappers across destructive mutation** — removal/replacement
  invalidates other wrappers to the affected subtree. Release or scope those
  wrappers before mutating.
- **Assuming insertion copies** — insertion attaches the same detached DOM
  node. Copy explicitly when you need a duplicate.
- **Editing immutable docs** — mark the document mutable first.
- **Indexing** — `node[i]`, iterators and all index-taking methods
  (`GetItem`, `GetFieldByIndex`) are 0-based uniformly.

## Recap

- `GetRoot` → typed node tree; scalar get/set, object field ops, array item ops,
  `GetByPath`, `CopyFrom`/`Equals`.

**Next:** user-defined types — `OCI_Object` and the object machinery.
