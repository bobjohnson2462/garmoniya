// Назначение: системный модуль, рабочие каталоги и оповещения.
// Автор: студент, 30.11.2026.

#include "app.h"
#include "sys_api.h"

#include <windows.h>
#include <algorithm>
#include <cstdio>
#include <ctime>
#include <fstream>

namespace
{
std::string g_log_path;
long long g_max_bytes = 5 * 1024 * 1024;
int g_keep = 3;

std::string now_text()
{
    std::time_t now = std::time(nullptr);
    std::tm local = {};
    localtime_s(&local, &now);
    char buffer[32] = {0};
    std::strftime(buffer, sizeof(buffer), "%d.%m.%Y %H:%M:%S", &local);
    return buffer;
}
} // namespace

void log_init(const Config& config)
{
    std::string directory = config.path(config.log_dir);
    platform_make_dir(directory);
    g_log_path = directory + "\\garmoniya.log";
    g_max_bytes = config.log_max_bytes;
    g_keep = config.log_keep;
    log_write("=== Запуск приложения ===");
}

void log_write(const std::string& message)
{
    if (g_log_path.empty())
    {
        return;
    }
    platform_rotate_log(g_log_path, g_max_bytes, g_keep);
    std::ofstream file(g_log_path.c_str(), std::ios::app | std::ios::binary);
    if (!file.good())
    {
        return;
    }
    file << now_text() << "  " << message << "\n";
}

std::string log_file_path()
{
    return g_log_path;
}




#include <algorithm>

namespace
{
struct ScanContext
{
    std::vector<FileEntry> entries;
};

int scan_callback(const wchar_t* full, const wchar_t* name, int is_dir, long long size, unsigned long attributes,
                  const wchar_t* modified, void* user)
{
    ScanContext* context = static_cast<ScanContext*>(user);
    FileEntry entry;
    entry.full_path = to_utf8(full);
    entry.name = to_utf8(name);
    entry.is_dir = is_dir != 0;
    entry.size = size;
    entry.attributes = attributes;
    entry.modified = to_utf8(modified);
    context->entries.push_back(entry);
    return 0;
}

std::vector<const wchar_t*> wide_lines(const std::vector<std::wstring>& storage)
{
    std::vector<const wchar_t*> pointers;
    pointers.reserve(storage.size());
    for (const auto& line : storage)
    {
        pointers.push_back(line.c_str());
    }
    return pointers;
}

std::string print_error_text(int code)
{
    if (code == 2)
    {
        return "Принтер не найден или недоступен.";
    }
    if (code == 3)
    {
        return "Не удалось начать печать документа.";
    }
    if (code == 4)
    {
        return "Ошибка при выводе страницы.";
    }
    if (code == 5)
    {
        return "Печать отменена или страница не завершена.";
    }
    if (code == 6)
    {
        return "Документ не отправлен на печать.";
    }
    return "Неизвестная ошибка печати.";
}
} // namespace

SysInfo platform_system_info()
{
    SysInfo info;
    wchar_t computer[256] = {0};
    wchar_t os[256] = {0};
    wchar_t cpu[256] = {0};
    int cores = 0;
    sys_collect_system(computer, 256, os, 256, cpu, 256, &cores);
    info.computer = to_utf8(computer);
    info.os = to_utf8(os);
    info.cpu = to_utf8(cpu);
    info.cores = cores;
    return info;
}

std::vector<DiskInfo> platform_disks()
{
    std::vector<DiskInfo> result;
    SysDisk disks[26];
    int count = sys_enum_disks(disks, 26);
    for (int index = 0; index < count; ++index)
    {
        DiskInfo info;
        info.name = to_utf8(disks[index].name);
        info.fs = to_utf8(disks[index].fs);
        info.total_bytes = disks[index].total_bytes;
        info.free_bytes = disks[index].free_bytes;
        result.push_back(info);
    }
    return result;
}

std::vector<PrinterEntry> platform_printers()
{
    std::vector<PrinterEntry> result;
    SysPrinter printers[64];
    int count = sys_enum_printers(printers, 64);
    for (int index = 0; index < count; ++index)
    {
        PrinterEntry entry;
        entry.name = to_utf8(printers[index].name);
        entry.is_default = printers[index].is_default != 0;
        result.push_back(entry);
    }
    return result;
}

bool platform_print(const std::string& printer, const std::string& document, const std::vector<std::string>& lines,
                    std::string& error)
{
    std::vector<std::wstring> storage;
    for (const auto& line : lines)
    {
        storage.push_back(to_wide(line));
    }
    std::vector<const wchar_t*> pointers = wide_lines(storage);
    int code = sys_print_lines(to_wide(printer).c_str(), to_wide(document).c_str(), pointers.data(),
                               static_cast<int>(pointers.size()));
    if (code != 0)
    {
        error = print_error_text(code);
        return false;
    }
    return true;
}

