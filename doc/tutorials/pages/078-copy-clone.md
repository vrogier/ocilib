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

You create a destination handle first, then copy into it.

The C++ API adds one more distinction because copying a wrapper normally shares ownership of the existing handle instead of creating another one.

## Copying in the C API

C copying calls use destination first.

The verb tells you what kind of copy you get:

- **`Copy`** copies the source **value or content** into the destination — the destination owns an independent copy;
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

## Copying in the C++ API

Copying a normal C++ wrapper copies shared ownership of the same underlying OCILIB handle.

It does **not** generally duplicate server-side or client-side content.

Use explicit cloning when the type supports it and you need another underlying value, object, or document — or explicit assignment when you need another locator or reference to the same target:

:::sample
```c
OCI_Json *copy = OCI_JsonCreate(con);
OCI_JsonCopy(copy, original);   /* destination first */
```

```cpp
Json alias = original;           /* same underlying OCI_Json document */
Json copy  = original.Clone();   /* distinct JSON document content    */
```
:::

Only these four scalar wrappers override copying to produce an independent value:

- `Date`
- `Timestamp`
- `Interval`
- `Number`

For all other handle wrappers, including `Object`, `Collection`, `Lob`, `File`, `Reference`, and `Json`, a copy constructor or copy assignment shares the underlying handle unless the type explicitly documents different behavior.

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
| `JsonNode` | new node inside the same JSON document, containing copied node content | **Yes for the node content**, but it is not a separate document |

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

If the destination is a default-constructed null wrapper, `Assign()` allocates its handle first using the source connection or type information.

`JsonNode` also offers `CopyFrom(src)`: it deep-copies another node's content into the existing node, preserving its position in the document tree — including across documents, which `Clone()` cannot do.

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

static void err_handler(OCI_Error *err)
{
    fprintf(stderr, "[ocilib] %s\n", OCI_ErrorGetString(err));
}

int main(void)
{
    int result = EXIT_FAILURE;

    OCI_Environment *env = OCI_EnvironmentCreate(err_handler, NULL,
                                                 OCI_ENV_DEFAULT);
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

Node cloning is more specialized.

It deep-copies the node content inside the **same JSON document** and returns a node pointing at that copy.

It is not a way to create another JSON document.

Clone the owning document first if that is what you need.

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

- **Assuming `Object copy = obj;` clones the object** — for objects it copies the wrapper and shares the same underlying handle; use explicit cloning for copied object content.
- **Assuming LOB assignment copies bytes** — `OCI_LobAssign()` and `Lob::Assign()` copy the locator only. Editing through either locator can affect the same LOB content.
- **Using node cloning as a document clone** — clone the JSON document when you need a separate document.
- **Expecting a copied REF to clone a row object** — both REFs still identify the same object.

## Recap

- C++ wrapper copies normally **share** the underlying handle.
- Independent C++ value copying is built in for `Date`, `Timestamp`, `Interval`, and `Number`.
- In C, `Copy` means value/content copying and `Assign` means locator/reference assignment.
- Explicit C++ cloning exists only for the scalar value types, object/collection types, and JSON types listed above.
- LOB/File/Reference types have no `Clone()` — use their `Assign()` method for locator/reference duplication, never expecting the target to be copied.
- Object, collection, and JSON cloning are deep in different senses; check the table before relying on independence.

**Next:** when things go wrong — the [error handling page](error-handling.html).
