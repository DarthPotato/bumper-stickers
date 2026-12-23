@echo off
rem Builds BumperStickers.asi with MSVC (x64). Run from any folder.
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cd /d "%~dp0"
if not exist build mkdir build
cl /nologo /O2 /MT /std:c++17 /EHsc /W4 /DNDEBUG /DNOMINMAX /I sdk\inc src\bumperstickers.cpp /Fo:build\ /link /DLL /OUT:build\BumperStickers.asi sdk\lib\ViceHook.lib user32.lib || exit /b 1
