// Назначение: разбор номера и состава заказа при импорте (ДН-04).
// Автор: студент, 30.11.2026.

#include "import_rules.h"

#include "text.h"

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

