---
title: AI vectors — OCI_Vector (23ai)
navtitle: AI vectors 23ai
part: 2
level: advanced
oracle: "23"
---

# AI vectors — `OCI_Vector` (23ai)

**Objectives** — by the end of this page you will be able to:

- create `VECTOR` values from typed arrays or text
- bind and fetch embeddings for AI Vector Search
- read vector format/dimension metadata
- create and read sparse vectors (23ai RU 23.7+)

## In context — why vectors exist in the database

Oracle 23ai added the `VECTOR` type to support **AI Vector Search**: modern
applications store *embeddings* — arrays of floats produced by an embedding
model that encode the *meaning* of a text, image, or product — and then ask the
database "find the 10 rows closest to this query embedding" using a distance
function like `VECTOR_DISTANCE` with `COSINE` or `EUCLIDEAN`. Keeping the
vectors in the same tables as the data they describe means the nearest-neighbour
query is plain SQL with joins, filters, and transactions — no separate vector
store to synchronize.

A `VECTOR` column may declare a fixed dimension (`VECTOR(384)`) or accept
anything (`VECTOR(*)`), and each vector carries a *format* describing its
element type (FLOAT32, FLOAT64, INT8, or the packed BINARY form). `OCI_Vector`
mirrors that pair — format + dimension count + values — and validates them for
you at `SetValues` time: the format selects which C array type the buffer is
interpreted as, and the dimension count must match the column's declaration.

On the OCILIB side, `OCI_Vector` is an environment-owned client-side descriptor,
like `Date`/`Interval`: create it from `env`, with no connection required.
Creating and manipulating the descriptor only needs a recent enough Oracle
client; the server enters the picture when the vector is bound, registered, or
fetched through SQL. `GetInfo` is your inspection call — read format + dims
*before* choosing a `GetValues` buffer type, especially on `VECTOR(*)` columns
where rows can differ. The C++ `Vector::Set<T>`/`Get<T>` templates collapse the
format argument into the C++ type, which removes the classic "wrong format tag"
mistake.

## The Vector object

Oracle 23ai's `VECTOR` type stores embeddings for similarity search.

A `Vector` carries a typed numeric array plus a **format** (element type) and **dimension count** — created on the environment, filled from a C array or text, bound like any other datatype:

| C function | C++ method | Purpose |
|------------|------------|---------|
| `OCI_VectorCreate` | `Vector` ctor (`env`) | lifecycle |
| `OCI_VectorFree` | — (RAII) | release |
| `OCI_VectorArrayCreate` / `OCI_VectorArrayFree` | — | bulk arrays |
| `OCI_VectorSetValues` | `Set<T>` | typed array → vector |
| `OCI_VectorGetValues` | `Get<T>` | vector → array (caller buffer) |
| `OCI_VectorGetValuesSize` | — | exact dense output byte count |
| `OCI_VectorGetInfo` | `GetFormat`/`GetDimensionCount` | format + dimension count |
| `OCI_VectorFromText` | `FromString` | `'[0.1, 0.2]'` → vector |
| `OCI_VectorToText` | `ToString` | vector → text |
| `OCI_VectorIsSparse` | `IsSparse` | sparse storage flag (23.7+) |
| `OCI_VectorSetSparseValues` | `SetSparse` | indices + non-zero values → sparse vector |
| `OCI_VectorGetSparseValues` | `GetSparse` | sparse vector → indices + values |

Formats select the element type:

| C enum | Element type |
|--------|--------------|
| `OCI_VEC_FLOAT32` | 32-bit floating point |
| `OCI_VEC_FLOAT64` | 64-bit floating point |
| `OCI_VEC_INT8` | 8-bit int |
| `OCI_VEC_BINARY` | packed bits in `unsigned char` bytes (23.5+) |
| `OCI_VEC_FLEX` | server-decided (describe-only) |

:::sample
```c
OCI_Float emb[3] = {0.12f, -0.44f, 0.87f};

OCI_Vector *v = OCI_VectorCreate(env);
OCI_VectorSetValues(v, OCI_VEC_FLOAT32, 3, emb);

/* or from text: */
OCI_VectorFromText(v, OCI_TEXT("[0.1, 0.2, 0.3]"), 15, OCI_VEC_FLOAT32, 3);
```

```cpp
std::vector<Float> emb{0.12f, -0.44f, 0.87f};

Vector v(env);
v.Set<Float>(emb);                                /* std::vector<T> → vector  */

/* or from text: */
v.FromString("[0.1, 0.2, 0.3]", Vector::Float32, 3);
```
:::

