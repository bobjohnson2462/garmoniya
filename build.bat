@echo off
setlocal
cd /d "%~dp0"
if not exist build mkdir build

rem MSVC (cl) требует Windows SDK с заголовками UCRT (crtdbg.h).
set "SDK_INCLUDE="
for /d %%d in ("%ProgramFiles(x86)%\Windows Kits\10\Include\10.*") do set "SDK_INCLUDE=%%d"

if not defined SDK_INCLUDE goto mingw

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "VSPATH="
for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSPATH=%%i"
if not defined VSPATH goto mingw

call "%VSPATH%\VC\Auxiliary\Build\vcvars64.bat" >nul
echo Сборка MSVC...
rc /nologo /fo build\app.res src_sys\app.rc
if errorlevel 1 goto fail
cl /nologo /std:c++17 /EHsc /utf-8 /W4 /O2 /MT /DUNICODE /D_UNICODE /DNOMINMAX /Isrc /Isrc_sys ^
   /Fobuild\ /Febuild\garmoniya.exe src\*.cpp src_sys\*.c build\app.res ^
   /link odbc32.lib bcrypt.lib gdi32.lib winspool.lib winmm.lib psapi.lib advapi32.lib shell32.lib gdiplus.lib ole32.lib
if errorlevel 1 goto fail
echo.
echo Сборка успешна: build\garmoniya.exe
exit /b 0

:mingw
set "GPP="
where g++ >nul 2>nul && set "GPP=g++"
if not defined GPP if exist "C:\msys64\mingw64\bin\g++.exe" set "GPP=C:\msys64\mingw64\bin\g++.exe"
if not defined GPP goto nocompiler

set "GCC="
where gcc >nul 2>nul && set "GCC=gcc"
if not defined GCC if exist "C:\msys64\mingw64\bin\gcc.exe" set "GCC=C:\msys64\mingw64\bin\gcc.exe"
if not defined GCC goto nocompiler

echo Сборка системного модуля (C)...
for %%f in (sys_win sys_print sys_files sys_process) do (
    "%GCC%" -c -O2 -Wall -DUNICODE -D_UNICODE -DNOMINMAX src_sys\%%f.c -o build\%%f.o
    if errorlevel 1 goto fail
)

set "WINDRES="
where windres >nul 2>nul && set "WINDRES=windres"
if not defined WINDRES if exist "C:\msys64\mingw64\bin\windres.exe" set "WINDRES=C:\msys64\mingw64\bin\windres.exe"
if defined WINDRES (
    echo Сборка ресурсов: иконка...
    "%WINDRES%" src_sys\app.rc -O coff -o build\app_res.o
    if errorlevel 1 goto fail
)

echo Сборка MinGW g++ (статическая, без DLL)...
"%GPP%" -std=c++17 -O2 -Wall -Wextra -DUNICODE -D_UNICODE -DNOMINMAX ^
    -static -static-libgcc -static-libstdc++ -Isrc -Isrc_sys ^
    src\*.cpp build\sys_win.o build\sys_print.o build\sys_files.o build\sys_process.o build\app_res.o -o build\garmoniya.exe ^
    -lodbc32 -lbcrypt -lgdi32 -lwinspool -lwinmm -lpsapi -ladvapi32 -lshell32 -lgdiplus -lole32
if errorlevel 1 goto fail
echo.
echo Сборка успешна: build\garmoniya.exe
exit /b 0

:nocompiler
echo Не найден компилятор C++: установите Visual Studio Build Tools с Windows SDK
echo или MSYS2 MinGW-w64 (C:\msys64\mingw64\bin\g++.exe).
exit /b 1

:fail
echo Сборка завершилась с ошибкой.
exit /b 1
