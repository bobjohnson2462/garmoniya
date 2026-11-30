// Назначение: рабочие каталоги, опрос компьютера и контроль свободного места (СМ-01, СМ-02, СМ-12).
// Автор: студент, 30.11.2026.

#pragma once

#include "config.h"
#include "db.h"
#include "platform.h"

#include <string>
#include <vector>

struct SystemStatus
{
    SysInfo info;
    std::vector<DiskInfo> disks;
    std::vector<PrinterEntry> printers;
    bool low_space = false;
    long long app_free_bytes = 0;
};

bool ensure_working_dirs(const Config& config, std::string& error);
bool collect_system(Db& db, const Config& config, SystemStatus& status, std::string& error);
bool space_allows(const Config& config, std::string& reason);
std::string format_gb(long long bytes);
