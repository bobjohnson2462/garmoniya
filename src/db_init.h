// Назначение: первичная настройка базы данных и выполнение sql-скрипта.
// Автор: студент, 30.11.2026.

#pragma once

#include "config.h"
#include "db.h"

#include <string>

bool schema_present(Db& db);
bool init_database(const Config& config, std::string& message);
