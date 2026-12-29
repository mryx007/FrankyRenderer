@echo off
setlocal
call "%~dp0..\Tools\vsenv.cmd"
if errorlevel 1 exit /b 1
cd /d "%~dp0..\"
if not exist build\obj\menu_keys mkdir build\obj\menu_keys
cl /nologo /utf-8 /std:c++20 /EHsc /W3 /O2 /MT /DUNICODE /D_UNICODE /DNOMINMAX /I . /I deps\msys\ucrt64\include Tests\test_menu_keys.cpp Settings\Settings.cpp /Fobuild\obj\menu_keys\ /Febuild\bin\test_menu_keys.exe /link d2d1.lib dwrite.lib windowscodecs.lib build\lib\libplacebo.lib comdlg32.lib comctl32.lib ole32.lib oleaut32.lib user32.lib gdi32.lib advapi32.lib shell32.lib shlwapi.lib dwmapi.lib
if errorlevel 1 exit /b 1
rem The menu writes settings: run it only through the runner.
python "%~dp0run_tests.py" --menu-keys
