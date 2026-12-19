---
title: Copying, assigning, and cloning
navtitle: Copying and cloning
part: 0
level: intermediate
---

# Copying, assigning, and cloning

**Objectives** — by the end of this page you will be able to:

- distinguish handle sharing, value copying, deep copying, and locator duplication
- choose the correct copy operation in C and C++
- predict exactly what becomes independent after the copy
- avoid the common LOB, REF, object, and JSON copying traps

"Copy" does not mean one thing in OCILIB.

It may produce an independent value, another handle to the same underlying object, a deep copy of structured content, or merely another locator pointing at the same server-side bytes.

The correct answer depends on the type.

## Three different meanings of copy

| Meaning | Typical operation | Result |
|---|---|---|
| **Share a handle** | copy a normal C++ wrapper | both wrappers control the same underlying OCI handle |
| **Copy a value or content** | scalar/object/collection/JSON copying or cloning | destination has its own value or content |
| **Duplicate a locator/reference** | LOB/BFILE/REF assignment | destination is a separate client handle, but still points at the same target |

The C API makes the operation explicit.

You either copy into a destination handle you created first, or clone the source into a new handle in one call.

The C++ API adds one more distinction because copying a wrapper means different things per family: copying a resource handle (`Environment`, `Connection`, `Statement`, `Pool`, `Resultset`...) shares ownership of the same underlying handle through reference counting, while copying a value type (`Date`, `Number`, `Timestamp`, `Interval`, `Vector`, `Object`, `Collection<T>`, `Json`) deep-copies the content into an independent handle.

## Copying in the C API

C copying calls use destination first.

The verb tells you what kind of copy you get:

- **`Copy`** copies the source **value or content** into the destination — the destination owns an independent copy;
- **`Clone`** returns a **new handle** holding an independent copy of the source value or content — no destination to create first;
- **`Assign`** assigns a **locator or reference** — the destination handle is yours, but it still refers to the same underlying LOB content, file, or target object.

| Type | Copy call | What becomes independent? | Important caveat |
|---|---|---|---|
| `OCI_Date` | `OCI_DateCopy(dest, src)` | the complete date value | — |
| `OCI_Timestamp` | `OCI_TimestampCopy(dest, src)` | the complete timestamp value | — |
| `OCI_Interval` | `OCI_IntervalCopy(dest, src)` | the complete interval value | — |
| `OCI_Number` | `OCI_NumberCopy(dest, src)` | the complete numeric value | — |
| `OCI_Object` | `OCI_ObjectCopy(dest, src)` | object attribute content | internal LOB attributes initially share their locator/content until flush; REF attributes still identify the same target object |
| `OCI_Collection` | `OCI_CollectionCopy(dest, src)` | collection structure and element values | element values keep the semantics of their type; LOB/REF-like elements are not magically independent targets |
| `OCI_Json` | `OCI_JsonCopy(dest, src)` | the complete JSON document | — |
| `OCI_JsonNode` | `OCI_JsonNodeCopy(dest, src)` | the node content inside the destination document | `dest` is repointed to the copied node |
| `OCI_Vector` | `OCI_VectorCopy(dest, src)` | the complete vector content | — |
| `OCI_Lob` | `OCI_LobAssign(dest, src)` | only the locator handle | both locators address the same LOB content |
| `OCI_File` | `OCI_FileAssign(dest, src)` | only the BFILE locator handle | both locators name the same directory/file |
| `OCI_Reference` | `OCI_ReferenceAssign(dest, src)` | only the REF value/handle | both REFs point at the same object |

Scalar copying is the simplest case.

After copying a date, the two handles contain equal but independent values.

Changing one does not change the other:

:::sample
```c
OCI_Date *d1 = OCI_DateCreate(env);
OCI_Date *d2 = OCI_DateCreate(env);

OCI_DateSetDate(d1, 2026, 1, 15);
OCI_DateCopy(d2, d1);       /* destination first */
OCI_DateAddDays(d2, 1);       /* d1 is unchanged   */

OCI_DateFree(d1);
OCI_DateFree(d2);
```

