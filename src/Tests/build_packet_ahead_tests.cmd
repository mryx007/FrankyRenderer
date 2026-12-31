@echo off
setlocal
call "%~dp0..\Tools\vsenv.cmd"
if errorlevel 1 exit /b 1
cd /d "%~dp0..\"
rem AddressSanitizer stops the test at any use after free or overflow.
cl /nologo /utf-8 /std:c++20 /EHsc /W4 /O2 /MT /Zi /fsanitize=address /DNOMINMAX /external:W0 /external:I deps\lavffmpeg\include /I . Tests\test_packet_ahead.cpp /Fobuild\obj\test_packet_ahead.obj /Febuild\bin\test_packet_ahead.exe /Fdbuild\obj\test_packet_ahead.pdb /link /INCREMENTAL:NO deps\lavffmpeg\lib\avformat-lav-63.lib deps\lavffmpeg\lib\avcodec-lav-63.lib deps\lavffmpeg\lib\avutil-lav-61.lib
if errorlevel 1 exit /b 1
if defined FRANKY_TEST_BUILD_ONLY exit /b 0
copy /y "%VCToolsInstallDir%bin\Hostx64\x64\clang_rt.asan_dynamic-x86_64.dll" build\bin\ >nul
build\bin\test_packet_ahead.exe
exit /b %errorlevel%
