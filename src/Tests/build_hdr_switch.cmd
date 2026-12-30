@echo off
setlocal
call "%~dp0..\Tools\vsenv.cmd"
if errorlevel 1 exit /b 1
cd /d "%~dp0..\"
if not exist build\obj mkdir build\obj
if not exist build\bin mkdir build\bin
cl /nologo /utf-8 /std:c++20 /EHsc /W4 /O2 /MT /DUNICODE /D_UNICODE /D_WIN32_WINNT=0x0A00 /DNOMINMAX /I . /I deps\msys\ucrt64\include Tests\hdr_switch.cpp /Fobuild\obj\hdr_switch.obj /Febuild\bin\hdr_switch.exe /link user32.lib advapi32.lib
