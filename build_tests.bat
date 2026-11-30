@echo off
rem Build and run unit tests (IS-02). Coverage instrumentation for gcov.
setlocal
cd /d "%~dp0"
if not exist build mkdir build
if not exist build\cov mkdir build\cov

set "GPP="
where g++ >nul 2>nul && set "GPP=g++"
if not defined GPP if exist "C:\msys64\mingw64\bin\g++.exe" set "GPP=C:\msys64\mingw64\bin\g++.exe"
if not defined GPP goto nocompiler

set "CFLAGS=-std=c++17 -O0 -g --coverage -Wall -Wextra -DUNICODE -D_UNICODE -DNOMINMAX"

echo Building business logic modules...
for %%f in (money dates text security duplicates import_rules import_rules_people import_rules_orders import_rules_device) do (
    "%GPP%" %CFLAGS% -Isrc -c src\%%f.cpp -o build\cov\%%f.o
    if errorlevel 1 goto fail
)

echo Building tests...
for %%f in (test_main test_money test_dates test_text test_security test_duplicates test_import_rules) do (
    "%GPP%" %CFLAGS% -Isrc -Itests -c tests\%%f.cpp -o build\cov\%%f.o
    if errorlevel 1 goto fail
)

"%GPP%" --coverage -static -static-libgcc -static-libstdc++ build\cov\*.o -o build\tests.exe -lbcrypt
if errorlevel 1 goto fail

del /q build\cov\*.gcda >nul 2>nul
echo.
echo Running tests...
build\tests.exe
set "TEST_RESULT=%errorlevel%"
echo.
if "%TEST_RESULT%"=="0" goto passed
echo Some checks failed. Exit code: %TEST_RESULT%
exit /b %TEST_RESULT%

:passed
echo All checks passed.
exit /b 0

:nocompiler
echo g++ not found (MSYS2 MinGW-w64).
exit /b 1

:fail
echo Test build failed.
exit /b 1
