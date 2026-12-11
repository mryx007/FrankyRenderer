@echo off
setlocal
call "%~dp0..\Tools\vsenv.cmd"
if errorlevel 1 exit /b 1
cd /d "%~dp0..\"
if not exist build\obj\test_stream_info mkdir build\obj\test_stream_info
rem AddressSanitizer stops the test at any use after free or overflow.
cl /nologo /utf-8 /std:c++20 /EHsc /W4 /O2 /MT /Zi /fsanitize=address /DNOMINMAX /I . /I deps\msys\ucrt64\include Tests\test_stream_info.cpp /Fobuild\obj\test_stream_info\ /Febuild\bin\test_stream_info.exe /Fdbuild\obj\test_stream_info.pdb /link /INCREMENTAL:NO ole32.lib strmiids.lib
if errorlevel 1 exit /b 1
if defined FRANKY_TEST_BUILD_ONLY exit /b 0
copy /y "%VCToolsInstallDir%bin\Hostx64\x64\clang_rt.asan_dynamic-x86_64.dll" build\bin\ >nul
build\bin\test_stream_info.exe
exit /b %errorlevel%
