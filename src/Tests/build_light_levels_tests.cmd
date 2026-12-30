@echo off
setlocal
call "%~dp0..\Tools\build_overlay.cmd"
if errorlevel 1 exit /b 1
call "%~dp0..\Tools\vsenv.cmd"
cd /d "%~dp0..\"
rem FRANKY_SANITIZE=1 builds it with AddressSanitizer into build\asan.
set "testObj=build\obj\test_light_levels\"
set "testBin=build\bin"
set "testSanitize="
if defined FRANKY_SANITIZE (
 set "testObj=build\asan\obj\test_light_levels\"
 set "testBin=build\asan\bin"
 set "testSanitize=/Zi /fsanitize=address /Fdbuild\asan\obj\test_light_levels.pdb"
)
if not exist "%testObj%" mkdir "%testObj%"
if not exist "%testBin%" mkdir "%testBin%"
cl /nologo /MP /utf-8 /std:c++20 /EHsc /W4 /O2 /MT /DNOMINMAX /DPLACEBO_TEST_PRESENT_PIXELS /I deps\msys\ucrt64\include Renderer\Backend.cpp Renderer\ColorManagement.cpp Renderer\PixelLayout.cpp Settings\Settings.cpp Tests\test_light_levels.cpp /Fo%testObj% /Fe%testBin%\test_light_levels.exe %testSanitize% /link build\lib\libplacebo.lib d3d11.lib dxgi.lib user32.lib advapi32.lib
