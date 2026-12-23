@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cd /d "%~dp0"
if not exist build mkdir build
cl /nologo /Od /MT /std:c++17 /EHsc /W3 /DNOMINMAX /I sdk\inc tools\test_core.cpp /Fo:build\ /Fe:build\test_core.exe || exit /b 1
build\test_core.exe || exit /b 1
cl /nologo /O2 /MT /std:c++17 /EHsc /W4 /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS /I sdk\inc tools\test_carid.cpp /Fo:build\ /Fe:build\test_carid.exe /link sdk\lib\ViceHook.lib /DELAYLOAD:ViceHook.dll delayimp.lib || exit /b 1
build\test_carid.exe
