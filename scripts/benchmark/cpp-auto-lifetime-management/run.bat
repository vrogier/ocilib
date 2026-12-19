@echo off
setlocal
set "SCRIPT_DIR=%~dp0"

if not exist "%SCRIPT_DIR%lifetime_bench.exe" (
    call "%SCRIPT_DIR%build.bat"
    if errorlevel 1 exit /b 1
)

"%SCRIPT_DIR%lifetime_bench.exe" %*
exit /b %errorlevel%
