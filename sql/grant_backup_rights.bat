@echo off
rem Назначение: выдать службе SQL Server право записи в каталог резервных копий (СМ-15).
rem Запускать от имени администратора: правой кнопкой -> «Запуск от имени администратора».
setlocal
cd /d "%~dp0.."
if not exist backup mkdir backup

rem Имя учётной записи зависит от экземпляра SQL Server; команды для двух типовых вариантов.
icacls "backup" /grant "NT SERVICE\MSSQLSERVER:(OI)(CI)F"
icacls "backup" /grant "NT SERVICE\MSSQL$SQLEXPRESS:(OI)(CI)F"

echo.
echo Готово. Теперь резервное копирование из приложения должно работать.
pause
