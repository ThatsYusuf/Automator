@echo off
setlocal
cd /d "%~dp0"
where cl >nul 2>nul || (echo Open the x64 Native Tools Command Prompt for Visual Studio first. & exit /b 1)
if not exist bin mkdir bin
rc /nologo /i native /fo bin\app.res native\app.rc
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /O2 /EHsc /utf-8 /W4 /MT /DUNICODE /D_UNICODE native\main.cpp bin\app.res /Fo:bin\main.obj /Fe:bin\AutomatorQuick.exe /link /SUBSYSTEM:WINDOWS user32.lib gdi32.lib comdlg32.lib shell32.lib
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /EHsc /W4 tests\test_macro.cpp /Fo:bin\test_macro.obj /Fe:bin\test_macro.exe
if errorlevel 1 exit /b 1
bin\test_macro.exe
if errorlevel 1 exit /b 1
echo Build complete: bin\AutomatorQuick.exe
