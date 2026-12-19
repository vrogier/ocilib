@echo off
rem Initialize the MSVC build environment for OCILIB scripts.
rem Set OCILIB_MSVC_PATH before calling this script to override the default
rem Visual Studio installation root.

if not defined OCILIB_MSVC_PATH (
    set "OCILIB_MSVC_PATH=c:\Program Files\Microsoft Visual Studio\18\Community"
)

if not exist "%OCILIB_MSVC_PATH%\Common7\Tools\VsDevCmd.bat" (
    echo VsDevCmd.bat not found under OCILIB_MSVC_PATH="%OCILIB_MSVC_PATH%" 1>&2
    exit /b 1
)

call "%OCILIB_MSVC_PATH%\Common7\Tools\VsDevCmd.bat" %*
