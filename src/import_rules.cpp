// Назначение: текстовые и числовые правила очистки данных заказчика (ДН-04).
// Автор: студент, 30.11.2026.

#include "import_rules.h"

#include "text.h"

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

