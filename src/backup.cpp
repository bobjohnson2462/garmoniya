// Назначение: резервное копирование БД и изображений с ограничением числа копий.
// Автор: студент, 30.11.2026.

#include "backup.h"

#include "applog.h"
#include "dates.h"
#include "platform.h"
#include "system_checks.h"
#include "text.h"

#include <windows.h>

#include <algorithm>
#include <mutex>
#include <vector>

namespace
{
std::mutex g_backup_mutex;

std::string escape_sql(const std::string& text)
{
    std::string result;
    for (char ch : text)
    {
        result += ch;
        if (ch == '\'')
        {
            result += '\'';
        }
    }
    return result;
}

void clear_readonly_recursive(const std::string& root)
{
    for (const auto& entry : platform_scan(root))
    {
        platform_set_readonly(entry.full_path, false);
    }
}

bool run_icacls(const std::string& directory, const std::string& account)
{
    std::wstring command = L"icacls \"" + to_wide(directory) + L"\" /grant \"" + to_wide(account) +
                           L":(OI)(CI)F\"";
    std::vector<wchar_t> buffer(command.begin(), command.end());
    buffer.push_back(L'\0');

    STARTUPINFOW startup = {};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESHOWWINDOW;
    startup.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION process = {};
    if (!CreateProcessW(NULL, buffer.data(), NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &startup,
                        &process))
    {
        return false;
    }
    WaitForSingleObject(process.hProcess, 10000);
    DWORD code = 1;
    GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return code == 0;
}

// Служба SQL Server работает под отдельной учётной записью и должна иметь право
// записи в каталог резервных копий (иначе BACKUP DATABASE завершается с ошибкой 5).
void grant_service_rights(Db& db, const std::string& directory)
{
    std::vector<std::string> accounts;
    Rows rows;
    std::string query_error;
    if (db.query("SELECT service_account FROM sys.dm_server_services WHERE servicename LIKE N'SQL Server (%'",
                 rows, query_error))
    {
        for (const auto& row : rows)
        {
            accounts.push_back(row[0]);
        }
    }
    if (accounts.empty())
    {
        accounts.push_back("NT SERVICE\\MSSQLSERVER");
        accounts.push_back("NT SERVICE\\MSSQL$SQLEXPRESS");
    }
    for (const auto& account : accounts)
    {
        if (run_icacls(directory, account))
        {
            log_write("Выданы права на резервное копирование учётной записи " + account);
        }
    }
}
} // namespace

bool create_backup(Db& db, const Config& config, BackupInfo& info, std::string& error)
{
    std::lock_guard<std::mutex> lock(g_backup_mutex);
    std::string reason;
    if (!space_allows(config, reason))
    {
        error = reason;
        return false;
    }
    info = BackupInfo();
    info.name = "backup_" + timestamp_for_file();
    std::string root = config.path(config.backup_dir);
    if (!platform_make_dir(root))
    {
        error = "Не удалось создать каталог резервных копий.";
        return false;
    }
    info.path = root + "\\" + info.name;
    if (!platform_make_dir(info.path))
    {
        error = "Не удалось создать каталог копии " + info.name;
        return false;
    }

    std::string database_file = info.path + "\\database.bak";
    std::string sql = "BACKUP DATABASE [" + config.database + "] TO DISK = N'" + escape_sql(database_file) +
                      "' WITH INIT, FORMAT, NAME = N'Резервная копия Гармония'";
    if (!db.exec(sql, error))
    {
        // Первый запуск на новом рабочем месте: у службы SQL Server может не быть прав
        // на каталог приложения. Пробуем выдать права и повторить один раз.
        grant_service_rights(db, info.path);
        std::string retry_error;
        if (!db.exec(sql, retry_error))
        {
            error = "Резервная копия БД не создана: " + retry_error +
                    ". Выдайте службе SQL Server права на каталог " + info.path +
                    " (см. sql\\grant_backup_rights.bat).";
            platform_delete_tree(info.path);
            return false;
        }
    }
    info.db_ok = true;
    platform_set_readonly(database_file, true);
    info.size_bytes += platform_file_size(database_file);

    std::string images_source = config.path(config.image_dir);
    std::string images_target = info.path + "\\images";
    platform_make_dir(images_target);
    info.images_ok = true;
    for (const auto& entry : platform_scan(images_source))
    {
        if (entry.is_dir)
        {
            continue;
        }
        std::string target = images_target + "\\" + entry.name;
        if (!platform_copy_file(entry.full_path, target))
        {
            info.images_ok = false;
            log_write("Не удалось скопировать изображение " + entry.name);
            continue;
        }
        platform_set_readonly(target, true);
        info.size_bytes += platform_file_size(target);
    }

    std::string cleanup_error;
    cleanup_backups(config, config.backup_keep, cleanup_error);
    log_write("Создана резервная копия " + info.name + " (" + format_gb(info.size_bytes) + ")");
    return true;
}

std::vector<BackupInfo> list_backups(const Config& config)
{
    std::vector<BackupInfo> backups;
    std::string root = config.path(config.backup_dir);
    for (const auto& entry : platform_scan(root))
    {
        if (!entry.is_dir)
        {
            continue;
        }
        if (entry.name.rfind("backup_", 0) != 0)
        {
            continue;
        }
        BackupInfo info;
        info.name = entry.name;
        info.path = entry.full_path;
        for (const auto& file : platform_scan(entry.full_path))
        {
            if (!file.is_dir)
            {
                info.size_bytes += file.size;
                if (file.name == "database.bak")
                {
                    info.db_ok = true;
                }
            }
        }
        backups.push_back(info);
    }
    std::sort(backups.begin(), backups.end(),
              [](const BackupInfo& left, const BackupInfo& right) { return left.name > right.name; });
    return backups;
}

bool cleanup_backups(const Config& config, int keep, std::string& error)
{
    if (keep < 1)
    {
        keep = 1;
    }
    std::vector<BackupInfo> backups = list_backups(config);
    for (size_t index = static_cast<size_t>(keep); index < backups.size(); ++index)
    {
        clear_readonly_recursive(backups[index].path);
        if (!platform_delete_tree(backups[index].path))
        {
            error = "Не удалось удалить устаревшую копию " + backups[index].name;
            return false;
        }
        log_write("Удалена устаревшая резервная копия " + backups[index].name);
    }
    return true;
}
