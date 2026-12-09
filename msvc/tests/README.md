# ocilib_tests — MSVC unit test project

GoogleTest-based test suite for OCILIB (C and C++ APIs). The project compiles the
library sources (`../../src/*.c`) directly into the test binary — it does **not**
link against `ocilib.dll`, because the tests exercise internal
(visibility-hidden) symbols that the shared library does not export.

Test sources live in `../../tests/`; the project lives here under `msvc/` as part
of the centralized build tree (see `../ocilib.props` for the shared
`.build/output` / `.build/intermediate` layout).

## gtest linkage — why the project wires the libs itself

The project consumes the NuGet package
`Microsoft.googletest.v140.windesktop.msvcstl.static.rt-static` (static CRT,
`/MT`/`/MTd` — matching the project's own `RuntimeLibrary` settings).

The package's `.targets` file selects its debug vs release import libs with an
**exact string match** on the configuration name:

```
'$(Configuration)' == 'Debug'   -> gtestd.lib / gtest_maind.lib   (debug, /MTd)
'$(Configuration)' != 'Debug'   -> gtest.lib  / gtest_main.lib    (release, /MT)
```

OCILIB configurations have never been named literally `Debug` — the legacy names
were `Debug - MBCS` / `Debug - Unicode`, and the normalized v5 names are
`debug-mbcs` / `debug-wide`. In both eras the equality test failed, the
`!= 'Debug'` branch silently fired, and the **release `/MT` libs were linked into
`/MTd` debug builds**. That is a CRT mix (LIBCMT vs LIBCMTD): it emits LNK4098
and, worse, is a genuine cross-CRT heap-corruption hazard — memory allocated by
one CRT instance must never be freed by another.

Because the configuration names cannot satisfy the package's exact-match logic,
the project instead:

1. sets `Force-Disable-Microsoft-googletest-v140-windesktop-msvcstl-static-rt-static`
   to turn off the package's auto-injection entirely;
2. wires the correct per-configuration libs itself — `gtestd.lib`/`gtest_maind.lib`
   for `debug-*` configs, `gtest.lib`/`gtest_main.lib` for `release-*` configs,
   with `x86`/`x64` selected from the platform (`GtestArch`);
3. re-adds the package include path manually (the disable knob would otherwise
   drop it).

Do not remove the `Force-Disable` property without replacing this mechanism —
and do not edit the files under `packages/`: they are NuGet-restored artifacts
and local edits there are lost on restore.

## Historical note

The exact-match flaw means the CRT mismatch existed in the pre-migration project
as well — it only surfaced when debug configurations started being built.
