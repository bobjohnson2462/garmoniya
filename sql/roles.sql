-- Назначение: роли СУБД с минимальными правами (ДН-03). Необязательный скрипт.
-- Автор: студент, 30.11.2026.
-- Выполнять от имени администратора SQL Server, например:
--   sqlcmd -S localhost -E -C -v app_password="СложныйПароль" -i sql\roles.sql
-- Пароль не хранится в репозитории и задаётся при запуске скрипта.
-- Приложение по умолчанию подключается под Windows-учётной записью;
-- чтобы работать под этой ролью, задайте в config.ini:
--   trusted=no, user=garmoniya_app, password=<тот же пароль>

USE Garmoniya;
GO

IF NOT EXISTS (SELECT 1 FROM sys.sql_logins WHERE name = N'garmoniya_app')
    CREATE LOGIN garmoniya_app WITH PASSWORD = N'$(app_password)', CHECK_POLICY = OFF;
GO

IF NOT EXISTS (SELECT 1 FROM sys.database_principals WHERE name = N'garmoniya_app')
    CREATE USER garmoniya_app FOR LOGIN garmoniya_app;
GO

GRANT SELECT, INSERT, UPDATE, DELETE ON SCHEMA::dbo TO garmoniya_app;
GO

-- Права на создание объектов не выдаются: структуру БД разворачивает администратор.
