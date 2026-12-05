@echo off
setlocal
call "%~dp0..\Tools\vsenv.cmd"
if errorlevel 1 exit /b 1
cd /d "%~dp0..\"
rem Plays real files through the pinned LAV Filters (Tools\fetch_test_filters.py).
python Tools\fetch_test_filters.py
if errorlevel 1 exit /b 1
cl /nologo /utf-8 /std:c++20 /EHsc /W4 /O2 /MT /DUNICODE /D_UNICODE /DNOMINMAX /I . Tests\test_file_playback.cpp /Fobuild\obj\test_file_playback.obj /Febuild\bin\test_file_playback.exe /link strmiids.lib ole32.lib oleaut32.lib user32.lib gdi32.lib
exit /b %errorlevel%
