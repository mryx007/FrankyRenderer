@echo off
setlocal
call "%~dp0..\Tools\vsenv.cmd"
if errorlevel 1 exit /b 1
cd /d "%~dp0..\"
rem Plays real files through the pinned LAV Filters (Tools\fetch_test_filters.py).
python Tools\fetch_test_filters.py
if errorlevel 1 exit /b 1
cl /nologo /utf-8 /std:c++20 /EHsc /W4 /O2 /MT /DUNICODE /D_UNICODE /DNOMINMAX /I . Tests\test_file_playback.cpp /Fobuild\obj\test_file_playback.obj /Febuild\bin\test_file_playback.exe /link strmiids.lib ole32.lib oleaut32.lib user32.lib gdi32.lib
if errorlevel 1 exit /b 1
rem Report replays: the report's settings in the renderer's own format.
cl /nologo /utf-8 /std:c++20 /EHsc /W4 /O2 /MT /DNOMINMAX /I . /I deps\msys\ucrt64\include Tests\report_settings.cpp Settings\Settings.cpp /Fobuild\obj\ /Febuild\bin\report_settings.exe /link build\lib\libplacebo.lib user32.lib advapi32.lib shell32.lib ole32.lib
exit /b %errorlevel%