```cpp
Date d1(env, true);
d1.SetDate(2026, 1, 15);

Date d2 = d1;                 /* independent value */
d2.AddDays(1);                /* d1 is unchanged   */
```
:::

Every `Copy` function in the table above has a matching `Clone` function — except the locator/reference types, which have no cloning at all.

`Clone` allocates the destination for you and returns it, which is one call instead of two or three.

For timestamps and intervals the difference is even bigger, because the create call needs the source subtype:

:::sample
```c
/* copying into an existing handle: create, query the subtype, copy */
OCI_Timestamp *t1 = OCI_TimestampCreate(env, OCI_TimestampGetType(src));
OCI_TimestampCopy(t1, src);

/* cloning: one call */
OCI_Timestamp *t2 = OCI_TimestampClone(src);
```

```cpp
Timestamp t2 = src.Clone();   // one call either way
```
:::

## Copying in the C++ API

In C++, what a copy constructor or `operator=` does depends on which of three families the type belongs to.
This table is exact — there are no other cases:

| Family | Types | Copy construction and `operator=` |
|---|---|---|
| **Value types** | `Date`, `Number`, `Timestamp`, `Interval`, `Vector`, `Object`, `Collection<T>`, `Json`, `AuthInfo` | **Deep copy** — the destination owns an independent value; mutating one never affects the other |
| **Resource handles** | `Environment`, `Connection`, `Pool`, `Statement`, `Resultset`, `Transaction`, `Subscription`, `Agent`, `Message`, `Enqueue`, `Dequeue`, `DirectPath`, `TypeInfo`, `Column`, `Event`, `Long`, `XmlType`, `JsonNode` | **Shared ownership** — both wrappers control the same underlying handle through reference counting; it is released when the last wrapper dies unless it has already been explicitly closed or invalidated |
| **Locator types** | `Blob`, `Clob`, `NClob`, `File`, `Reference` | **Shared ownership of the same locator** — copying does not even create a second locator; see below |

Some examples:

```cpp
Date d2 = d1;             // deep copy: d2 is independent of d1
Object o2 = o1;           // deep copy: independent object content
Json j2 = j1;             // deep copy: independent JSON document

Connection c2 = c1;       // SAME connection — not a second session
Statement st2 = st1;      // SAME statement handle

Blob b2 = b1;             // SAME locator handle — not even a second locator
```

Two consequences worth remembering:

- Copying a `Connection` never creates a session.
  If you need one, open a new connection.
- Copying a `Json` or an `Object` never shares content.
  If you actually want two references to the same document or object, you must share the wrapper instance itself (for example by pointer or reference), not copy it.

For value types, copy construction, copy assignment and `Clone()` all produce the same deep-copy result; `Clone()` remains the explicit, self-documenting spelling.

That independence is about content; wrapper lifetime remains type-dependent. Copies and clones are never tied to the transient statement or resultset they may have been fetched through. Scalar environment-backed values (`Date`, `Number`, `Timestamp`, `Interval`, `Vector`) follow the environment lifetime and may therefore outlive the fetching connection. `Object`, `Collection<T>` and `Json` follow the owning connection lifetime because their metadata and operations are connection-dependent: they survive statement teardown, not connection teardown.

`Object` and `Collection<T>` copies are deep for object and collection content, with the caveats already described for the C API: internal LOB attributes initially share their locator/content until flush, and REF attributes still identify the same target object.

### Locator types are a three-way distinction

For `Blob`/`Clob`/`NClob`, `File` and `Reference`, three different operations must not be confused:

| Operation | Result |
|---|---|
| `Blob b2 = b1;` or `b2 = b1;` | both wrappers share **the same locator handle** — one single OCI locator, reference counted |
| `b2.Assign(b1);` | `b2` owns a **distinct locator handle** that points at the **same LOB content** |
| (does not exist) | duplicating the LOB **content** itself — neither operation ever does this |

Use `Assign()` when you need a genuinely separate locator — for example to bind two independent locator handles — while accepting that both still address the same underlying content.

If the destination of `Assign()` is a default-constructed null wrapper, its handle is allocated first using the source connection or type information.

