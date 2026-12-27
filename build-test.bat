@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cd /d "%~dp0"
if not exist build mkdir build
cl /nologo /Od /MT /std:c++17 /EHsc /W3 /DNOMINMAX /I sdk\inc tools\test_core.cpp /Fo:build\ /Fe:build\test_core.exe || exit /b 1
build\test_core.exe || exit /b 1
cl /nologo /O2 /MT /std:c++17 /EHsc /W4 /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS /I sdk\inc tools\test_carid.cpp /Fo:build\ /Fe:build\test_carid.exe /link sdk\lib\ViceHook.lib /DELAYLOAD:ViceHook.dll delayimp.lib || exit /b 1
build\test_carid.exe || exit /b 1
if not exist build\stub mkdir build\stub
cl /nologo /O2 /LD /MT /std:c++17 /EHsc /W3 /DSTUB /DVICEHOOK_BUILDING /I sdk\inc tools\test_page.cpp /Fo:build\stub\ /Fe:build\stub\ViceHook.dll || exit /b 1
cl /nologo /O2 /MT /std:c++17 /EHsc /W4 /DNOMINMAX /I sdk\inc tools\test_page.cpp /Fo:build\ /Fe:build\test_page.exe /link sdk\lib\ViceHook.lib /DELAYLOAD:ViceHook.dll delayimp.lib || exit /b 1
build\test_page.exe || exit /b 1
cl /nologo /O1 /MT /std:c++17 /EHsc /W3 /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS /I sdk\inc tools\test_run.cpp /Fo:build\ /Fe:build\test_run.exe /link user32.lib || exit /b 1
build\test_run.exe
