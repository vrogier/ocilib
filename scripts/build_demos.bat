rem Build all demo apps and samples (MSVC, x64 release-mbcs).
rem Demos are not part of the test build: this is the gate that keeps them compiling.
rem Exit code is nonzero if any solution fails to build.
call "%~dp0set_msvc_env.bat" -arch=amd64 || exit /b 1

set FAILED=0

msbuild "%~dp0..\msvc\apps\ocilib_apps.sln" /p:Configuration=release-mbcs /p:Platform=x64 /m /v:minimal /nologo || set FAILED=1
msbuild "%~dp0..\msvc\samples\ocilib_samples_c.sln" /p:Configuration=release-mbcs /p:Platform=x64 /m /v:minimal /nologo || set FAILED=1
msbuild "%~dp0..\msvc\samples\ocilib_samples_cpp.sln" /p:Configuration=release-mbcs /p:Platform=x64 /m /v:minimal /nologo || set FAILED=1

if "%FAILED%"=="1" (
    echo DEMO BUILD FAILED 1>&2
    exit /b 1
)
echo All demo solutions built successfully.
