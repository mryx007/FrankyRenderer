@echo off
setlocal
call "%~dp0..\Tools\vsenv.cmd"
if errorlevel 1 exit /b 1
cd /d "%~dp0..\"
rem AddressSanitizer stops the test at any use after free or overflow.
cl /nologo /utf-8 /std:c++20 /EHsc /W4 /O2 /MT /Zi /fsanitize=address Tests\test_presentation_timing.cpp /Fobuild\obj\test_presentation_timing.obj /Febuild\bin\test_presentation_timing.exe /Fdbuild\obj\test_presentation_timing.pdb /link /INCREMENTAL:NO user32.lib
if errorlevel 1 exit /b 1
if defined FRANKY_TEST_BUILD_ONLY exit /b 0
copy /y "%VCToolsInstallDir%bin\Hostx64\x64\clang_rt.asan_dynamic-x86_64.dll" build\bin\ >nul
build\bin\test_presentation_timing.exe
