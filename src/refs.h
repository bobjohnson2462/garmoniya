// Назначение: загрузка справочников и выбор значения в консоли.
// Автор: студент, 30.11.2026.

#pragma once

#include "db.h"
#include "models.h"

#include <string>
#include <vector>

bool load_refs(Db& db, const std::string& sql, std::vector<RefItem>& items, std::string& error);
bool load_categories(Db& db, std::vector<RefItem>& items, std::string& error);
bool load_manufacturers(Db& db, std::vector<RefItem>& items, std::string& error);
bool load_suppliers(Db& db, std::vector<RefItem>& items, std::string& error);
bool load_units(Db& db, std::vector<RefItem>& items, std::string& error);
bool load_statuses(Db& db, std::vector<RefItem>& items, std::string& error);
bool load_pickup_points(Db& db, std::vector<RefItem>& items, std::string& error);
bool load_clients(Db& db, std::vector<RefItem>& items, std::string& error);

void print_refs(const std::vector<RefItem>& items, const std::string& title);
int choose_ref(const std::vector<RefItem>& items, const std::string& title, bool allow_zero,
               const std::string& zero_label = "— без ограничения");