`JsonNode` has no `Clone()` — a node only exists within its document, so a cloned node could never be independent. Use `CopyFrom(src)` instead: it deep-copies another node's content into the existing node, preserving its position in the document tree — including across documents.

## Fetched values are views — when copies do NOT happen

Everything above describes copying *objects you already own*. One situation breaks
the pattern, and it is the most common one: reading values out of a resultset or
a collection.

Object values returned by `Resultset::Get<T>()`, `Row::Get<T>()` and
`Collection<T>::Get()` are **volatile views** — they borrow memory owned by the
resultset or collection and are valid only within the current row scope (for
resultsets) or until the next element access on the same collection. See the big
warnings in [Fetching rows](fetch-getters.html) and
[Collections basics](collections-basics.html) for the exact rules.

The copying trap is *how you receive them*:

```cpp
Number n = rs.Get<Number>(0);    // NO copy — n IS the view itself
```

No copy constructor runs here: the getter's return value is a temporary, and C++
move construction (or copy elision) simply transfers the view into `n`. The same
applies to `n = rs.Get<Number>(0);` — move assignment, not value copying.

Copying only happens when the source is a **named object** (an lvalue):

```cpp
Number n2 = n;   // deep copy — IF n is a named object
```

Relying on that distinction is fragile — it is invisible at the call site and
inverts what most readers expect. The reliable, self-documenting rule is:

!!! tip "The retention rule"
    To keep a fetched or collection value beyond its scope, call `Clone()` on it
    **while it is still valid**:

    ```cpp
    Number n = rs.Get<Number>(0).Clone();   // stable, independent — always correct
    ```

    For `Clob`/`NClob`/`Blob`, `File` and `Reference` — no `Clone()`, and copying
    shares the single locator handle — use `Assign()` instead: it duplicates the
    locator into a client handle you own (still addressing the same content).
    `XmlType`, longs and cursor columns have no copy support: consume them within
    the row scope only. Objects derived from a volatile view — for example a
    `JsonNode` obtained from a fetched `Json` — are volatile as well; clone the
    document first, then navigate the clone.

`Clone()` reads the view's *current* value and builds an object that belongs to
you — parented to the environment or connection, never to the transient resultset
— exactly like any other clone described in this page.

## The exact C++ clone and assign lists

Explicit cloning exists only for value/content types:

| C++ type | What cloning creates | Independent content? |
|---|---|---|
| `Number` | new number descriptor with the same numeric value | **Yes** |
| `Date` | new date descriptor with the same date/time value | **Yes** |
| `Interval` | new interval descriptor with the same value | **Yes** |
| `Timestamp` | new timestamp descriptor with the same value | **Yes** |
| `Object` | new object with copied attribute values | **Mostly yes** — ordinary/nested content is copied, with the Oracle internal-LOB locator caveat and REF caveat described below |
| `Collection<T>` | new collection with copied element values | **Mostly yes** — collection content is copied; locator/reference-like elements retain their type semantics |
| `Json` | new JSON document with copied content | **Yes** |
| `Vector` | new vector descriptor with copied content | **Yes** |

Locator and reference types have **no** `Clone()` — cloning would falsely suggest their target is duplicated.

Instead they provide `Assign()`, which makes an existing instance refer to the same target:

| C++ type | Assignment call | What you get |
|---|---|---|
| `Lob<T, U>` (`Blob`, `Clob`, `NClob`) | `lob2.Assign(lob1)` | another locator for the **same** LOB content |
| `File` | `file2.Assign(file1)` | another locator naming the **same** directory/file |
| `Reference` | `ref2.Assign(ref1)` | another REF identifying the **same** target object |

:::sample
```cpp
Blob blob2(connection);   // construct a destination first
blob2.Assign(blob1);      // then assign the locator
```
:::

No general cloning operation exists for connection-oriented or execution-oriented objects such as `Environment`, `Connection`, `Statement`, `Resultset`, `Transaction`, or `Pool`.

Copying those wrappers, where copying is available, shares the underlying handle rather than creating a second session or cursor.