!!! oracle "Version gate"
    Local vector descriptors need an Oracle **23.4+ client**. SQL use of the
    `VECTOR` type needs a **23ai client and server** — check both
    (`OCI_EnvironmentGetOCIRuntimeVersion`, `OCI_ConnectionGetServerVersionString` — see [library introspection](library-info.html)).

## Binary vectors are packed bytes

`OCI_VEC_BINARY` does **not** use one byte per dimension.

It packs eight dimensions into each `unsigned char` byte, most-significant bit first: dimension `n` is byte `n / 8`, bit `7 - (n % 8)`.

A 128-dimension binary vector therefore occupies 16 bytes.

`OCI_VectorGetValuesSize()` gives the exact output-buffer size for every dense format.

Use it instead of deriving the size by hand.

:::sample
```c
/* 16 dimensions => 2 packed bytes: dimension 0 and dimension 15 are set */

unsigned char packed[2] = { 0x80, 0x01 };

OCI_Vector *bits = OCI_VectorCreate(env);
OCI_VectorSetValues(bits, OCI_VEC_BINARY, 16, packed);

OCI_UInt32 nbytes = OCI_VectorGetValuesSize(bits);   /* 2 */
unsigned char out[2];
OCI_VectorGetValues(bits, out);
```

```cpp
/* std::vector<unsigned char> contains packed bytes, not one byte per bit */

std::vector<unsigned char> packed{ 0x80, 0x01 };

Vector bits(env);
bits.Set(packed);                                        /* 16 dimensions */

auto out = bits.Get<unsigned char>();                    /* 2 bytes */
```
:::

Binary textual input is also expressed as packed byte values, not as eight separate 0/1 dimensions.

`'[128,1]'` is the textual form of the 16-dimension vector above.

`BINARY` cannot be combined with sparse storage; sparse vectors support only `FLOAT32`, `FLOAT64`, and `INT8`.

## Round-trip

:::sample
```c
OCI_StatementPrepare(st, OCI_TEXT("insert into docs(id, embedding) values(1, :v)"));
OCI_StatementBindVector(st, OCI_TEXT(":v"), v, OCI_BDM_IN);
OCI_StatementExecutePrepared(st);

OCI_StatementExecute(st, OCI_TEXT("select embedding from docs where id = 1"));
OCI_Resultset *rs = OCI_StatementGetResultset(st);
OCI_ResultsetFetchNext(rs);
OCI_Vector *got = OCI_ResultsetGetVector(rs, 0);            /* borrowed */

OCI_VectorFormat fmt;
OCI_UInt32 dims;
OCI_VectorGetInfo(got, &fmt, &dims);
OCI_UInt32 nbytes = OCI_VectorGetValuesSize(got);
OCI_Float *vals = malloc(nbytes);                  /* exact dense byte count */
OCI_VectorGetValues(got, vals);
free(vals);
```

```cpp
st.Prepare("insert into docs(id, embedding) values(1, :v)");
st.Bind(":v", v, BindInfo::In);
st.ExecutePrepared();

st.Execute("select embedding from docs where id = 1");
if (st.GetResultset().Next())
{
    Vector got = st.GetResultset().Get<Vector>(0); /* borrowed */
    auto vals = got.Get<Float>();                  /* exact dense size */
}
```
:::

Similarity search is just SQL — `vector_distance(embedding, :q)` — bind the query
vector the same way.

## Scenario — nearest-neighbour ranking

The canonical AI Vector Search query — embed the question, bind the vector, order
by distance:

:::sample
```c
OCI_Vector *q = OCI_VectorCreate(env);
OCI_VectorSetValues(q, OCI_VEC_FLOAT32, 384, query_embedding);

OCI_StatementPrepare(st, OCI_TEXT(
    "select id, title, vector_distance(embedding, :q, COSINE) as dist"
    "  from docs order by dist fetch first 10 rows only"));
OCI_StatementBindVector(st, OCI_TEXT(":q"), q, OCI_BDM_IN);
OCI_StatementExecutePrepared(st);

OCI_Resultset *rs = OCI_StatementGetResultset(st);
while (OCI_ResultsetFetchNext(rs))
{
    printf("%4d  dist=%.4f  %s\n",
           OCI_ResultsetGetInt32 (rs, 0),
           OCI_ResultsetGetDouble(rs, 2),
           OCI_ResultsetGetString(rs, 1));
}
```

