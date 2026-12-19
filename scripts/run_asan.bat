rem Run the ASAN-instrumented MBCS x64 test suite (see build_asan.bat).
rem VsDevCmd puts clang_rt.asan_dynamic-x86_64.dll on PATH.
call "%~dp0set_msvc_env.bat" -arch=amd64 || exit /b 1
set OCILIB_LOG_LEVEL=DEBUG
set OCILIB_LOG_CAT=ALL
set OCILIB_LOG_OUTPUT=asan_log.txt
"%~dp0..\.build\output-asan\x64\release-mbcs\ocilib_tests.exe" %*
