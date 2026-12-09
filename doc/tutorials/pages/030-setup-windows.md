---
title: Developing on Windows
part: 0
level: beginner
---

# Developing on Windows

**Objectives** — by the end of this page you will be able to:

- get OCILIB into a Windows project the easy way: **NuGet**
- use the shipped binaries directly when you don't want a package
- know when (rarely) you'd build the DLLs yourself


!!! warning "v5 is not a drop-in binary replacement"
    OCILIB v5 does **not** preserve binary compatibility with v4. Recompile and relink
    every application — and every native plugin or library that passes OCILIB objects —
    against the v5 headers and import/static library. Do not deploy v5 by only replacing
    `ocilib.dll`/`libocilib` underneath an existing v4-built executable.

## Option A — NuGet (recommended)

The OCILIB NuGet package drops headers, import libs and DLLs into your project with
zero manual plumbing:

```powershell
Install-Package ocilib            # Package Manager Console
# or: dotnet add package ocilib   # .NET CLI / VS project
```

After install, `#include "ocilib.h"` / `"ocilib.hpp"` works, linking is wired, and the right `ocilib*.dll` lands next to your executable.

This is the preferred way to consume OCILIB on Windows — you only need the Oracle Instant Client on `PATH` at run time (see Prerequisites).

## Option B — shipped binaries

The repo ships prebuilt binaries in `lib32\` and `lib64\`:

| File | Charset | Arch |
|------|---------|------|
| `lib64\ocilib.dll` + `.lib` | MBCS (`char`) | x64 |
| `lib64\ocilibw.dll` + `.lib` | Wide (UTF-16) | x64 |
| `lib32\ocilib.dll` / `ocilibw.dll` | same, 32-bit | x86 |

Wire them into a `.vcxproj` manually:

```xml
<PropertyGroup>
  <IncludePath>$(OcilibRoot)include;$(IncludePath)</IncludePath>
  <LibraryPath>$(OcilibRoot)lib64;$(LibraryPath)</LibraryPath>
</PropertyGroup>
<ItemDefinitionGroup>
  <Link><AdditionalDependencies>ocilib.lib;%(AdditionalDependencies)</AdditionalDependencies></Link>
</ItemDefinitionGroup>
```

Plus `ocilib.dll` (or `ocilibw.dll`) next to your `.exe` — that's the whole setup.

!!! tip "MBCS or wide?"
    MBCS means *multi-byte character set*: `ocilib.dll` uses `char` strings in the
    Oracle client's configured encoding, while `ocilibw.dll` uses UTF-16
    (`OCI_Char` = `wchar_t`). Pick **MBCS** unless you specifically want wide
    strings — samples assume MBCS.

## Option C — build from source (uncommon)

You only need this to patch/debug the library itself. The easiest way is to open
the solution `msvc\dll\ocilib_dll.sln` in Visual Studio and build
`release-mbcs`/`release-wide` × `Win32`/`x64`. Alternatively, build from a developer prompt
with `VsDevCmd.bat` + `msbuild`:

```powershell
# Visual Studio 2026 (v145 toolset)
cmd /c '"c:\Program Files\Microsoft Visual Studio\18\Enterprise\Common7\Tools\VsDevCmd.bat" -arch=amd64 && msbuild msvc\dll\ocilib_dll.sln /p:Configuration=release-mbcs /p:Platform=x64'

# Visual Studio 2022  (v143 toolset) — same command, VS17 path 
cmd /c '"c:\Program Files\Microsoft Visual Studio\2022\Community\Common7\Tools\VsDevCmd.bat" -arch=amd64 && msbuild msvc\dll\ocilib_dll.sln /p:Configuration=release-mbcs /p:Platform=x64'
```

For wide: `/p:Configuration=release-wide`. For 32-bit:
`VsDevCmd.bat -arch=x86` + `/p:Platform=Win32`.

!!! important "`VsDevCmd.bat`, not `LaunchDevCmd.bat`"
    `LaunchDevCmd.bat` opens a *new* prompt and loses the environment for chained
    commands — always use `VsDevCmd.bat` for one-shot builds like the above.

Outputs land in `lib32\`/`lib64\` exactly like the shipped ones.

## Try it yourself

1. `Install-Package ocilib` in a fresh console app and compile `demo\samples\c\conn.c`.
2. Point `OCILIB_DEMO_*` at your database and run it.

## Common pitfalls

- **Missing `oci.dll`** — NuGet ships OCILIB, not the Oracle client; Instant Client
  must be on `PATH`.
- **Mixing `ocilib`/`ocilibw`** — import lib must match your intended charset.
- **32/64-bit mixup** — app bitness must match the Instant Client's.

## Recap

- Prefer NuGet; shipped `lib32`/`lib64` binaries cover the manual path; building from
  source is for contributors.
- Oracle Instant Client is still required at run time — it is not part of OCILIB.

**Next:** the Linux side — autotools build, import modes, pkg-config.
