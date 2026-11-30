// Назначение: правила очистки данных заказчика (ДН-04). Чистые функции без БД.
// Автор: студент, 30.11.2026.

#pragma once

#include <string>
#include <utility>
#include <vector>

std::string collapse_spaces(const std::string& text);
std::string utf8_lower(const std::string& text);
std::string norm_name(const std::string& text);
std::string norm_address(const std::string& text);
std::string clean_article(const std::string& text);

bool parse_rub(const std::string& text, long long& cents);
bool parse_int_any(const std::string& text, int& value);
bool parse_percent_any(const std::string& text, int& hundredths, bool& clamped);

std::string clean_role(const std::string& text);
std::string clean_gender(const std::string& text);
std::string clean_phone(const std::string& text);
std::string clean_email(const std::string& text);
bool parse_date_any(const std::string& text, std::string& iso);
bool parse_datetime_any(const std::string& text, std::string& iso_datetime);
std::string clean_order_number(const std::string& text);
bool parse_composition(const std::string& text, std::vector<std::pair<std::string, int>>& lines);

std::string clean_device(const std::string& text);
std::string clean_event(const std::string& text);
bool parse_tone_hz(const std::string& text, int& hz);
int extract_duration_ms(const std::string& comment);
