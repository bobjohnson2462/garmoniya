// Назначение: преобразование строк UTF-8/UTF-16 и нормализация данных.
// Автор: студент, 30.11.2026.

#pragma once

#include <string>
#include <vector>

std::wstring to_wide(const std::string& utf8);
std::string to_utf8(const std::wstring& wide);
std::string trim(const std::string& text);
std::string lower_ascii(std::string text);
bool iequals(const std::string& left, const std::string& right);
std::vector<std::string> split_words(const std::string& text);
std::string normalize_phone(const std::string& text);
std::string normalize_email(const std::string& text);
