rem Build the MBCS x64 test suite with MSVC AddressSanitizer (/fsanitize=address).
rem Output goes to dedicated .build subtrees so it never mixes with the regular
rem release-mbcs objects used by coverage runs.
rem Note: MSVC ASAN does not perform leak detection (no LSan on Windows);
rem run the Linux ASan+UBSan+LSan build for leak gating.
call "c:\Program Files\Microsoft Visual Studio\18\Enterprise\Common7\Tools\VsDevCmd.bat" -arch=amd64
msbuild "%~dp0..\msvc\tests\ocilib_tests.vcxproj" /p:Configuration=release-mbcs /p:Platform=x64 /p:EnableASAN=true /p:IntDir="..\..\.build\intermediate-asan\x64\release-mbcs\tests\\" /p:OutDir="..\..\.build\output-asan\x64\release-mbcs\\" /m /v:minimal /nologo
