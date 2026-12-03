// Назначение: правила очистки данных заказчика.
// Автор: студент, 30.11.2026.

#include "app.h"

#include <windows.h>
#include <cctype>
#include <cmath>
#include <cstdlib>




#include <cctype>
#include <cstdlib>

namespace
{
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
} // namespace

std::string collapse_spaces(const std::string& text)
{
    std::string result;
    bool space = false;
    for (size_t i = 0; i < text.size(); ++i)
    {
        unsigned char ch = static_cast<unsigned char>(text[i]);
        bool is_space = ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n';
        if (ch == 0xC2 && i + 1 < text.size() && static_cast<unsigned char>(text[i + 1]) == 0xA0)
        {
            is_space = true;
            ++i;
        }
        if (is_space)
        {
            space = !result.empty();
            continue;
        }
        if (space)
        {
            result += ' ';
            space = false;
        }
        result += static_cast<char>(ch);
    }
    return result;
}

std::string utf8_lower(const std::string& text)
{
    std::string result;
    for (size_t i = 0; i < text.size();)
    {
        unsigned char ch = static_cast<unsigned char>(text[i]);
        if (ch < 0x80)
        {
            result += static_cast<char>(std::tolower(ch));
            ++i;
            continue;
        }
        if ((ch == 0xD0 || ch == 0xD1) && i + 1 < text.size())
        {
            unsigned cp = static_cast<unsigned>(((ch & 0x1F) << 6) | (text[i + 1] & 0x3F));
            if (cp >= 0x410 && cp <= 0x42F)
            {
                cp += 0x20;
            }
            else if (cp == 0x401)
            {
                cp = 0x435;
            }
            result += static_cast<char>(0xC0 | (cp >> 6));
            result += static_cast<char>(0x80 | (cp & 0x3F));
            i += 2;
            continue;
        }
        result += static_cast<char>(ch);
        ++i;
    }
    return result;
}

std::string norm_name(const std::string& text)
{
    std::string lower = utf8_lower(collapse_spaces(text));
    std::string result;
    for (size_t i = 0; i < lower.size(); ++i)
    {
        unsigned char ch = static_cast<unsigned char>(lower[i]);
        if (ch == 0xD1 && i + 1 < lower.size() && static_cast<unsigned char>(lower[i + 1]) == 0x91)
        {
            result += static_cast<char>(0xD0);
            result += static_cast<char>(0xB5);
            ++i;
            continue;
        }
        result += static_cast<char>(ch);
    }
    return result;
}

std::string norm_address(const std::string& text)
{
    std::string lower = utf8_lower(collapse_spaces(text));
    std::string result;
    for (size_t i = 0; i < lower.size(); ++i)
    {
        unsigned char ch = static_cast<unsigned char>(lower[i]);
        if (ch < 0x80)
        {
            if (std::isalnum(ch) || ch == ' ')
            {
                result += static_cast<char>(ch);
            }
            else
            {
                result += ' ';
            }
            continue;
        }
        if (ch == 0xC2 && i + 1 < lower.size())
        {
            unsigned char next = static_cast<unsigned char>(lower[i + 1]);
            if (next == 0xAB || next == 0xBB || next == 0xA0)
            {
                result += ' ';
                ++i;
                continue;
            }
        }
        result += static_cast<char>(ch);
    }
    return collapse_spaces(result);
}

std::string clean_article(const std::string& text)
{
    std::string result;
    for (char ch : trim(text))
    {
        if (ch != ' ')
        {
            result += static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
        }
    }
    return result;
}