```cpp
Vector q(env);
q.Set<Float>(query_embedding);

st.Prepare(
    "select id, title, vector_distance(embedding, :q, COSINE) as dist"
    "  from docs order by dist fetch first 10 rows only");
st.Bind(":q", q, BindInfo::In);
st.ExecutePrepared();

Resultset rs = st.GetResultset();
while (rs.Next())
{
    std::cout << rs.Get<Int32>(0) << "  dist=" << rs.Get<Double>(2)
              << "  " << rs.Get<String>(1) << "\n";
}
```
:::

## Scenario — mixed-format inspection

A `vector(*)` (flex) column can hold heterogeneous vectors — read `GetInfo` first,
then pick the right element type:

:::sample
```c
OCI_Vector *v = OCI_ResultsetGetVector(rs, 0);       /* borrowed       */

OCI_VectorFormat fmt;
OCI_UInt32       dims;
OCI_VectorGetInfo(v, &fmt, &dims);

switch (fmt)
{
    case OCI_VEC_FLOAT32:
        {
            OCI_Float f[4096];
            OCI_VectorGetValues(v, f);
            break;
        }
    case OCI_VEC_FLOAT64:
        {
            OCI_Double d[2048];
            OCI_VectorGetValues(v, d);
            break;
        }
    case OCI_VEC_INT8:
        {
            signed char i[2048];
            OCI_VectorGetValues(v, i);
            break;
        }
    default:
        /* OCI_VEC_BINARY / OCI_VEC_FLEX — serialize instead */      ;
}
```

```cpp
Vector v = rs.Get<Vector>(0);                        /* borrowed       */

switch (v.GetFormat())
{
    case Vector::Float32:
        {
            std::vector<Float> f(v.GetDimensionCount());
            v.Get<Float>(f.data());
            break;
        }
    case Vector::Float64:
        {
            std::vector<Double> d(v.GetDimensionCount());
            v.Get<Double>(d.data());
            break;
        }
    case Vector::Int8:
        {
            std::vector<Int8> i(v.GetDimensionCount());
            v.Get<Int8>(i.data());
            break;
        }
    default:
        /* Binary / Flex — serialize instead */                   ;
}
```
:::

## Scenario — text round-trip for logs/debugging

`ToText`/`FromText` are handy for dumps and test fixtures:

:::sample
```c
OCI_Char buf[4096];
OCI_Size n = sizeof(buf) / sizeof(OCI_Char);
OCI_VectorToText(v, buf, &n);            /* "[0.12,-0.44,0.87]"       */

OCI_Vector *v2 = OCI_VectorCreate(env);
OCI_VectorFromText(v2, buf, n, OCI_VEC_FLOAT32, 3);
```

```cpp
String s = v.ToString();                 /* "[0.12,-0.44,0.87]"       */

Vector v2(env);
v2.FromString(s, Vector::Float32, 3);
```
:::

!!! warning "Wide-build Oracle client defect"
    In `OCI_CHARSET_WIDE` builds, Oracle clients **23.7+** truncate vector text
    produced through the Oracle text conversion path: only the first half of the
    UTF-16 output is returned. MBCS builds are unaffected. Prefer typed
    value access (`OCI_VectorGetValues` / `Vector::Get<T>`) for data
    processing and treat wide-build vector text as a debugging-only
    representation on affected clients.

## Scenario — sparse vectors (23ai RU 23.7)

Some embedding models produce very high-dimensional vectors where almost every
dimension is zero — learned sparse lexical representations like SPLADE, or plain
bag-of-words features that can reach tens of thousands of dimensions.

Storing those densely would waste space and bandwidth: Oracle 23ai RU **23.7**
added `VECTOR(n, format, SPARSE)` columns that persist only the non-zero
dimensions and the values at those positions.

A sparse vector's textual form spells the storage out:
`'[5,[0,3],[1.5,2.5]]'` means a 5-dimension vector whose only non-zero
components are 1.5 at index 0 and 2.5 at index 3.

OCILIB's array-based sparse APIs use the same **0-based** indexing convention as
the rest of v5 and pass those indices directly to OCI. They are also the indices
returned by `OCI_VectorGetSparseValues()`.

Reading a sparse vector is a capacity-based call — you hand over arrays sized
for the worst case (the non-zero count is at most the total dimension count)
and get back how many entries were actually populated; setting one takes the
dimension count and the non-zero list in one shot. The index and value arrays
are positional pairs and must have the same length. In the C++ API, passing
different lengths is a usage error; only their common prefix is consumed:

