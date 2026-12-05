@echo off
setlocal
call "%~dp0..\Tools\vsenv.cmd"
if errorlevel 1 exit /b 1
cd /d "%~dp0..\.."
if not exist src\build\obj\test_content_profiles mkdir src\build\obj\test_content_profiles
rem AddressSanitizer catches use after free, such as issue #73.
cl /nologo /utf-8 /std:c++20 /EHsc /W4 /O2 /Zi /MT /fsanitize=address /DNOMINMAX /I src\deps\msys\ucrt64\include src\Tests\test_content_profiles.cpp src\Settings\Settings.cpp /Fosrc\build\obj\test_content_profiles\ /Fdsrc\build\obj\test_content_profiles\ /Fesrc\build\bin\test_content_profiles.exe /link /INCREMENTAL:NO src\build\lib\libplacebo.lib advapi32.lib user32.lib
if errorlevel 1 exit /b 1
rem The sanitizer runtime next to the test, so it also starts without vsenv.
copy /y "%VCToolsInstallDir%bin\Hostx64\x64\clang_rt.asan_dynamic-x86_64.dll" src\build\bin\ >nul
if errorlevel 1 exit /b 1
if defined FRANKY_TEST_BUILD_ONLY exit /b 0
src\build\bin\test_content_profiles.exe
