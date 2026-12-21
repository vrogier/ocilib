# Installation

## Compatibility

The current version of OCILIB has been validated on:

- Platforms: Windows, HP/UX, Linux, macOS, Solaris, AIX
- Architectures: 32-bit and 64-bit
- Compilers: GCC, MinGW, MSVC, IBM XLC, vendor C compilers, LabVIEW
- Oracle versions: 8, 9, 10, 11, 12, 18, 19, 21, 23ai

> **Note:** OCILIB is compatible with:
>
> - Any existing Oracle version starting from 8i
> - Future Oracle versions (subject to Oracle backward compatibility)

Please contact the author if you have validated OCILIB on platforms or compilers not listed here.

## Global build options

OCILIB supports the following global build options:

**Oracle import modes**

- `OCI_IMPORT_LINKAGE` for linking OCI shared libraries at compile time (default on Unix-like systems)
- `OCI_IMPORT_RUNTIME` for loading OCI shared libraries at runtime (default with prebuilt OCILIB libraries on Windows)

**Oracle charset modes**

- `OCI_CHARSET_MBCS`: MBCS strings with `char *` (default, all platforms).
  Despite the name, this covers single-byte ANSI codepages and UTF-8 —
  the encoding is whatever the Oracle client's `NLS_LANG` specifies
  (for example, `AL32UTF8`).
- `OCI_CHARSET_WIDE`: wide strings with `wchar_t *` — Windows only, where
  `wchar_t` is already a 2-byte UTF-16 unit, so OCILIB passes it to OCI's
  UTF-16 mode with no conversion. Defining it on a non-Windows platform
  is a compile-time error (on Unix/macOS, `wchar_t` is a 4-byte UTF-32
  unit and the conversion layer no longer exists — use the MBCS build with
  a UTF-8 `NLS_LANG` instead).

**Calling convention**

- `OCI_API = __cdecl` (or empty) for C/C++ (default on Unix-like systems and non-MSVC projects)
- `OCI_API = __stdcall` when linking the OCILIB shared library on Windows (default for MSVC projects)

> **Note:** On Windows, `OCI_API` must be set to `__stdcall` in order to use the prebuilt libraries.
> The header file `ocilib.h` automatically sets `OCI_API` to `__stdcall` when using MSVC.

## Using OCILIB on Unix-like systems

OCILIB uses GNU Autotools for compilation and installation on Unix-like platforms.

When building from a git clone rather than a release archive, the generated autotools
files are not committed: run `./reconf` first (`autoreconf --force --install`) to generate
`configure` and its related files.

Uncompress the archive (`ocilib-x.y.z-gnu.tar.gz`) and run:

```sh
cd ocilib-x.y.z
./configure
make
make install   # this step might require administrator privileges
```

Check the shared library path environment variable (`LD_LIBRARY_PATH`, `LD_PATH`, ...):

- it must include `$ORACLE_HOME/[lib|lib32|lib64]`
- it must include the path where OCILIB has been installed
  (for example, typically `/usr/local/lib` under Linux)

In order to get these values loaded at logon time, export them in
your `.profile` configuration file:

```sh
export LD_LIBRARY_PATH=$LD_LIBRARY_PATH:$ORACLE_HOME/lib:/usr/local/lib
```

**GNU installation options**

OCILIB supports some options that are not needed for most common configurations.

Available options:

- `--with-oracle-import=(linkage|runtime)`
- `--with-oracle-home=(custom oracle regular client directory)`
- `--with-oracle-headers-path=(oracle header files directory)`
- `--with-oracle-lib-path=(oracle shared lib directory)`
- `--with-oracle-lib-name=(oracle shared lib name)`
- `--with-custom-loader=(linker flag)`: linker flag telling the linker which loader
  to use when dynamically loading Oracle shared libraries at runtime. This option
  must be provided if the platform does not use the default loader flag `-ldl` and
  `--with-oracle-import` is set to `runtime`
- `--enable-warnings=(no|yes|paranoid)` extra compiler diagnostics
  (default is `yes`; `paranoid` enables audit-only warnings)
- `--enable-werror` treat compiler warnings as errors (CI only,
  do not use for release builds)
- `--enable-sanitizers[=LIST]` build with the given sanitizers
  (default list: `address,undefined`)

