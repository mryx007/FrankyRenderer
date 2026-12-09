@echo off
setlocal
call "%~dp0..\Tools\build_overlay.cmd"
if errorlevel 1 exit /b 1
call "%~dp0..\Tools\vsenv.cmd"
cd /d "%~dp0..\"
xcopy /E /I /Y Shaders\PlayKit "build\bin\shaders\PlayKit" >nul
cl/nologo /utf-8 /std:c++20 /EHsc /W4 /O2 /MT /DNOMINMAX /DPLACEBO_TEST_PRESENT_PIXELS /I deps\msys\ucrt64\include Renderer\Backend.cpp Renderer\ColorManagement.cpp Renderer\PixelLayout.cpp Renderer\MediaFormat.cpp Settings\Settings.cpp Tests\test_resize_shaders.cpp /Fobuild\obj\ /Febuild\bin\test_resize_shaders.exe /link build\lib\libplacebo.lib d3d11.lib dxgi.lib user32.lib advapi32.lib strmiids.lib ole32.lib version.lib
