// Назначение: рабочие каталоги, опрос компьютера и контроль свободного места.
// Автор: студент, 30.11.2026.

#include "system_checks.h"

#include "applog.h"

#include <cstdio>

namespace
{
bool insert_row(Db& db, const std::string& sql, const Params& params, std::string& error)
{
    return db.exec_params(sql, params, error);
}
} // namespace

std::string format_gb(long long bytes)
{
    char buffer[64] = {0};
    std::snprintf(buffer, sizeof(buffer), "%.1f ГБ", static_cast<double>(bytes) / (1024.0 * 1024.0 * 1024.0));
    return buffer;
}

bool ensure_working_dirs(const Config& config, std::string& error)
{
    const std::string* dirs[] = {&config.image_dir, &config.import_dir, &config.export_dir,
                                 &config.backup_dir, &config.log_dir, &config.temp_dir};
    for (const std::string* dir : dirs)
    {
        if (!platform_make_dir(config.path(*dir)))
        {
            error = "Не удалось создать каталог " + *dir;
            return false;
        }
    }
    return true;
}

bool collect_system(Db& db, const Config& config, SystemStatus& status, std::string& error)
{
    status.info = platform_system_info();
    status.disks = platform_disks();
    status.printers = platform_printers();
    status.app_free_bytes = platform_free_bytes(config.base_dir);

    long long min_bytes = static_cast<long long>(config.min_free_gb) * 1024LL * 1024LL * 1024LL;
    status.low_space = status.app_free_bytes >= 0 && status.app_free_bytes < min_bytes;

    Params info;
    info.push_back(status.info.computer);
    info.push_back(status.info.os);
    info.push_back(status.info.cpu);
    info.push_back(std::to_string(status.info.cores));
    Rows created;
    if (!db.query_params("INSERT INTO system_info (computer_name, os_version, cpu_model, cpu_cores) "
                         "OUTPUT INSERTED.id_system_info VALUES (?, ?, ?, ?)",
                         info, created, error))
    {
        return false;
    }
    std::string id = created.empty() ? std::string("0") : created[0][0];

    for (const auto& disk : status.disks)
    {
        Params row;
        row.push_back(id);
        row.push_back(disk.name);
        row.push_back(disk.fs);
        char total[32] = {0};
        char free_value[32] = {0};
        std::snprintf(total, sizeof(total), "%.2f", static_cast<double>(disk.total_bytes) / (1024.0 * 1024.0 * 1024.0));
        std::snprintf(free_value, sizeof(free_value), "%.2f",
                      static_cast<double>(disk.free_bytes) / (1024.0 * 1024.0 * 1024.0));
        row.push_back(total);
        row.push_back(free_value);
        if (!insert_row(db, "INSERT INTO disk_info (id_system_info, disk_name, file_system, total_gb, free_gb) "
                            "VALUES (?, ?, ?, ?, ?)",
                        row, error))
        {
            return false;
        }
    }

    for (const auto& printer : status.printers)
    {
        Params row;
        row.push_back(id);
        row.push_back(printer.name);
        row.push_back(printer.is_default ? "1" : "0");
        if (!insert_row(db, "INSERT INTO printer_info (id_system_info, name, is_default) VALUES (?, ?, ?)", row,
                        error))
        {
            return false;
        }
    }

    log_write("Компьютер: " + status.info.computer + "; ОС: " + status.info.os);
    log_write("Процессор: " + status.info.cpu + "; логических ядер: " + std::to_string(status.info.cores));
    for (const auto& disk : status.disks)
    {
        log_write("Диск " + disk.name + " (" + disk.fs + "): всего " + format_gb(disk.total_bytes) + ", свободно " +
                  format_gb(disk.free_bytes));
    }
    for (const auto& printer : status.printers)
    {
        log_write(std::string("Принтер: ") + printer.name + (printer.is_default ? " (по умолчанию)" : ""));
    }
    if (status.low_space)
    {
        log_write("ВНИМАНИЕ: на диске приложения меньше " + std::to_string(config.min_free_gb) + " ГБ свободного места.");
    }
    return true;
}

bool space_allows(const Config& config, std::string& reason)
{
    long long free_bytes = platform_free_bytes(config.base_dir);
    long long min_bytes = static_cast<long long>(config.min_free_gb) * 1024LL * 1024LL * 1024LL;
    if (free_bytes >= 0 && free_bytes < min_bytes)
    {
        reason = "На диске приложения свободно " + format_gb(free_bytes) + ", требуется не менее " +
                 std::to_string(config.min_free_gb) + " ГБ. Операция заблокирована.";
        return false;
    }
    return true;
}
