@echo off
REM ----------------------------------------------------------------------------
REM cppcheck_cppapi.bat
REM
REM Static analysis of the OCILIB C++ API (include\ocilibcpp) using cppcheck.
REM The C++ API is header-only. We analyze the umbrella header include\ocilib.hpp
REM as a single translation unit: it pulls in types.hpp plus all detail\*.hpp
REM implementation headers, which eliminates false positives (e.g. members
REM reported as unused because cppcheck cannot see usage across isolated
REM header files) and lets cppcheck check template code in full context.
REM
REM Usage:
REM   scripts\cppcheck_cppapi.bat [report-file]
REM
REM Environment overrides:
REM   CPPCHECK       - path to cppcheck.exe
REM   ORACLE_INCLUDE - path to Oracle SDK include dir (containing oci.h)
REM ----------------------------------------------------------------------------

setlocal enabledelayedexpansion

set "ROOT=%~dp0.."
if not defined CPPCHECK set "CPPCHECK=C:\Program Files\Cppcheck\cppcheck.exe"
if not defined ORACLE_INCLUDE set "ORACLE_INCLUDE=C:\oracle\Clients\instantclient_19_25\sdk\include"

set "REPORT=%~1"
if not defined REPORT (
    if not exist "%ROOT%\.tmp" mkdir "%ROOT%\.tmp"
    set "REPORT=%ROOT%\.tmp\cppcheck_cppapi_report.txt"
)

if not exist "%CPPCHECK%" (
    echo ERROR: cppcheck not found at "%CPPCHECK%"
    echo Set the CPPCHECK environment variable to cppcheck.exe path.
    exit /b 2
)

if not exist "%ORACLE_INCLUDE%\oci.h" (
    echo WARNING: oci.h not found in "%ORACLE_INCLUDE%"
    echo Set ORACLE_INCLUDE to your Oracle instant client SDK include dir.
)

echo Running cppcheck on OCILIB C++ API (include\ocilibcpp)...
echo Report file: %REPORT%

"%CPPCHECK%" ^
    --enable=warning,style,performance,portability ^
    --std=c++17 ^
    --platform=win64 ^
    --language=c++ ^
    --inline-suppr ^
    --max-configs=1 ^
    -j 4 ^
    -D_WIN32 -D_WINDOWS -D_DEBUG -DOCI_CHARSET_MBCS -DOCI_IMPORT_RUNTIME "-DOCI_API=__stdcall" ^
    --template=gcc ^
    --suppress=noExplicitConstructor ^
    --suppress=missingIncludeSystem ^
    --suppress=missingInclude ^
    --suppress=unmatchedSuppression ^
    -I "%ROOT%\include" ^
    -I "%ROOT%\include\ocilibcpp" ^
    -I "%ORACLE_INCLUDE%" ^
    "%ROOT%\include\ocilib.hpp" ^
    2> "%REPORT%"

set "RC=%ERRORLEVEL%"
echo.
type "%REPORT%"
echo.
if %RC%==0 (
    echo cppcheck completed - no errors reported.
) else (
    echo cppcheck finished with exit code %RC% - see %REPORT%
)
exit /b %RC%
