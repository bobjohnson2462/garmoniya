// Назначение: даты в форматах интерфейса и БД.
// Автор: студент, 30.11.2026.

#include "dates.h"

#include "text.h"

#include <cstdio>
#include <ctime>
#include <vector>

namespace
{
bool is_leap_year(int year)
{
    return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
}

int days_in_month(int year, int month)
{
    static const int days[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month == 2 && is_leap_year(year))
    {
        return 29;
    }
    return days[month - 1];
}

bool to_int(const std::string& text, int& value)
{
    if (text.empty() || text.size() > 4)
    {
        return false;
    }
    int result = 0;
    for (char ch : text)
    {
        if (ch < '0' || ch > '9')
        {
            return false;
        }
        result = result * 10 + (ch - '0');
    }
    value = result;
    return true;
}

std::string from_parts(int year, int month, int day)
{
    char buffer[16] = {0};
    std::snprintf(buffer, sizeof(buffer), "%04d-%02d-%02d", year, month, day);
    return buffer;
}
} // namespace

bool parse_date_ddmmyyyy(const std::string& text, std::string& iso_date)
{
    std::string cleaned = trim(text);
    for (char& ch : cleaned)
    {
        if (ch == '/' || ch == '-')
        {
            ch = '.';
        }
    }
    std::vector<std::string> parts;
    std::string current;
    for (char ch : cleaned)
    {
        if (ch == '.')
        {
            parts.push_back(current);
            current.clear();
            continue;
        }
        current += ch;
    }
    parts.push_back(current);
    if (parts.size() != 3)
    {
        return false;
    }

    int first = 0;
    int second = 0;
    int third = 0;
    if (!to_int(parts[0], first) || !to_int(parts[1], second) || !to_int(parts[2], third))
    {
        return false;
    }

    int year = first;
    int month = second;
    int day = third;
    if (parts[0].size() <= 2)
    {
        year = third;
        month = second;
        day = first;
    }
    if (year < 1900 || year > 2200 || month < 1 || month > 12)
    {
        return false;
    }
    if (day < 1 || day > days_in_month(year, month))
    {
        return false;
    }
    iso_date = from_parts(year, month, day);
    return true;
}

std::string iso_to_display(const std::string& iso_date)
{
    if (iso_date.size() != 10 || iso_date[4] != '-' || iso_date[7] != '-')
    {
        return "—";
    }
    for (size_t index = 0; index < iso_date.size(); ++index)
    {
        if (index == 4 || index == 7)
        {
            continue;
        }
        if (iso_date[index] < '0' || iso_date[index] > '9')
        {
            return "—";
        }
    }
    return iso_date.substr(8, 2) + "." + iso_date.substr(5, 2) + "." + iso_date.substr(0, 4);
}

std::string today_iso()
{
    std::time_t now = std::time(nullptr);
    std::tm local = {};
    localtime_s(&local, &now);
    return from_parts(local.tm_year + 1900, local.tm_mon + 1, local.tm_mday);
}

std::string timestamp_for_file()
{
    std::time_t now = std::time(nullptr);
    std::tm local = {};
    localtime_s(&local, &now);
    char buffer[32] = {0};
    std::strftime(buffer, sizeof(buffer), "%Y-%m-%d_%H-%M-%S", &local);
    return buffer;
}
