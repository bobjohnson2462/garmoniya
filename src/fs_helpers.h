// Назначение: вспомогательные функции экранов файлов и копий (размеры, маски, пути).
// Автор: студент, 30.11.2026.

#pragma once

#include "config.h"

#include <string>
#include <vector>

std::string format_size(long long bytes);
std::string attributes_text(unsigned long attributes);
bool wildcard_match(const std::string& text, const std::string& mask);
std::vector<std::string> working_dirs(const Config& config);
std::string relative_to_base(const std::string& base, const std::string& full);
