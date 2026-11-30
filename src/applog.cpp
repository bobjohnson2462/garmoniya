// Назначение: запись журнала приложения с ротацией файла (СМ-16).
// Автор: студент, 30.11.2026.

#include "applog.h"

#include "dates.h"
#include "platform.h"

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
