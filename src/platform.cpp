// Назначение: обёртка над системным модулем C: преобразование строк и ошибок.
// Автор: студент, 30.11.2026.

#include "platform.h"

#include "sys_api.h"
#include "text.h"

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
