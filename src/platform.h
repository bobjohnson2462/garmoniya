// Назначение: удобная обёртка над системным модулем C для основного приложения.
// Автор: студент, 30.11.2026.

#pragma once

#include <string>
#include <vector>

struct SysInfo
{
    std::string computer;
    std::string os;
    std::string cpu;
    int cores = 0;
};

struct DiskInfo
{
    std::string name;
    std::string fs;
    long long total_bytes = 0;
    long long free_bytes = 0;
};

struct PrinterEntry
{
    std::string name;
    bool is_default = false;
};

struct FileEntry
{
    std::string full_path;
    std::string name;
    std::string modified;
    long long size = 0;
    unsigned long attributes = 0;
    bool is_dir = false;
};

struct ProcessEntry
{
    unsigned long pid = 0;
    std::string name;
    unsigned long long memory_bytes = 0;
    unsigned long long cpu_ms = 0;
};

SysInfo platform_system_info();
std::vector<DiskInfo> platform_disks();
std::vector<PrinterEntry> platform_printers();

bool platform_print(const std::string& printer, const std::string& document, const std::vector<std::string>& lines,
                    std::string& error);
bool platform_print_pdf(const std::string& document, const std::string& path,
                        const std::vector<std::string>& lines, std::string& error);
bool platform_audio_available();
void platform_play_tone(int frequency_hz, int duration_ms, int volume_percent);

std::vector<FileEntry> platform_scan(const std::string& root);
bool platform_set_readonly(const std::string& path, bool readonly);
bool platform_delete_file(const std::string& path);
bool platform_delete_tree(const std::string& path);
bool platform_copy_file(const std::string& from, const std::string& to);
bool platform_make_dir(const std::string& path);
bool platform_path_exists(const std::string& path);
long long platform_free_bytes(const std::string& path);
long long platform_file_size(const std::string& path);
void platform_rotate_log(const std::string& path, long long max_bytes, int keep);

bool platform_single_instance();
void platform_bring_to_front(const std::string& title);

std::vector<ProcessEntry> platform_process_list();
bool platform_process_info(unsigned long pid, std::string& name, unsigned long long& memory_bytes,
                           unsigned long long& cpu_ms, bool& alive);
bool platform_terminate(unsigned long pid);