> **Note:** `--with-oracle-headers-path` and `--with-oracle-lib-path` are primarily meant to be used with
> Instant Client, but can also be used with a regular client when libraries and headers are
> not located in standard system paths.

> **Note:** If the Oracle OCI linkage mode is set to `linkage` (default) and no Oracle library
> path is provided, the OCILIB configure script tries to locate the Oracle library
> folder in the following sequence:
>
> - `$ORACLE_HOME/lib32` (32-bit libraries)
> - `$ORACLE_HOME/lib` (32- or 64-bit libraries)
> - `$ORACLE_HOME/lib64` (64-bit libraries)

> **Note:** To compile native 64-bit versions of OCILIB, you might need to pass compiler-specific
> flags to the configure script (for example, `-m64` for GCC).

To use OCILIB in a project:

- include `ocilib.h` in your application
- add the flag `-I$USER_LIBS/include` to your compiler
- define the OCILIB modes:
  - OCI import mode (`-DOCI_IMPORT_LINKAGE` or `-DOCI_IMPORT_RUNTIME`)
  - OCI charset mode (`-DOCI_CHARSET_MBCS` or `-DOCI_CHARSET_WIDE`)
- add the flag `-L$ORACLE_HOME/[lib|lib32|lib64] -lclntsh` to the linker
- add the flag `-L$USER_LIBS/lib -locilib` to the linker

where:

- `$USER_LIBS` is the folder where OCILIB was installed
- `$ORACLE_HOME` is the Oracle client installation directory

Some older versions of Oracle 8 have direct-path API symbols located in the library `libclient8`.
With these versions, you must also include the linker flag `-lclient8` to use the Direct Path API.

## Using OCILIB on Microsoft Windows

OCILIB distribution packages provide prebuilt 32-bit and 64-bit DLLs.

- Uncompress the archive (`ocilib-x.y.z-windows.zip`)
- Copy `ocilib/include/ocilib.h` to a folder listed in the compiler header folders
- Copy `ocilib/lib[32|64]/ocilib[x].lib` to a folder listed in the linker library folders
- Copy `ocilib/lib[32|64]/ocilib[x].dll` to a folder included in the `PATH` environment variable

`[x]` is the compiled version of OCILIB (empty means MBCS — ANSI codepage or UTF-8; `w` means wide character, UTF-16 on Windows).

To use OCILIB in a project:

- include `ocilib.h` in your application
- define the calling convention (`OCI_API`) as `__stdcall`
- define the charset mode (`OCI_CHARSET_MBCS` or `OCI_CHARSET_WIDE`)

Note for recompiling OCILIB:

- Microsoft Visual Studio solutions are provided under `msvc/` to compile the OCILIB DLL
  (`msvc/dll`), the unit tests (`msvc/tests`), the samples (`msvc/samples`) and the demo
  applications (`msvc/apps`). Configurations are normalized lowercase:
  `release-mbcs`, `release-wide`, `debug-mbcs`, `debug-wide`, for `Win32` and `x64`.
- OCILIB library code compiles at the highest warning level without warnings with the provided MSVC projects.
- These projects deactivate the following warnings generated by the inclusion of Windows SDK headers: 4255, 4668, 4996, 4710, 4711, 4738, 4774, 4820.

> **Note:** The OCI import mode (`OCI_IMPORT_LINKAGE` or `OCI_IMPORT_RUNTIME`) is only used when compiling OCILIB source code.

## Oracle Instant Client Support

OCILIB supports Oracle Instant Client.

On Windows, there is no difference between using a regular Oracle Client and an Instant Client with OCILIB.

On Unix-like systems, the Instant Client is divided into different packages.
Public headers and shared libraries are not part of the same package.

Therefore, provide the following options to the configure command:

- `--with-oracle-headers-path`: location of the public header files
- `--with-oracle-lib-path`: location of the Oracle shared library

If your Instant Client package containing the shared libraries does not have a symbolic link
`libclntsh.[shared lib extension]` to the fully qualified shared library real name,
you must create it.

Example on Linux:

```sh
ln -s $ORALIBPATH/libclntsh.so.10.1 $ORALIBPATH/libclntsh.so
```
