@echo off
setlocal
call "%~dp0..\Tools\vsenv.cmd"
if errorlevel 1 exit /b 1
cd /d "%~dp0..\"
if not exist build\obj mkdir build\obj
if not exist build\bin mkdir build\bin
cl /nologo /utf-8 /std:c++20 /EHsc /W4 /O2 /MT /DUNICODE /D_UNICODE /D_WIN32_WINNT=0x0A00 /DNOMINMAX /I . /I deps\msys\ucrt64\include Tests\switch_helper.cpp /Fobuild\obj\switch_helper.obj /Febuild\bin\switch_helper.exe /link user32.lib advapi32.lib
