// Назначение: правила очистки персональных данных и разбор дат (ДН-04).
// Автор: студент, 30.11.2026.

#include "import_rules.h"

#include "text.h"

#include <cctype>
#include <cmath>
#include <cstdlib>

namespace
{
const int kDaysInMonth[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

bool is_leap(int year)
{
    return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
}

int days_in_month(int year, int month)
{
    if (month == 2 && is_leap(year))
    {
        return 29;
    }
    return kDaysInMonth[month - 1];
}

bool all_digits(const std::string& text)
{
    if (text.empty())
    {
        return false;
    }
    for (char ch : text)
    {
        if (ch < '0' || ch > '9')
        {
            return false;
        }
    }
    return true;
}

// Дни от 1970-01-01 к гражданской дате (алгоритм Говарда Хиннанта).
void civil_from_days(long long z, int& year, int& month, int& day)
{
    z += 719468;
    long long era = (z >= 0 ? z : z - 146096) / 146097;
    unsigned doe = static_cast<unsigned>(z - era * 146097);
    unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    long long y = static_cast<long long>(yoe) + era * 400;
    unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    unsigned mp = (5 * doy + 2) / 153;
    unsigned d = doy - (153 * mp + 2) / 5 + 1;
    unsigned m = mp < 10 ? mp + 3 : mp - 9;
    year = static_cast<int>(y + (m <= 2 ? 1 : 0));
    month = static_cast<int>(m);
    day = static_cast<int>(d);
}

std::string two_digits(int value)
{
    std::string text = std::to_string(value);
    return value < 10 ? "0" + text : text;
}

std::string make_date(int year, int month, int day)
{
    return std::to_string(year) + "-" + two_digits(month) + "-" + two_digits(day);
}

bool valid_date(int year, int month, int day)
{
    if (year < 1900 || year > 2100 || month < 1 || month > 12 || day < 1)
    {
        return false;
    }
    return day <= days_in_month(year, month);
}

bool parse_ymd(const std::string& text, std::string& iso)
{
    std::string t = trim(text);
    if (t.size() < 8 || t.size() > 10)
    {
        return false;
    }
    size_t first = t.find_first_of(".-/");
    size_t second = first == std::string::npos ? std::string::npos : t.find_first_of(".-/", first + 1);
    if (first == std::string::npos || second == std::string::npos)
    {
        return false;
    }
    std::string a = t.substr(0, first);
    std::string b = t.substr(first + 1, second - first - 1);
    std::string c = t.substr(second + 1);
    if (!all_digits(a) || !all_digits(b) || !all_digits(c))
    {
        return false;
    }

    int day = 0;
    int month = 0;
    int year = 0;
    if (a.size() == 4)
    {
        // ISO: г.гггг-мм-дд
        year = std::atoi(a.c_str());
        month = std::atoi(b.c_str());
        day = std::atoi(c.c_str());
    }
    else
    {
        day = std::atoi(a.c_str());
        month = std::atoi(b.c_str());
        year = std::atoi(c.c_str());
        if (c.size() == 2)
        {
            year += year < 50 ? 2000 : 1900;
        }
    }
    if (!valid_date(year, month, day))
    {
        return false;
    }
    iso = make_date(year, month, day);
    return true;
}

bool is_serial_text(const std::string& text)
{
    int points = 0;
    int digits = 0;
    for (char ch : text)
    {
        if (ch == ',' || ch == '.')
        {
            ++points;
        }
        else if (ch >= '0' && ch <= '9')
        {
            ++digits;
        }
        else
        {
            return false;
        }
    }
    return digits > 0 && points <= 1;
}

bool serial_to_iso(const std::string& text, bool with_time, std::string& iso)
{
    double value = std::atof(text.c_str());
    if (value < 1.0 || value > 2958465.0)
    {
        return false;
    }
    long long days = static_cast<long long>(std::floor(value));
    int year = 0;
    int month = 0;
    int day = 0;
    civil_from_days(days - 25569, year, month, day);
    if (!valid_date(year, month, day))
    {
        return false;
    }
    iso = make_date(year, month, day);
    if (with_time)
    {
        double fraction = value - std::floor(value);
        int seconds = static_cast<int>(std::floor(fraction * 86400.0 + 0.5));
        if (seconds >= 86400)
        {
            seconds = 86399;
        }
        iso += " " + two_digits(seconds / 3600) + ":" + two_digits((seconds / 60) % 60) + ":" +
               two_digits(seconds % 60);
    }
    return true;
}

bool parse_time_part(const std::string& text, std::string& hms)
{
    std::string t = trim(text);
    int h = 0;
    int m = 0;
    int s = 0;
    char sep = t.find(':') != std::string::npos ? ':' : '.';
    size_t p1 = t.find(sep);
    if (p1 == std::string::npos)
    {
        return false;
    }
    size_t p2 = t.find(sep, p1 + 1);
    std::string hs = t.substr(0, p1);
    std::string ms = p2 == std::string::npos ? t.substr(p1 + 1) : t.substr(p1 + 1, p2 - p1 - 1);
    std::string ss = p2 == std::string::npos ? "0" : t.substr(p2 + 1);
    if (!all_digits(hs) || !all_digits(ms) || !all_digits(ss))
    {
        return false;
    }
    h = std::atoi(hs.c_str());
    m = std::atoi(ms.c_str());
    s = std::atoi(ss.c_str());
    if (h > 23 || m > 59 || s > 59)
    {
        return false;
    }
    hms = two_digits(h) + ":" + two_digits(m) + ":" + two_digits(s);
    return true;
}
} // namespace
std::string clean_role(const std::string& text)
{
    std::string t = norm_name(text);
    if (t.find("админ") != std::string::npos)
    {
        return "admin";
    }
    if (t.find("менедж") != std::string::npos)
    {
        return "manager";
    }
    if (t.find("клиент") != std::string::npos)
    {
        return "client";
    }
    return std::string();
}

std::string clean_gender(const std::string& text)
{
    std::string t = norm_name(text);
    if (t.empty())
    {
        return std::string();
    }
    if (t.compare(0, 2, "м") == 0 || t[0] == 'm')
    {
        return "м";
    }
    if (t.compare(0, 2, "ж") == 0 || t[0] == 'f' || t[0] == 'w')
    {
        return "ж";
    }
    return std::string();
}

std::string clean_phone(const std::string& text)
{
    std::string digits;
    for (char ch : text)
    {
        if (ch >= '0' && ch <= '9')
        {
            digits += ch;
        }
    }
    if (digits.size() == 11 && digits[0] == '8')
    {
        digits[0] = '7';
    }
    else if (digits.size() == 10)
    {
        digits = "7" + digits;
    }
    if (digits.size() != 11 || digits[0] != '7')
    {
        return std::string();
    }
    return "+" + digits;
}

std::string clean_email(const std::string& text)
{
    std::string t = utf8_lower(trim(text));
    if (t.empty() || t.find(' ') != std::string::npos)
    {
        return std::string();
    }
    size_t at = t.find('@');
    if (at == std::string::npos || at == 0 || t.find('@', at + 1) != std::string::npos)
    {
        return std::string();
    }
    std::string domain = t.substr(at + 1);
    size_t dot = domain.find('.');
    if (dot == std::string::npos || dot == 0 || dot + 1 >= domain.size() || domain.back() == '.')
    {
        return std::string();
    }
    for (char ch : t)
    {
        bool ok = std::isalnum(static_cast<unsigned char>(ch)) || ch == '@' || ch == '.' || ch == '_' || ch == '-' ||
                  ch == '+';
        if (!ok)
        {
            return std::string();
        }
    }
    return t;
}

bool parse_date_any(const std::string& text, std::string& iso)
{
    std::string t = trim(text);
    if (t.empty())
    {
        return false;
    }
    if (is_serial_text(t))
    {
        return serial_to_iso(t, false, iso);
    }
    return parse_ymd(t, iso);
}

bool parse_datetime_any(const std::string& text, std::string& iso_datetime)
{
    std::string t = trim(text);
    if (t.empty())
    {
        return false;
    }
    if (is_serial_text(t))
    {
        return serial_to_iso(t, true, iso_datetime);
    }
    std::string date_part = t;
    std::string time_part;
    size_t pos = t.find('T');
    if (pos != std::string::npos)
    {
        date_part = t.substr(0, pos);
        time_part = t.substr(pos + 1);
    }
    else
    {
        pos = t.find(' ');
        if (pos != std::string::npos)
        {
            std::string tail = t.substr(pos + 1);
            if (tail.find(':') != std::string::npos || tail.find('.') != std::string::npos)
            {
                date_part = t.substr(0, pos);
                time_part = tail;
            }
        }
    }
    std::string iso;
    if (!parse_date_any(date_part, iso))
    {
        return false;
    }
    std::string hms;
    if (!time_part.empty())
    {
        if (!parse_time_part(time_part, hms))
        {
            return false;
        }
    }
    else
    {
        hms = "00:00:00";
    }
    iso_datetime = iso + " " + hms;
    return true;
}