bool parse_rub(const std::string& text, long long& cents)
{
    std::string cleaned;
    for (size_t index = 0; index < text.size(); ++index)
    {
        char ch = text[index];
        if ((ch >= '0' && ch <= '9') || ch == ',' || ch == '-')
        {
            cleaned += ch;
            continue;
        }
        // Точка из «руб.» в конце значения не должна попадать в число.
        if (ch == '.' && index + 1 < text.size() && text[index + 1] >= '0' && text[index + 1] <= '9')
        {
            cleaned += ch;
        }
    }
    if (cleaned.empty())
    {
        return false;
    }
    bool negative = false;
    if (cleaned[0] == '-')
    {
        negative = true;
        cleaned = cleaned.substr(1);
    }
    size_t point = cleaned.find_last_of(",.");
    std::string integer_part = cleaned;
    std::string fraction_part;
    if (point != std::string::npos)
    {
        size_t after = cleaned.size() - point - 1;
        if (after >= 1 && after <= 2)
        {
            integer_part = cleaned.substr(0, point);
            fraction_part = cleaned.substr(point + 1);
        }
        else
        {
            integer_part.clear();
            for (char ch : cleaned)
            {
                if (ch != ',' && ch != '.')
                {
                    integer_part += ch;
                }
            }
        }
    }
    if (!all_digits(integer_part))
    {
        return false;
    }
    if (!fraction_part.empty() && !all_digits(fraction_part))
    {
        return false;
    }
    if (integer_part.size() > 10)
    {
        return false;
    }
    while (fraction_part.size() < 2)
    {
        fraction_part += '0';
    }
    long long rubles = std::atoll(integer_part.c_str());
    long long kopecks = std::atoll(fraction_part.c_str());
    cents = rubles * 100 + kopecks;
    if (negative)
    {
        cents = -cents;
    }
    return true;
}

bool parse_int_any(const std::string& text, int& value)
{
    std::string t = trim(text);
    if (t.empty())
    {
        return false;
    }
    bool negative = false;
    size_t start = 0;
    if (t[0] == '-' || t[0] == '+')
    {
        negative = t[0] == '-';
        start = 1;
    }
    if (start >= t.size())
    {
        return false;
    }
    for (size_t i = start; i < t.size(); ++i)
    {
        if (t[i] < '0' || t[i] > '9')
        {
            return false;
        }
    }
    value = std::atoi(t.substr(start).c_str());
    if (negative)
    {
        value = -value;
    }
    return true;
}

bool parse_percent_any(const std::string& text, int& hundredths, bool& clamped)
{
    std::string t;
    for (char ch : text)
    {
        if ((ch >= '0' && ch <= '9') || ch == ',' || ch == '.' || ch == '-')
        {
            t += ch == ',' ? '.' : ch;
        }
    }
    if (t.empty())
    {
        return false;
    }
    bool negative = t[0] == '-';
    if (negative)
    {
        t = t.substr(1);
    }
    size_t point = t.find('.');
    std::string integer_part = point == std::string::npos ? t : t.substr(0, point);
    std::string fraction_part = point == std::string::npos ? std::string() : t.substr(point + 1);
    if (integer_part.empty())
    {
        integer_part = "0";
    }
    if (!all_digits(integer_part))
    {
        return false;
    }
    for (char ch : fraction_part)
    {
        if (ch < '0' || ch > '9')
        {
            return false;
        }
    }
    if (fraction_part.size() > 2)
    {
        fraction_part = fraction_part.substr(0, 2);
    }
    while (fraction_part.size() < 2)
    {
        fraction_part += '0';
    }
    long long value = std::atoll(integer_part.c_str()) * 100 + std::atoll(fraction_part.c_str());
    if (negative)
    {
        value = -value;
    }
    clamped = value < 0 || value > 10000;
    if (value < 0)
    {
        value = 0;
    }
    if (value > 10000)
    {
        value = 10000;
    }
    hundredths = static_cast<int>(value);
    return true;
}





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





#include <cstdlib>

std::string clean_order_number(const std::string& text)
{
    std::string result;
    for (char ch : trim(text))
    {
        if (ch >= '0' && ch <= '9')
        {
            result += ch;
        }
    }
    size_t start = 0;
    while (start + 1 < result.size() && result[start] == '0')
    {
        ++start;
    }
    return result.substr(start);
}