bool platform_print_pdf(const std::string& document, const std::string& path,
                        const std::vector<std::string>& lines, std::string& error)
{
    std::vector<std::wstring> storage;
    for (const auto& line : lines)
    {
        storage.push_back(to_wide(line));
    }
    std::vector<const wchar_t*> pointers = wide_lines(storage);
    int code = sys_print_pdf(to_wide(document).c_str(), to_wide(path).c_str(), pointers.data(),
                             static_cast<int>(pointers.size()));
    if (code != 0)
    {
        error = print_error_text(code);
        return false;
    }
    return true;
}

bool platform_audio_available()
{
    return sys_audio_available() != 0;
}

void platform_play_tone(int frequency_hz, int duration_ms, int volume_percent)
{
    sys_play_tone(frequency_hz, duration_ms, volume_percent);
}

std::vector<FileEntry> platform_scan(const std::string& root)
{
    ScanContext context;
    sys_scan_dir(to_wide(root).c_str(), scan_callback, &context);
    std::sort(context.entries.begin(), context.entries.end(),
              [](const FileEntry& left, const FileEntry& right) { return left.full_path < right.full_path; });
    return context.entries;
}

bool platform_set_readonly(const std::string& path, bool readonly)
{
    return sys_set_readonly(to_wide(path).c_str(), readonly ? 1 : 0) == 0;
}

bool platform_delete_file(const std::string& path)
{
    return sys_delete_file(to_wide(path).c_str()) == 0;
}

bool platform_delete_tree(const std::string& path)
{
    return sys_delete_tree(to_wide(path).c_str()) == 0;
}

bool platform_copy_file(const std::string& from, const std::string& to)
{
    return sys_copy_file(to_wide(from).c_str(), to_wide(to).c_str()) == 0;
}

bool platform_make_dir(const std::string& path)
{
    return sys_make_dir(to_wide(path).c_str()) == 0;
}

bool platform_path_exists(const std::string& path)
{
    return sys_path_exists(to_wide(path).c_str()) != 0;
}

long long platform_free_bytes(const std::string& path)
{
    return sys_free_bytes(to_wide(path).c_str());
}

long long platform_file_size(const std::string& path)
{
    return static_cast<long long>(sys_file_size(to_wide(path).c_str()));
}

void platform_rotate_log(const std::string& path, long long max_bytes, int keep)
{
    sys_rotate_log(to_wide(path).c_str(), max_bytes, keep);
}

bool platform_single_instance()
{
    return sys_single_instance(L"Local\\GarmoniyaSingleInstance") != 0;
}

void platform_bring_to_front(const std::string& title)
{
    sys_bring_to_front(to_wide(title).c_str());
}

std::vector<ProcessEntry> platform_process_list()
{
    std::vector<ProcessEntry> result;
    SysProcess processes[512];
    int count = sys_process_list(processes, 512);
    for (int index = 0; index < count; ++index)
    {
        ProcessEntry entry;
        entry.pid = processes[index].pid;
        entry.name = to_utf8(processes[index].name);
        entry.memory_bytes = processes[index].memory_bytes;
        entry.cpu_ms = processes[index].cpu_ms;
        result.push_back(entry);
    }
    return result;
}

bool platform_process_info(unsigned long pid, std::string& name, unsigned long long& memory_bytes,
                           unsigned long long& cpu_ms, bool& alive)
{
    wchar_t wide_name[260] = {0};
    int is_alive = 0;
    int code = sys_process_info(pid, wide_name, 260, &memory_bytes, &cpu_ms, &is_alive);
    name = to_utf8(wide_name);
    alive = is_alive != 0;
    return code == 0;
}

bool platform_terminate(unsigned long pid)
{
    return sys_terminate_process(pid) == 0;
}




#include <windows.h>

std::string format_size(long long bytes)
{
    if (bytes >= 1024LL * 1024 * 1024)
    {
        return format_gb(bytes);
    }
    if (bytes >= 1024 * 1024)
    {
        return std::to_string(bytes / (1024 * 1024)) + " МБ";
    }
    if (bytes >= 1024)
    {
        return std::to_string(bytes / 1024) + " КБ";
    }
    return std::to_string(bytes) + " Б";
}

std::string attributes_text(unsigned long attributes)
{
    std::string result;
    result += (attributes & FILE_ATTRIBUTE_READONLY) ? "R" : "-";
    result += (attributes & FILE_ATTRIBUTE_HIDDEN) ? "H" : "-";
    result += (attributes & FILE_ATTRIBUTE_SYSTEM) ? "S" : "-";
    return result;
}

