@echo off
rem Сборка утилиты загрузки данных (отдельное консольное приложение, СМ-18).
setlocal
cd /d "%~dp0"
if not exist build mkdir build

set "GPP="
where g++ >nul 2>nul && set "GPP=g++"
if not defined GPP if exist "C:\msys64\mingw64\bin\g++.exe" set "GPP=C:\msys64\mingw64\bin\g++.exe"
if not defined GPP goto nocompiler

echo Сборка garmoniya_import.exe...
"%GPP%" -std=c++17 -O2 -Wall -Wextra -DUNICODE -D_UNICODE -DNOMINMAX ^
    -Isrc -Isrc_import ^
    -static -static-libgcc -static-libstdc++ ^
    src_import\*.cpp src\db.cpp src\text.cpp src\config.cpp src\money.cpp src\dates.cpp ^
    src\security.cpp src\import_rules.cpp src\import_rules_people.cpp ^
    src\import_rules_orders.cpp src\import_rules_device.cpp ^
    -o build\garmoniya_import.exe -lodbc32 -lbcrypt -lshell32
if errorlevel 1 goto fail
echo Сборка успешна: build\garmoniya_import.exe
exit /b 0

:nocompiler
echo Не найден компилятор g++ (MSYS2 MinGW-w64).
exit /b 1

:fail
echo Сборка утилиты импорта завершилась с ошибкой.
exit /b 1
