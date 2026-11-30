// Назначение: вспомогательные функции экранов файлов и копий (размеры, маски, пути).
// Автор: студент, 30.11.2026.

#include "fs_helpers.h"

#include "system_checks.h"
#include "text.h"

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
