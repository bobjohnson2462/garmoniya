// Назначение: журнал приложения с ротацией при достижении 5 МБ (СМ-16).
// Автор: студент, 30.11.2026.

#pragma once

#include "config.h"

#include <string>

void log_init(const Config& config);
void log_write(const std::string& message);
std::string log_file_path();
