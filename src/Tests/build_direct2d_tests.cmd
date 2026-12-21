@echo off
setlocal
call "%~dp0..\Tools\vsenv.cmd"
if errorlevel 1 exit /b 1
cd /d "%~dp0..\"
rem Own object folder: the renderer build has a Settings.obj of its own.
if not exist build\obj\test_direct2d_model mkdir build\obj\test_direct2d_model
cl /nologo /utf-8 /std:c++20 /EHsc /W3 /O2 /MT /DUNICODE /D_UNICODE /DNOMINMAX /I deps\msys\ucrt64\include Tests\test_direct2d_model.cpp Settings\Settings.cpp /Fobuild\obj\test_direct2d_model\ /Febuild\bin\test_direct2d_model.exe /link d2d1.lib dwrite.lib comdlg32.lib comctl32.lib build\lib\libplacebo.lib ole32.lib oleaut32.lib user32.lib gdi32.lib advapi32.lib
if errorlevel 1 exit /b 1
rem "build" only compiles; push_nightly.py runs it isolated through run_tests.py.
if /i "%~1"=="build" exit /b 0
build\bin\test_direct2d_model.exe
