@echo off
setlocal
if not "%~1"=="" exit /b 2
set "rendererBin=build\bin"
set "rendererObj=build\obj"
set "rendererImport=build\lib\FrankyRenderer.lib"
rem FRANKY_SANITIZE=1 builds a copy with AddressSanitizer in build\asan for the
rem GPU checks (Tools\run_sanitized_checks.py); the normal build is unchanged.
set "rendererSanitize="
if defined FRANKY_SANITIZE (
 set "rendererBin=build\asan\bin"
 set "rendererObj=build\asan\obj"
 set "rendererImport=build\asan\lib\FrankyRenderer.lib"
 set "rendererSanitize=/Zi /FS /fsanitize=address /Fdbuild\asan\obj\FrankyRenderer.pdb"
)
call "%~dp0..\Tools\build_base.cmd"
if errorlevel 1 exit /b 1
call "%~dp0..\Tools\build_overlay.cmd"
if errorlevel 1 exit /b 1
call "%~dp0..\Tools\vsenv.cmd"
cd /d "%~dp0..\"
if not exist "%rendererBin%" mkdir "%rendererBin%"
if not exist "%rendererObj%" mkdir "%rendererObj%"
for %%I in ("%rendererImport%") do if not exist "%%~dpI" mkdir "%%~dpI"
xcopy /E /I /Y Shaders\PlayKit "%rendererBin%\shaders\PlayKit" >nul
if errorlevel 1 exit /b 1
lib /nologo /def:build\libplacebo.def /machine:x64 /out:build\lib\libplacebo.lib
if errorlevel 1 exit /b 1
rem Menu translations (translations\*.po) become embedded resources.
python "%~dp0translations.py" rc "%rendererObj%\translations.rc"
if errorlevel 1 exit /b 1
rem The version or build shown in the settings window (UI/BuildInfo.h).
python "%~dp0build_label.py" "%rendererObj%\BuildLabel.h"
if errorlevel 1 exit /b 1
rc /nologo /c65001 /i "%rendererObj%" /fo"%rendererObj%\Renderer.res" Renderer\Renderer.rc
if errorlevel 1 exit /b 1
rem /MP compiles the source files in parallel (same code, about 2x faster).
cl /nologo /MP /utf-8 /std:c++20 /EHsc /W4 /O2 /MT %rendererSanitize% /DUNICODE /D_UNICODE /D_WIN32_WINNT=0x0A00 /DNOMINMAX /I "%rendererObj%" /I deps\lavffmpeg\include /I deps\msys\ucrt64\include /I DirectShow\external\BaseClasses /LD DolbyVision\Processor.cpp Renderer\Backend.cpp Renderer\ColorManagement.cpp Renderer\PixelLayout.cpp Renderer\MediaFormat.cpp Renderer\MediaSampleSideData.cpp Renderer\SideDataAllocator.cpp Settings\Settings.cpp Renderer\Filter.cpp UI\Direct2DSettingsHost.cpp UI\Direct2DSettingsPage.cpp Renderer\dllmain.cpp /Fo"%rendererObj%\\" /Fe"%rendererBin%\FrankyRenderer.ax" /link /LTCG /DEF:Renderer\Renderer.def /IMPLIB:"%rendererImport%" "%rendererObj%\Renderer.res" build\lib\BaseClasses.lib build\lib\libplacebo.lib deps\lavffmpeg\lib\avformat-lav-63.lib deps\lavffmpeg\lib\avcodec-lav-63.lib deps\lavffmpeg\lib\avutil-lav-61.lib deps\lavffmpeg\lib\libdovi.lib d3dcompiler.lib d2d1.lib dwrite.lib comdlg32.lib strmiids.lib d3d11.lib dxgi.lib user32.lib gdi32.lib ole32.lib oleaut32.lib advapi32.lib winmm.lib uuid.lib

if errorlevel 1 exit /b 1
copy /y deps\lavffmpeg\bin\*.dll "%rendererBin%\" >nul
if errorlevel 1 exit /b 1
if defined FRANKY_SANITIZE (
 copy /y build\bin\*.dll "%rendererBin%\" >nul
 copy /y "%VCToolsInstallDir%bin\Hostx64\x64\clang_rt.asan_dynamic-x86_64.dll" "%rendererBin%\" >nul
)
exit /b %errorlevel%
