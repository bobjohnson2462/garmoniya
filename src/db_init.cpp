// Назначение: первичная настройка базы данных и выполнение sql-скрипта.
// Автор: студент, 30.11.2026.

#include "db_init.h"

#include "demo_data.h"
#include "text.h"

#include <fstream>
#include <sstream>
#include <vector>

namespace
{
bool read_file(const std::string& path, std::string& content)
{
    std::ifstream file(path.c_str(), std::ios::binary);
    if (!file.good())
    {
        return false;
    }
    std::ostringstream stream;
    stream << file.rdbuf();
    content = stream.str();
    return true;
}

std::vector<std::string> split_batches(const std::string& content)
{
    std::vector<std::string> batches;
    std::istringstream stream(content);
    std::string line;
    std::string current;
    while (std::getline(stream, line))
    {
        if (iequals(trim(line), "go"))
        {
            if (!trim(current).empty())
            {
                batches.push_back(current);
            }
            current.clear();
            continue;
        }
        current += line + "\n";
    }
    if (!trim(current).empty())
    {
        batches.push_back(current);
    }
    return batches;
}

bool run_script(Db& db, const std::string& path, std::string& error)
{
    std::string content;
    if (!read_file(path, content))
    {
        error = "Не удалось прочитать файл " + path;
        return false;
    }
    std::vector<std::string> batches = split_batches(content);
    for (size_t index = 0; index < batches.size(); ++index)
    {
        if (!db.exec(batches[index], error))
        {
            error = "Пакет " + std::to_string(index + 1) + ": " + error;
            return false;
        }
    }
    return true;
}

bool table_exists(Db& db, const std::string& name, bool& exists, std::string& error)
{
    Params params;
    params.push_back(name);
    Rows rows;
    if (!db.query_params("SELECT COUNT(*) FROM sys.tables WHERE name = ?", params, rows, error))
    {
        return false;
    }
    exists = std::stoi(rows[0][0]) > 0;
    return true;
}

bool count_rows(Db& db, const std::string& sql, int& value, std::string& error)
{
    Rows rows;
    if (!db.query(sql, rows, error))
    {
        return false;
    }
    value = rows.empty() ? 0 : std::stoi(rows[0][0]);
    return true;
}

bool safe_name(const std::string& name)
{
    if (name.empty() || name.size() > 64)
    {
        return false;
    }
    for (char ch : name)
    {
        bool ok = (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_';
        if (!ok)
        {
            return false;
        }
    }
    return true;
}

std::string find_schema(const Config& config)
{
    std::vector<std::string> candidates;
    candidates.push_back(config.path("sql\\schema.sql"));
    candidates.push_back(config.path("sql/schema.sql"));
    candidates.push_back("sql\\schema.sql");
    for (const auto& path : candidates)
    {
        std::ifstream file(path.c_str());
        if (file.good())
        {
            return path;
        }
    }
    return std::string();
}

std::string find_extra_schema(const Config& config)
{
    std::vector<std::string> candidates;
    candidates.push_back(config.path("sql\\schema_extra.sql"));
    candidates.push_back(config.path("sql/schema_extra.sql"));
    candidates.push_back("sql\\schema_extra.sql");
    for (const auto& path : candidates)
    {
        std::ifstream file(path.c_str());
        if (file.good())
        {
            return path;
        }
    }
    return std::string();
}
} // namespace

bool schema_present(Db& db)
{
    bool exists = false;
    std::string error;
    if (!table_exists(db, "app_user", exists, error))
    {
        return false;
    }
    return exists;
}

bool init_database(const Config& config, std::string& message)
{
    message.clear();
    if (!safe_name(config.database))
    {
        message = "Недопустимое имя базы данных в config.ini.";
        return false;
    }

    std::string error;
    {
        Db master;
        if (!master.connect(config.connection_string("master"), error))
        {
            message = "Нет доступа к серверу SQL Server: " + error;
            return false;
        }
        std::string create = "IF DB_ID(N'" + config.database + "') IS NULL CREATE DATABASE [" + config.database + "]";
        if (!master.exec(create, error))
        {
            message = "Не удалось создать базу данных: " + error;
            return false;
        }
        master.disconnect();
        message += "База данных " + config.database + " проверена.\n";
    }

    Db db;
    if (!db.connect(config.connection_string(config.database), error))
    {
        message = "Не удалось подключиться к базе данных: " + error;
        return false;
    }

    if (!schema_present(db))
    {
        std::string script = find_schema(config);
        if (script.empty())
        {
            message = "Не найден файл sql\\schema.sql рядом с приложением.";
            return false;
        }
        if (!run_script(db, script, error))
        {
            message = "Ошибка создания структуры БД: " + error;
            return false;
        }
        message += "Структура БД и справочники созданы.\n";
    }
    else
    {
        message += "Структура БД уже существует.\n";
    }

    std::string extra = find_extra_schema(config);
    if (!extra.empty() && !run_script(db, extra, error))
    {
        message = "Ошибка обновления структуры БД: " + error;
        return false;
    }

    int users = 0;
    if (!count_rows(db, "SELECT COUNT(*) FROM app_user", users, error))
    {
        message = "Не удалось прочитать пользователей: " + error;
        return false;
    }
    if (users == 0)
    {
        if (!seed_demo_users(db, error))
        {
            message = "Ошибка добавления пользователей: " + error;
            return false;
        }
        message += "Добавлены демонстрационные пользователи.\n";
    }
    if (!seed_demo_orders(db, error))
    {
        message = "Ошибка добавления заказов: " + error;
        return false;
    }
    message += "Готово.";
    return true;
}