## Full example — independent scalar copies

This complete program uses no database connection.

It creates one date, copies it, advances only the copy by one day, and prints both values.

The important observation is that the original remains unchanged:

:::sample
```c
#include "ocilib.h"
#include <stdio.h>
#include <stdlib.h>

static void err_handler(void *ctx, OCI_Error *err)
{
    (void) ctx;

    fprintf(stderr, "[ocilib] %s\n", OCI_ErrorGetString(err));
}

int main(void)
{
    int result = EXIT_FAILURE;

    OCI_Environment *env = OCI_EnvironmentCreate(err_handler, NULL, NULL, OCI_ENV_DEFAULT);
    if (!env)
    {
        fprintf(stderr, "Cannot initialize OCILIB — is the Oracle client on PATH?\n");
        return EXIT_FAILURE;
    }

    OCI_Date *original = OCI_DateCreate(env);
    OCI_Date *copy     = OCI_DateCreate(env);

    OCI_Boolean ok = (original != NULL && copy != NULL);

    if (ok) ok = OCI_DateSetDate(original, 2026, 1, 15);
    if (ok) ok = OCI_DateCopy(copy, original);
    if (ok) ok = OCI_DateAddDays(copy, 1);

    if (ok)
    {
        OCI_Int32 y1 = 0, m1 = 0, d1 = 0;
        OCI_Int32 y2 = 0, m2 = 0, d2 = 0;

        ok = OCI_DateGetDate(original, &y1, &m1, &d1);
        if (ok) ok = OCI_DateGetDate(copy, &y2, &m2, &d2);

        if (ok)
        {
            printf("original: %04d-%02d-%02d, copy: %04d-%02d-%02d\n",
                   y1, m1, d1, y2, m2, d2);
            result = EXIT_SUCCESS;
        }
    }

    if (copy)     OCI_DateFree(copy);
    if (original) OCI_DateFree(original);
    OCI_EnvironmentFree(env);

    return result;
}
```

```cpp
#include "ocilib.hpp"
#include <cstdlib>
#include <iomanip>
#include <iostream>

using namespace ocilib;

int main()
{
    try
    {
        Environment env(Environment::Default);

        Date original(env, true);
        original.SetDate(2026, 1, 15);

        Date copy = original;       /* independent scalar value */
        copy.AddDays(1);

        Int32 y1 = 0, m1 = 0, d1 = 0;
        Int32 y2 = 0, m2 = 0, d2 = 0;
        original.GetDate(y1, m1, d1);
        copy.GetDate(y2, m2, d2);

        std::cout << std::setfill('0')
                  << "original: " << std::setw(4) << y1 << "-"
                  << std::setw(2) << m1 << "-" << std::setw(2) << d1
                  << ", copy: " << std::setw(4) << y2 << "-"
                  << std::setw(2) << m2 << "-" << std::setw(2) << d2 << "\n";
    }
    catch (const std::exception &ex)
    {
        std::cerr << "copy example failed: " << ex.what() << std::endl;
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
```
:::

```output
original: 2026-01-15, copy: 2026-01-16
```

The dates themselves are the point: one changed, the other did not.

## LOB cloning is not content copying

This is the most important trap.

A LOB handle contains a locator — essentially a pointer to content stored in the database or in temporary LOB storage.

Duplicating the locator does not duplicate the bytes or characters it addresses:

:::sample
```c
OCI_LobAssign(second, first);   /* two locators, same LOB content */
```

```cpp
Blob second(connection);
second.Assign(first);           // two locators, same LOB content
```
:::

To copy bytes or characters into another LOB, use the content-copy operation instead:

:::sample
```c
OCI_LobCopy(dst, src, 0, 0, OCI_LobGetLength(src));
```

```cpp
src.Copy(dst, 0, 0, src.GetLength());
```
:::

The destination must already be a valid LOB.

It is commonly a temporary LOB or a locator selected `FOR UPDATE`.

The append and file-import operations are related server-side copy operations; see [advanced LOBs](lobs-advanced.html).

## Object and collection deep-copy caveats

