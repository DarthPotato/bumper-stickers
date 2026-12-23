@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cd /d "%~dp0"
if not exist build mkdir build
cl /nologo /Od /MT /std:c++17 /EHsc /W3 /DNOMINMAX /I sdk\inc tools\test_core.cpp /Fo:build\ /Fe:build\test_core.exe || exit /b 1
build\test_core.exe
