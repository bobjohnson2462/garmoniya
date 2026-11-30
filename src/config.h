// Назначение: чтение и запись config.ini, сборка строки подключения.
// Автор: студент, 30.11.2026.

#pragma once

#include <string>

struct Config
{
    std::string driver = "ODBC Driver 17 for SQL Server";
    std::string server = "localhost";
    std::string database = "Garmoniya";
    bool trusted = true;
    std::string user;
    std::string password;
    std::string base_dir;
    std::string export_dir = "export";
    std::string image_dir = "images";
    std::string log_dir = "logs";
    std::string backup_dir = "backup";
    std::string import_dir = "import";
    std::string temp_dir = "temp";
    int undo_depth = 6;

    int min_free_gb = 5;
    long long log_max_bytes = 5 * 1024 * 1024;
    int log_keep = 3;
    int backup_keep = 7;
    int backup_interval_min = 0;
    int tone_info_hz = 880;
    int tone_warn_hz = 523;
    int tone_error_hz = 440;
    int tone_duration_ms = 500;
    int tone_volume = 70;
    int import_timeout_sec = 120;

    bool load(const std::string& file_name);
    bool save(const std::string& file_name) const;
    std::string connection_string(const std::string& db_name) const;
    std::string path(const std::string& relative) const;
};
