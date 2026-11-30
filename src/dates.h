// Назначение: даты в форматах интерфейса и БД.
// Автор: студент, 30.11.2026.

#pragma once

#include <string>

bool parse_date_ddmmyyyy(const std::string& text, std::string& iso_date);
std::string iso_to_display(const std::string& iso_date);
std::string today_iso();
std::string timestamp_for_file();