:::sample
```c
OCI_UInt32 idx[2] = { 0, 3 };            /* 0-based positions */
OCI_Float  val[2] = { 1.5f, 2.5f };

OCI_Vector *v = OCI_VectorCreate(env);
OCI_VectorSetSparseValues(v, OCI_VEC_FLOAT32, 5, 2, idx, val);

/* read back: count goes in as buffer capacity, out as actual count */

OCI_UInt32 idx_out[8];
OCI_Float  val_out[8];
OCI_UInt32 count = 8;

OCI_VectorGetSparseValues(v, idx_out, val_out, &count);   /* count == 2 */

if (OCI_VectorIsSparse(v)) { /* stored sparsely */ }
```

```cpp
std::vector<UInt32> idx{ 0, 3 };          /* 0-based positions */
std::vector<Float>  val{ 1.5f, 2.5f };

Vector v(env);
v.SetSparse<Float>(idx, val, 5);

std::vector<UInt32> idx_out;
std::vector<Float>  val_out;
v.GetSparse<Float>(idx_out, val_out);     /* resized to actual count */

bool sparse = v.IsSparse();
```
:::

A described `VECTOR(…, SPARSE)` column surfaces the declaration too:
`OCI_ColumnIsVectorSparse` reports it (C++: `Column::IsVectorSparse`), and the
full SQL type name reports `VECTOR(8, FLOAT32, SPARSE)`.

!!! oracle "Version gate"
    Sparse descriptor conversion needs an Oracle **23.7+ client**; sparse SQL
    columns and bind/fetch round-trips need Oracle **23ai RU 23.7** client
    **and** server. On older versions the sparse calls fail like any unsupported
    feature — gate on `GetOCIRuntimeVersion` for local manipulation and
    `OCI_ConnectionGetVersion` for database usage.

## Putting it together — the typical sequence

A vector round-trip has four stages, and each has its own pitfall to avoid:

1. **Build the vector**: `Create` on the environment, then `SetValues` with the
   format tag that matches your C array (`OCI_VEC_FLOAT32` for `OCI_Float[]`) — or
   `FromText` for `'[0.1, 0.2, …]'` strings.
2. **Bind for insert** — the dimension count must match the column declaration;
   `VECTOR(*)` accepts anything, `VECTOR(384)` does not.
3. **Query with it** — `VECTOR_DISTANCE(col, :q, COSINE)` in the ORDER BY, with
   your query vector bound the same way.
4. **Fetch and inspect**: `GetInfo` *first* — format + dims — *then*
   `GetValues` into a buffer of the matching element type.

!!! tip "Hints"
    Under-sizing the `GetValues` buffer is the classic crash — read `dims`
    from `GetInfo`, don't guess; on `VECTOR(*)` columns the format can differ row
    to row, so switch on `GetInfo` rather than assuming; local manipulation is
    client-gated, but SQL use is 23ai-only — check `ServerVersion` before shipping it.

## Try it yourself

1. `create table docs(id number, embedding vector(3))`; insert two vectors; run a
   `vector_distance` ranking query.
2. Round-trip a 768-dim FLOAT32 vector via `SetValues`/`GetValues` and diff arrays.
3. Read `OCI_VectorGetInfo` on a `vector(*)` (flex) column — what dims does it report?

## Common pitfalls

- **Dimension mismatch** — `vector(768)` rejects other sizes; `vector(*)` accepts any.
- **Using it on pre-23ai** — feature-gate; see the version matrix appendix.
- **Under-sized `GetValues` buffer** — allocate `OCI_VectorGetValuesSize()` bytes; binary vectors use one byte per eight dimensions, not one per dimension.
- **Under-sized sparse arrays** — `GetSparseValues` takes the *capacity* in `count`;
  size it to the dimension count and read the actual non-zero count it returns.
- **0-based indices** — sparse indices are **0-based** dimension positions, like every other v5 index.

## Performance notes

Typed `SetValues`/`GetValues` calls copy the native binary representation and are
the preferred hot-path API. Text conversion (`ToText`/`FromText`) additionally
serializes and parses every dimension; use it for debugging, fixtures, and
interchange rather than bulk processing. Internal vector copies use the native
array conversion routines when available. On client versions where those
routines are unavailable, sparse copy paths can fall back to the text
representation, with the corresponding conversion cost and runtime-version
dependence.

## Recap

- `OCI_Vector` = format + dims + typed values; `SetValues`/`FromText` to build,
  `GetValues`/`ToText`/`GetInfo` to read; bind/fetch like any column.
- Sparse vectors (23.7+) store only non-zero dims — `SetSparseValues` with
  0-based indices, `GetSparseValues` with capacity-in/count-out, `IsSparse` to
  check what you fetched; sparse supports `FLOAT32`/`FLOAT64`/`INT8`, not `BINARY`.

**Next:** LOBs — the streaming workhorse for big text and binary.