Object assignment and cloning copy object content deeply in the Oracle object-copy sense.

Scalar attributes, nested objects, and nested collections are copied rather than merely copying a top-level struct.

Collection assignment and cloning similarly copy collection structure and element values.

Two caveats remain:

- internal LOB attributes copy the **locator** initially; before the object is flushed, source and copied object can refer to the same LOB content;
- a copied REF value still points to the same referenced object — copying a REF never clones the object it references.

So "deep copy" is correct for object/collection structure.

It does not mean "every reachable server resource becomes independent."

## JSON documents and nodes

Document cloning serializes and reloads the JSON content.

The result is a real independent document.

This is also the standard way to turn a fetched, immutable document into an editable one:

:::sample
```c
OCI_Json *edit = OCI_JsonCreate(cn);
OCI_JsonCopy(edit, fetched);       /* destination first */
OCI_JsonSetMutable(edit, TRUE);
```

```cpp
Json edit = fetched.Clone();        /* owned deep copy */
edit.SetMutable(true);
```
:::

Nodes have no cloning operation, because a node only exists within its document — a cloned node could never be independent of it.

To duplicate node content, create a node in the receiving document and copy into it with `OCI_JsonNodeCopy()` or `JsonNode::CopyFrom()`.

If what you need is a separate document, clone the owning document.

## Putting it together — the typical sequence

1. **Ask what you need.** Another variable for the same handle, another value, another structured object, or another server-side resource are different requirements.
2. **For a normal C++ wrapper copy**, expect shared ownership. This is usually the right choice when passing objects around.
3. **For a scalar value**, copying or cloning gives an independent value for `Date`, `Timestamp`, `Interval`, and `Number`.
4. **For JSON**, clone the document for an independent document; clone a node only when the copy should remain inside the same document.
5. **For an object or collection**, use the explicit copy operation for copied structured content, remembering the LOB and REF caveats.
6. **For a LOB, BFILE, or REF**, use `Assign` for locator/reference duplication — never expect the target to be duplicated. Use a content-copy operation for LOB bytes or characters; no operation copies an operating-system file or the target object of a REF.

!!! tip "Hints"
    Read copy APIs as answers to the question “what exactly becomes
    independent?” — the client handle, the value, the structured content, or
    the server-side target. In OCILIB those are deliberately different operations.

## Try it yourself

1. Extend the full example: after printing the two dates, change the original and confirm that the copy does not move.
2. Fetch a LOB, assign its locator to a second instance, modify through one locator, and read through the other. Explain why the change is visible through both.
3. Fetch a JSON document, clone it, edit only the clone, and compare the original and cloned text.
4. If you use object types, clone an object containing a REF and explain which object the copied REF identifies.

## Common pitfalls

- **Assuming resource handles copy by value** — `Connection con2 = con;` shares the same underlying connection; the handle closes when the last wrapper sharing it is released, or earlier if `Close()` is called. Only value types copy content.
- **Assuming LOB assignment copies bytes** — `OCI_LobAssign()` and `Lob::Assign()` copy the locator only. Editing through either locator can affect the same LOB content.
- **Looking for a node clone** — there is none by design; copy node content into a created node, or clone the whole document when you need a separate document.
- **Expecting a copied REF to clone a row object** — both REFs still identify the same object.

## Recap

- C++ resource-handle copies **share** the underlying handle through reference counting.
- Independent C++ value copying — copy construction, copy assignment and `Clone()` — is built in for `Date`, `Timestamp`, `Interval`, `Number`, `Vector`, `Object`, `Collection<T>` and `Json`.
- In C, `Copy` means value/content copying into an existing handle, `Clone` means the same copy into a new returned handle, and `Assign` means locator/reference assignment.
- Explicit C++ cloning exists only for the scalar value types, object/collection types, and JSON types listed above.
- LOB/File/Reference types have no `Clone()` — use their `Assign()` method for locator/reference duplication, never expecting the target to be copied.
- Object, collection, and JSON cloning are deep in different senses; check the table before relying on independence.

**Next:** when things go wrong — the [error handling page](error-handling.html).
