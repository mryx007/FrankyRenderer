@echo off
setlocal
call "%~dp0..\Tools\vsenv.cmd"
cd /d "%~dp0..\"
rem AddressSanitizer stops the test at any use after free or overflow.
cl /nologo /utf-8 /std:c++20 /EHsc /W4 /O2 /MT /Zi /fsanitize=address Tests\test_motion_timing.cpp /Fobuild\obj\test_motion_timing.obj /Febuild\bin\test_motion_timing.exe /Fdbuild\obj\test_motion_timing.pdb /link /INCREMENTAL:NO user32.lib
