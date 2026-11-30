@echo off
rem Measure line coverage of business logic with gcov (IS-02).
setlocal
cd /d "%~dp0"

call build_tests.bat
if errorlevel 1 goto fail

set "GCOV="
where gcov >nul 2>nul && set "GCOV=gcov"
if not defined GCOV if exist "C:\msys64\mingw64\bin\gcov.exe" set "GCOV=C:\msys64\mingw64\bin\gcov.exe"
if not defined GCOV goto nogcov

echo.
echo Line coverage by file:
"%GCOV%" -o build\cov src\money.cpp src\dates.cpp src\text.cpp src\security.cpp src\duplicates.cpp src\import_rules.cpp src\import_rules_people.cpp src\import_rules_orders.cpp src\import_rules_device.cpp > build\coverage.txt
type build\coverage.txt

echo.
powershell -NoProfile -ExecutionPolicy Bypass -File tools\coverage_summary.ps1

del /q *.gcov >nul 2>nul
exit /b 0

:nogcov
echo gcov not found (part of MSYS2 MinGW-w64).
exit /b 1

:fail
echo Coverage not measured: tests failed.
exit /b 1
