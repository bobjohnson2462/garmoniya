// Назначение: строки, даты, деньги и пароли.
// Автор: студент, 30.11.2026.

#include "app.h"

#include <windows.h>
#include <bcrypt.h>
#include <cctype>
#include <cstdio>
#include <ctime>
#include <string>
#include <vector>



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



#include <windows.h>
#include <bcrypt.h>

namespace
{
const int kSaltSize = 16;
const int kHashSize = 32;
const int kIterations = 12000;

bool derive_key(const std::string& password, const unsigned char* salt, size_t salt_length, unsigned char* key,
                size_t key_length)
{
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    if (!BCRYPT_SUCCESS(
            BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, BCRYPT_ALG_HANDLE_HMAC_FLAG)))
    {
        return false;
    }
    NTSTATUS status = BCryptDeriveKeyPBKDF2(algorithm, reinterpret_cast<PUCHAR>(const_cast<char*>(password.data())),
                                            static_cast<ULONG>(password.size()),
                                            const_cast<PUCHAR>(salt), static_cast<ULONG>(salt_length),
                                            static_cast<ULONGLONG>(kIterations), key, static_cast<ULONG>(key_length),
                                            0);
    BCryptCloseAlgorithmProvider(algorithm, 0);
    return BCRYPT_SUCCESS(status);
}

int hex_digit(char ch)
{
    if (ch >= '0' && ch <= '9')
    {
        return ch - '0';
    }
    if (ch >= 'a' && ch <= 'f')
    {
        return ch - 'a' + 10;
    }
    if (ch >= 'A' && ch <= 'F')
    {
        return ch - 'A' + 10;
    }
    return -1;
}

bool hex_decode(const std::string& text, unsigned char* output, size_t output_length)
{
    if (text.size() != output_length * 2)
    {
        return false;
    }
    for (size_t index = 0; index < output_length; ++index)
    {
        int high = hex_digit(text[index * 2]);
        int low = hex_digit(text[index * 2 + 1]);
        if (high < 0 || low < 0)
        {
            return false;
        }
        output[index] = static_cast<unsigned char>(high * 16 + low);
    }
    return true;
}
} // namespace

std::string hex_encode(const unsigned char* data, size_t length)
{
    static const char digits[] = "0123456789abcdef";
    std::string result;
    result.reserve(length * 2);
    for (size_t index = 0; index < length; ++index)
    {
        result += digits[data[index] >> 4];
        result += digits[data[index] & 0x0F];
    }
    return result;
}

bool make_password_hash(const std::string& password, PasswordHash& result)
{
    unsigned char salt[kSaltSize] = {0};
    unsigned char key[kHashSize] = {0};
    if (!BCRYPT_SUCCESS(BCryptGenRandom(nullptr, salt, kSaltSize, BCRYPT_USE_SYSTEM_PREFERRED_RNG)))
    {
        return false;
    }
    if (!derive_key(password, salt, kSaltSize, key, kHashSize))
    {
        return false;
    }
    result.salt_hex = hex_encode(salt, kSaltSize);
    result.hash_hex = hex_encode(key, kHashSize);
    return true;
}

bool verify_password(const std::string& password, const std::string& salt_hex, const std::string& hash_hex)
{
    unsigned char salt[kSaltSize] = {0};
    unsigned char expected[kHashSize] = {0};
    if (!hex_decode(salt_hex, salt, kSaltSize) || !hex_decode(hash_hex, expected, kHashSize))
    {
        return false;
    }
    unsigned char actual[kHashSize] = {0};
    if (!derive_key(password, salt, kSaltSize, actual, kHashSize))
    {
        return false;
    }
    unsigned char difference = 0;
    for (int index = 0; index < kHashSize; ++index)
    {
        difference |= static_cast<unsigned char>(expected[index] ^ actual[index]);
    }
    return difference == 0;
}

std::string random_code(int digits)
{
    std::string code;
    for (int index = 0; index < digits; ++index)
    {
        unsigned int value = 0;
        BCryptGenRandom(nullptr, reinterpret_cast<PUCHAR>(&value), sizeof(value), BCRYPT_USE_SYSTEM_PREFERRED_RNG);
        code += static_cast<char>('0' + value % 10);
    }
    return code;
}