bool wildcard_match(const std::string& text, const std::string& mask)
{
    std::string value = lower_ascii(text);
    std::string pattern = lower_ascii(mask);
    size_t value_index = 0;
    size_t pattern_index = 0;
    size_t star_index = std::string::npos;
    size_t retry_index = 0;
    while (value_index < value.size())
    {
        if (pattern_index < pattern.size() &&
            (pattern[pattern_index] == '?' || pattern[pattern_index] == value[value_index]))
        {
            ++value_index;
            ++pattern_index;
        }
        else if (pattern_index < pattern.size() && pattern[pattern_index] == '*')
        {
            star_index = pattern_index;
            retry_index = value_index;
            ++pattern_index;
        }
        else if (star_index != std::string::npos)
        {
            pattern_index = star_index + 1;
            ++retry_index;
            value_index = retry_index;
        }
        else
        {
            return false;
        }
    }
    while (pattern_index < pattern.size() && pattern[pattern_index] == '*')
    {
        ++pattern_index;
    }
    return pattern_index == pattern.size();
}

std::vector<std::string> working_dirs(const Config& config)
{
    return {config.image_dir, config.import_dir, config.export_dir,
            config.backup_dir, config.log_dir, config.temp_dir};
}

std::string relative_to_base(const std::string& base, const std::string& full)
{
    if (full.size() > base.size() && iequals(full.substr(0, base.size()), base))
    {
        std::string rest = full.substr(base.size());
        while (!rest.empty() && (rest[0] == '\\' || rest[0] == '/'))
        {
            rest.erase(0, 1);
        }
        return rest;
    }
    return full;
}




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




namespace
{
bool write_device_event(Db& db, const std::string& event_name, int tone_hz, int duration_ms,
                        int volume_percent, const std::string& message, std::string& error)
{
    Params params;
    params.push_back(event_name);
    params.push_back(tone_hz > 0 ? Param(std::to_string(tone_hz)) : Param());
    params.push_back(duration_ms > 0 ? Param(std::to_string(duration_ms)) : Param());
    params.push_back(Param(std::to_string(volume_percent)));
    params.push_back(message.empty() ? Param() : Param(message));
    return db.exec_params(
        "INSERT INTO device_event (event_time, device_name, event_name, tone_hz, duration_ms, "
        "volume_percent, message, source) "
        "VALUES (SYSDATETIME(), N'аудиоустройство вывода', ?, ?, ?, ?, ?, N'приложение')",
        params, error);
}
} // namespace

std::string signal_title(Signal signal)
{
    if (signal == Signal::Warning)
    {
        return "предупреждение";
    }
    if (signal == Signal::Error)
    {
        return "ошибка";
    }
    return "информация";
}

int signal_frequency(const Config& config, Signal signal)
{
    if (signal == Signal::Warning)
    {
        return config.tone_warn_hz;
    }
    if (signal == Signal::Error)
    {
        return config.tone_error_hz;
    }
    return config.tone_info_hz;
}

void notify_event(Db& db, const Config& config, int user_id, Signal signal,
                  const std::string& event_name, const std::string& message)
{
    bool has_audio = platform_audio_available();
    int frequency = signal_frequency(config, signal);
    int duration = config.tone_duration_ms;
    int volume = config.tone_volume;

    std::string full_message = message;
    if (!has_audio)
    {
        full_message += " (устройство вывода звука не найдено, показано визуально)";
    }
    else
    {
        platform_play_tone(frequency, duration, volume);
    }

    // СМ-08: визуальное дублирование выполняется всегда, при отсутствии звука — обязательно.
    if (signal == Signal::Error)
    {
        print_error(full_message);
    }
    else if (signal == Signal::Warning)
    {
        print_warn(full_message);
    }
    else
    {
        print_info(full_message);
    }

    std::string error;
    if (!write_device_event(db, event_name, has_audio ? frequency : 0, has_audio ? duration : 0, volume,
                            full_message, error))
    {
        log_write("Не удалось записать событие устройства: " + error);
    }

    log_write("Сигнал (" + signal_title(signal) + "): " + event_name + " — " + message);

    if (user_id > 0)
    {
        journal_add(db, user_id, "Уведомление", "Устройство", event_name, message);
    }
}

void notify_volume_change(Db& db, const Config&, int user_id, int old_volume, int new_volume)
{
    std::string message = "Громкость изменена с " + std::to_string(old_volume) + "% на " +
                          std::to_string(new_volume) + "%";
    std::string error;
    if (!write_device_event(db, "Изменение громкости", 0, 0, new_volume, message, error))
    {
        log_write("Не удалось записать изменение громкости: " + error);
    }
    log_write(message);
    if (user_id > 0)
    {
        journal_add(db, user_id, "Изменение громкости", "Устройство", "аудиоустройство вывода", message);
    }
}
