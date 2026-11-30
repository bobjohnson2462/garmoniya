@echo off
rem Сборка стенда замеров алгоритма поиска дублей (АЛ-04, АЛ-05).
setlocal
cd /d "%~dp0"
if not exist build mkdir build

set "GPP="
where g++ >nul 2>nul && set "GPP=g++"
if not defined GPP if exist "C:\msys64\mingw64\bin\g++.exe" set "GPP=C:\msys64\mingw64\bin\g++.exe"
if not defined GPP goto nocompiler

echo Сборка bench_duplicates.exe...
"%GPP%" -std=c++17 -O2 -Wall -Wextra -DUNICODE -D_UNICODE -DNOMINMAX ^
    -Isrc -static -static-libgcc -static-libstdc++ ^
    tools\bench_duplicates.cpp src\duplicates.cpp src\import_rules.cpp src\import_rules_people.cpp ^
    src\import_rules_orders.cpp src\import_rules_device.cpp src\text.cpp ^
    -o build\bench_duplicates.exe
if errorlevel 1 goto fail
echo Сборка успешна: build\bench_duplicates.exe
exit /b 0

:nocompiler
echo Не найден компилятор g++ (MSYS2 MinGW-w64).
exit /b 1

:fail
echo Сборка стенда завершилась с ошибкой.
exit /b 1
