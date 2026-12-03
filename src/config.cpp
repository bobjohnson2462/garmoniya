// Назначение: чтение config.ini и журнал приложения.
// Автор: студент, 30.11.2026.

#include "app.h"

#include <windows.h>
#include <cstdlib>
#include <ctime>
#include <fstream>




#include <windows.h>

#include <cstdlib>
#include <fstream>

namespace
{
std::string exe_directory()
{
    wchar_t buffer[MAX_PATH] = {0};
    GetModuleFileNameW(nullptr, buffer, MAX_PATH);
    std::wstring full(buffer);
    size_t slash = full.find_last_of(L"\\/");
    if (slash == std::wstring::npos)
    {
        return ".";
    }
    return to_utf8(full.substr(0, slash));
}

bool file_exists(const std::string& path)
{
    std::ifstream file(path.c_str());
    return file.good();
}
} // namespace

bool Config::load(const std::string& file_name)
{
    std::string full = file_name;
    char buffer[MAX_PATH] = {0};
    GetCurrentDirectoryA(MAX_PATH, buffer);
    base_dir = buffer;
    if (!file_exists(full))
    {
        std::string near_exe = exe_directory() + "\\" + file_name;
        if (file_exists(near_exe))
        {
            full = near_exe;
            base_dir = exe_directory();
        }
        else
        {
            save(file_name);
            return true;
        }
    }

    std::ifstream file(full.c_str());
    if (!file.good())
    {
        return false;
    }

    std::string line;
    while (std::getline(file, line))
    {
        line = trim(line);
        if (line.empty() || line[0] == '#' || line[0] == ';' || line[0] == '[')
        {
            continue;
        }
        size_t pos = line.find('=');
        if (pos == std::string::npos)
        {
            continue;
        }
        std::string key = lower_ascii(trim(line.substr(0, pos)));
        std::string value = trim(line.substr(pos + 1));
        if (key == "driver")
        {
            driver = value;
        }
        else if (key == "server")
        {
            server = value;
        }
        else if (key == "database")
        {
            database = value;
        }
        else if (key == "trusted")
        {
            trusted = iequals(value, "yes") || value == "1" || iequals(value, "true");
        }
        else if (key == "user")
        {
            user = value;
        }
        else if (key == "password")
        {
            password = value;
        }
        else if (key == "export")
        {
            export_dir = value;
        }
        else if (key == "images")
        {
            image_dir = value;
        }
        else if (key == "logs")
        {
            log_dir = value;
        }
        else if (key == "backup")
        {
            backup_dir = value;
        }
        else if (key == "import")
        {
            import_dir = value;
        }
        else if (key == "temp")
        {
            temp_dir = value;
        }
        else if (key == "undo_depth")
        {
            undo_depth = std::atoi(value.c_str());
        }
        else if (key == "min_free_gb")
        {
            min_free_gb = std::atoi(value.c_str());
        }
        else if (key == "log_max_bytes")
        {
            log_max_bytes = std::atoll(value.c_str());
        }
        else if (key == "log_keep")
        {
            log_keep = std::atoi(value.c_str());
        }
        else if (key == "backup_keep")
        {
            backup_keep = std::atoi(value.c_str());
        }
        else if (key == "backup_interval_min")
        {
            backup_interval_min = std::atoi(value.c_str());
        }
        else if (key == "tone_info_hz")
        {
            tone_info_hz = std::atoi(value.c_str());
        }
        else if (key == "tone_warn_hz")
        {
            tone_warn_hz = std::atoi(value.c_str());
        }
        else if (key == "tone_error_hz")
        {
            tone_error_hz = std::atoi(value.c_str());
        }
        else if (key == "tone_duration_ms")
        {
            tone_duration_ms = std::atoi(value.c_str());
        }
        else if (key == "tone_volume")
        {
            tone_volume = std::atoi(value.c_str());
        }
        else if (key == "import_timeout_sec")
        {
            import_timeout_sec = std::atoi(value.c_str());
        }
    }
    return true;
}

bool Config::save(const std::string& file_name) const
{
    std::ofstream file(file_name.c_str());
    if (!file.good())
    {
        return false;
    }
    file << "# Конфигурация ИС «Магазин музыкальных инструментов».\n\n";
    file << "[db]\n";
    file << "driver=" << driver << "\n";
    file << "server=" << server << "\n";
    file << "database=" << database << "\n";
    file << "trusted=" << (trusted ? "yes" : "no") << "\n";
    file << "user=" << user << "\n";
    file << "password=" << password << "\n\n";
    file << "[paths]\n";
    file << "export=" << export_dir << "\n";
    file << "images=" << image_dir << "\n";
    file << "logs=" << log_dir << "\n";
    file << "backup=" << backup_dir << "\n";
    file << "import=" << import_dir << "\n";
    file << "temp=" << temp_dir << "\n\n";
    file << "[app]\n";
    file << "undo_depth=" << undo_depth << "\n";
    file << "min_free_gb=" << min_free_gb << "\n";
    file << "log_max_bytes=" << log_max_bytes << "\n";
    file << "log_keep=" << log_keep << "\n";
    file << "backup_keep=" << backup_keep << "\n";
    file << "backup_interval_min=" << backup_interval_min << "\n";
    file << "import_timeout_sec=" << import_timeout_sec << "\n\n";
    file << "[sound]\n";
    file << "tone_info_hz=" << tone_info_hz << "\n";
    file << "tone_warn_hz=" << tone_warn_hz << "\n";
    file << "tone_error_hz=" << tone_error_hz << "\n";
    file << "tone_duration_ms=" << tone_duration_ms << "\n";
    file << "tone_volume=" << tone_volume << "\n";
    return true;
}

std::string Config::connection_string(const std::string& db_name) const
{
    std::string result = "Driver={" + driver + "};Server=" + server + ";Database=" + db_name + ";";
    if (trusted)
    {
        result += "Trusted_Connection=yes;";
    }
    else
    {
        result += "UID=" + user + ";PWD=" + password + ";";
    }
    result += "TrustServerCertificate=yes;";
    return result;
}

std::string Config::path(const std::string& relative) const
{
    if (relative.size() > 1 && relative[1] == ':')
    {
        return relative;
    }
    return base_dir + "\\" + relative;
}




