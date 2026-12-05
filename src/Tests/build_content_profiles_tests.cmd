@echo off
setlocal
call "%~dp0..\Tools\vsenv.cmd"
if errorlevel 1 exit /b 1
cd /d "%~dp0..\.."
if not exist src\build\obj\test_content_profiles mkdir src\build\obj\test_content_profiles
rem AddressSanitizer stops the test at any use after free or overflow.
cl /nologo /utf-8 /std:c++20 /EHsc /W4 /O2 /MT /Zi /fsanitize=address /DNOMINMAX /I src\deps\msys\ucrt64\include src\Tests\test_content_profiles.cpp src\Settings\Settings.cpp /Fosrc\build\obj\test_content_profiles\ /Fesrc\build\bin\test_content_profiles.exe /Fdsrc\build\obj\test_content_profiles.pdb /link /INCREMENTAL:NO src\build\lib\libplacebo.lib advapi32.lib user32.lib
if errorlevel 1 exit /b 1
if defined FRANKY_TEST_BUILD_ONLY exit /b 0
copy /y "%VCToolsInstallDir%bin\Hostx64\x64\clang_rt.asan_dynamic-x86_64.dll" src\build\bin\ >nul
src\build\bin\test_content_profiles.exe
