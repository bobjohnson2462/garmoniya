// Назначение: резервные копии БД и изображений, хранение 7 последних (СМ-15).
// Автор: студент, 30.11.2026.

#pragma once

#include "config.h"
#include "db.h"

#include <string>
#include <vector>

struct BackupInfo
{
    std::string name;
    std::string path;
    long long size_bytes = 0;
    bool db_ok = false;
    bool images_ok = false;
};

bool create_backup(Db& db, const Config& config, BackupInfo& info, std::string& error);
std::vector<BackupInfo> list_backups(const Config& config);
bool cleanup_backups(const Config& config, int keep, std::string& error);
