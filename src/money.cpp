// Назначение: денежные расчёты (копейки) и проценты скидки.
// Автор: студент, 30.11.2026.

#include "money.h"

#include <string>

namespace
{
long long power_of_ten(int scale)
{
    long long value = 1;
    for (int index = 0; index < scale; ++index)
    {
        value *= 10;
    }
    return value;
}

bool parse_scaled(const std::string& text, int scale, long long& value)
{
    std::string cleaned;
    for (char ch : text)
    {
        if (ch == ' ' || ch == '\t')
        {
            continue;
        }
        cleaned += ch;
    }
    if (cleaned.empty() || cleaned.size() > 16)
    {
        return false;
    }

    size_t position = 0;
    if (cleaned[0] == '+' || cleaned[0] == '-')
    {
        return false;
    }

    std::string digits;
    bool dot_seen = false;
    for (; position < cleaned.size(); ++position)
    {
        char ch = cleaned[position];
        if (ch == '.' || ch == ',')
        {
            if (dot_seen)
            {
                return false;
            }
            dot_seen = true;
            continue;
        }
        if (ch < '0' || ch > '9')
        {
            return false;
        }
        digits += ch;
    }
    if (digits.empty())
    {
        return false;
    }

    size_t keep = digits.size() + static_cast<size_t>(scale);
    if (dot_seen)
    {
        size_t dot = cleaned.find_first_of(".,");
        keep = dot + static_cast<size_t>(scale);
    }
    long long result = 0;
    for (size_t index = 0; index < keep; ++index)
    {
        int digit = index < digits.size() ? digits[index] - '0' : 0;
        result = result * 10 + digit;
    }
    if (keep < digits.size() && digits[keep] >= '5')
    {
        ++result;
    }
    value = result;
    return true;
}

std::string format_scaled(long long value, int scale, bool with_grouping)
{
    bool negative = value < 0;
    if (negative)
    {
        value = -value;
    }
    long long factor = power_of_ten(scale);
    long long whole = value / factor;
    long long fraction = value % factor;

    std::string whole_text = std::to_string(whole);
    if (with_grouping && whole_text.size() > 3)
    {
        std::string grouped;
        int counter = 0;
        for (size_t index = whole_text.size(); index > 0; --index)
        {
            grouped.insert(grouped.begin(), whole_text[index - 1]);
            ++counter;
            if (counter % 3 == 0 && index > 1)
            {
                grouped.insert(grouped.begin(), ' ');
            }
        }
        whole_text = grouped;
    }

    std::string fraction_text = std::to_string(fraction);
    while (static_cast<int>(fraction_text.size()) < scale)
    {
        fraction_text = "0" + fraction_text;
    }
    std::string result = whole_text;
    if (scale > 0)
    {
        result += "," + fraction_text;
    }
    if (negative)
    {
        result = "-" + result;
    }
    return result;
}
} // namespace

long long parse_money(const std::string& text, bool& ok)
{
    long long value = 0;
    ok = parse_scaled(text, 2, value);
    return ok ? value : 0;
}

int parse_percent(const std::string& text, bool& ok)
{
    long long value = 0;
    ok = parse_scaled(text, 2, value);
    if (!ok || value < 0 || value > 10000)
    {
        ok = false;
        return 0;
    }
    return static_cast<int>(value);
}

std::string format_money(long long cents)
{
    return format_scaled(cents, 2, true) + " руб.";
}

std::string format_percent(int hundredths)
{
    long long whole = hundredths / 100;
    long long fraction = hundredths % 100;
    std::string result = std::to_string(whole);
    if (fraction != 0)
    {
        std::string fraction_text = std::to_string(fraction);
        if (fraction_text.size() < 2)
        {
            fraction_text = "0" + fraction_text;
        }
        result += "," + fraction_text;
    }
    return result + "%";
}

long long final_price(long long price_cents, int discount_hundredths)
{
    if (discount_hundredths <= 0)
    {
        return price_cents;
    }
    if (discount_hundredths >= 10000)
    {
        return 0;
    }
    long long scaled = price_cents * (10000 - discount_hundredths);
    return (scaled + 5000) / 10000;
}

std::string money_to_sql(long long cents)
{
    std::string text = format_scaled(cents, 2, false);
    size_t comma = text.find(',');
    if (comma != std::string::npos)
    {
        text[comma] = '.';
    }
    return text;
}

std::string percent_to_sql(int hundredths)
{
    std::string text = format_scaled(hundredths, 2, false);
    size_t comma = text.find(',');
    if (comma != std::string::npos)
    {
        text[comma] = '.';
    }
    return text;
}

long long money_from_sql(const std::string& text)
{
    long long value = 0;
    parse_scaled(text, 2, value);
    return value;
}

int percent_from_sql(const std::string& text)
{
    long long value = 0;
    parse_scaled(text, 2, value);
    return static_cast<int>(value);
}
