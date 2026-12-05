@echo off
setlocal
call "%~dp0..\Tools\vsenv.cmd"
if errorlevel 1 exit /b 1
cd /d "%~dp0..\"
if not exist build\obj\test_field_order mkdir build\obj\test_field_order
rem AddressSanitizer stops the test at any use after free or overflow.
cl /nologo /utf-8 /std:c++20 /EHsc /W4 /O2 /MT /Zi /fsanitize=address /DNOMINMAX /I . /I deps\msys\ucrt64\include Tests\test_field_order.cpp /Fobuild\obj\test_field_order\ /Febuild\bin\test_field_order.exe /Fdbuild\obj\test_field_order.pdb /link /INCREMENTAL:NO d3d11.lib
if errorlevel 1 exit /b 1
if defined FRANKY_TEST_BUILD_ONLY exit /b 0
copy /y "%VCToolsInstallDir%bin\Hostx64\x64\clang_rt.asan_dynamic-x86_64.dll" build\bin\ >nul
build\bin\test_field_order.exe
exit /b %errorlevel%
