@echo off
setlocal
set "SCRIPT_DIR=%~dp0"
pushd "%SCRIPT_DIR%..\..\.." || exit /b 1

call scripts\set_msvc_env.bat -arch=amd64
if errorlevel 1 (
    popd
    exit /b 1
)

if not exist .tmp mkdir .tmp

cl /nologo /std:c++17 /EHsc /MT /O2 /DNDEBUG ^
   -DOCI_IMPORT_LINKAGE -DOCI_CHARSET_MBCS ^
   -Iinclude "%SCRIPT_DIR%lifetime_bench.cpp" ^
   /Fo.tmp\lifetime_bench.obj /Fe"%SCRIPT_DIR%lifetime_bench.exe" lib64\ocilib.lib
if errorlevel 1 (
    popd
    exit /b 1
)

copy /y lib64\ocilib.dll "%SCRIPT_DIR%ocilib.dll" >nul
if errorlevel 1 (
    popd
    exit /b 1
)

echo Built %SCRIPT_DIR%lifetime_bench.exe
popd
exit /b 0
