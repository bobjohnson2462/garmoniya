// Назначение: преобразование строк UTF-8/UTF-16 и нормализация данных.
// Автор: студент, 30.11.2026.

#include "text.h"

#include <windows.h>

#include <cctype>

std::wstring to_wide(const std::string& utf8)
{
    if (utf8.empty())
    {
        return std::wstring();
    }
    int size = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), static_cast<int>(utf8.size()), nullptr, 0);
    if (size <= 0)
    {
        return std::wstring();
    }
    std::wstring result(static_cast<size_t>(size), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), static_cast<int>(utf8.size()), &result[0], size);
    return result;
}

std::string to_utf8(const std::wstring& wide)
{
    if (wide.empty())
    {
        return std::string();
    }
    int size = WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
    if (size <= 0)
    {
        return std::string();
    }
    std::string result(static_cast<size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), static_cast<int>(wide.size()), &result[0], size, nullptr, nullptr);
    return result;
}

std::string trim(const std::string& text)
{
    size_t begin = 0;
    size_t end = text.size();
    while (begin < end && (unsigned char)text[begin] <= ' ')
    {
        ++begin;
    }
    while (end > begin && (unsigned char)text[end - 1] <= ' ')
    {
        --end;
    }
    return text.substr(begin, end - begin);
}

std::string lower_ascii(std::string text)
{
    for (char& ch : text)
    {
        if (ch >= 'A' && ch <= 'Z')
        {
            ch = static_cast<char>(ch - 'A' + 'a');
        }
    }
    return text;
}

bool iequals(const std::string& left, const std::string& right)
{
    return lower_ascii(left) == lower_ascii(right);
}

std::vector<std::string> split_words(const std::string& text)
{
    std::vector<std::string> words;
    std::string current;
    for (char ch : text)
    {
        if ((unsigned char)ch <= ' ')
        {
            if (!current.empty())
            {
                words.push_back(current);
                current.clear();
            }
            continue;
        }
        current += ch;
    }
    if (!current.empty())
    {
        words.push_back(current);
    }
    return words;
}

std::string normalize_phone(const std::string& text)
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
    return digits;
}

std::string normalize_email(const std::string& text)
{
    return lower_ascii(trim(text));
}
