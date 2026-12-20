@echo off
setlocal
call "%~dp0..\Tools\vsenv.cmd"
if errorlevel 1 exit /b 1
cd /d "%~dp0..\"
rem Run by Tests\compare_renderers.py with the pinned filters (Tools\fetch_test_filters.py).
python Tools\fetch_test_filters.py
if errorlevel 1 exit /b 1
cl /nologo /utf-8 /std:c++20 /EHsc /W4 /O2 /MT /DUNICODE /D_UNICODE /D_WIN32_WINNT=0x0A00 /DNOMINMAX /I . Tests\test_renderer_comparison.cpp /Fobuild\obj\test_renderer_comparison.obj /Febuild\bin\test_renderer_comparison.exe
exit /b %errorlevel%