bool parse_composition(const std::string& text, std::vector<std::pair<std::string, int>>& lines)
{
    lines.clear();
    bool ok = true;
    size_t i = 0;
    while (i < text.size())
    {
        if (!(text[i] >= 'A' && text[i] <= 'Z'))
        {
            ++i;
            continue;
        }
        size_t start = i;
        while (i < text.size())
        {
            char ch = text[i];
            bool code = (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9');
            if (!code)
            {
                break;
            }
            ++i;
        }
        std::string article = text.substr(start, i - start);
        if (article.size() < 5 || article.size() > 8)
        {
            continue;
        }
        bool found_digit = false;
        for (char ch : article)
        {
            if (ch >= '0' && ch <= '9')
            {
                found_digit = true;
            }
        }
        if (!found_digit)
        {
            continue;
        }

        bool negative = false;
        size_t j = i;
        while (j < text.size())
        {
            char ch = text[j];
            if (ch == '-')
            {
                if (j + 1 < text.size() && text[j + 1] >= '0' && text[j + 1] <= '9')
                {
                    negative = true;
                    ++j;
                }
                else
                {
                    ++j;
                    continue;
                }
                break;
            }
            bool separator = ch == ' ' || ch == ',' || ch == ';' || ch == '|' || ch == ':' || ch == 'x' || ch == 'X' ||
                             ch == '\t';
            if (separator)
            {
                ++j;
                continue;
            }
            break;
        }
        if (j >= text.size() || text[j] < '0' || text[j] > '9')
        {
            ok = false;
            i = j;
            continue;
        }
        int quantity = 0;
        while (j < text.size() && text[j] >= '0' && text[j] <= '9')
        {
            quantity = quantity * 10 + (text[j] - '0');
            ++j;
        }
        if (negative)
        {
            quantity = -quantity;
        }
        bool merged = false;
        for (auto& line : lines)
        {
            if (line.first == article)
            {
                line.second += quantity;
                merged = true;
                break;
            }
        }
        if (!merged)
        {
            lines.push_back(std::make_pair(article, quantity));
        }
        i = j;
    }
    return ok && !lines.empty();
}





#include <cstdlib>

std::string clean_device(const std::string& text)
{
    std::string t = norm_name(text);
    if (t.find("аудио") != std::string::npos)
    {
        return "Аудио-вывод";
    }
    return collapse_spaces(trim(text));
}

std::string clean_event(const std::string& text)
{
    std::string t = norm_name(text);
    if (t.find("сигнал") != std::string::npos)
    {
        return "Сигнал воспроизведён";
    }
    if (t.find("громк") != std::string::npos)
    {
        return "Громкость изменена";
    }
    if (t.find("не найден") != std::string::npos || t.find("отсутств") != std::string::npos)
    {
        return "Устройство вывода не найдено";
    }
    if (t.find("отключ") != std::string::npos)
    {
        return "Устройство отключено";
    }
    if (t.find("подключ") != std::string::npos)
    {
        return "Устройство подключено";
    }
    if (t.find("потеря") != std::string::npos || t.find("обрыв") != std::string::npos)
    {
        return "Потеря связи с устройством";
    }
    return std::string();
}

bool parse_tone_hz(const std::string& text, int& hz)
{
    std::string t = utf8_lower(trim(text));
    std::string digits;
    for (char ch : t)
    {
        if (ch >= '0' && ch <= '9')
        {
            digits += ch;
        }
    }
    if (digits.empty() || digits.size() > 5)
    {
        return false;
    }
    int value = std::atoi(digits.c_str());
    if (value < 20 || value > 20000)
    {
        return false;
    }
    hz = value;
    return true;
}

int extract_duration_ms(const std::string& comment)
{
    std::string digits;
    for (char ch : comment)
    {
        if (ch >= '0' && ch <= '9')
        {
            digits += ch;
        }
        else if (!digits.empty())
        {
            break;
        }
    }
    if (digits.empty() || digits.size() > 5)
    {
        return 0;
    }
    int value = std::atoi(digits.c_str());
    return value >= 10 && value <= 60000 ? value : 0;
}
