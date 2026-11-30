// Назначение: чтение первого листа книги Excel (.xlsx) без внешних библиотек.
// Автор: студент, 30.11.2026.

#pragma once

#include <string>
#include <vector>

struct XlsxSheet
{
    std::vector<std::vector<std::string>> rows;
};

bool read_xlsx(const std::string& path, XlsxSheet& sheet, std::string& error);
