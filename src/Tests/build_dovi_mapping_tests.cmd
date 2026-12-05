@echo off
setlocal
call "%~dp0..\Tools\vsenv.cmd"
if errorlevel 1 exit /b 1
cd /d "%~dp0..\"
if not exist build\obj\test_dovi_mapping mkdir build\obj\test_dovi_mapping
rem AddressSanitizer stops the test at any use after free or overflow.
cl /nologo /utf-8 /std:c++20 /EHsc /W4 /O2 /MT /Zi /fsanitize=address /DUNICODE /D_UNICODE /DNOMINMAX /I deps\msys\ucrt64\include /I DirectShow\external\BaseClasses Tests\test_dovi_mapping.cpp Renderer\PixelLayout.cpp /Fobuild\obj\test_dovi_mapping\ /Febuild\bin\test_dovi_mapping.exe /Fdbuild\obj\test_dovi_mapping.pdb /link /INCREMENTAL:NO build\lib\libplacebo.lib strmiids.lib uuid.lib ole32.lib user32.lib
if errorlevel 1 exit /b 1
if defined FRANKY_TEST_BUILD_ONLY exit /b 0
copy /y "%VCToolsInstallDir%bin\Hostx64\x64\clang_rt.asan_dynamic-x86_64.dll" build\bin\ >nul
build\bin\test_dovi_mapping.exe
exit /b %errorlevel%
