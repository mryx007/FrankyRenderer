@echo off
setlocal
call "%~dp0..\Tools\vsenv.cmd"
if errorlevel 1 exit /b 1
cd /d "%~dp0..\"
if not exist build\obj mkdir build\obj
if not exist build\bin mkdir build\bin
cl /nologo /utf-8 /std:c++20 /EHsc /W4 /O2 /MT /I . Tests\test_black_bar_films.cpp /Fobuild\obj\test_black_bar_films.obj /Febuild\bin\test_black_bar_films.exe
if errorlevel 1 exit /b 1
