// Назначение: выборка каталога с поиском, фильтрами и сортировкой.
// Автор: студент, 30.11.2026.

#pragma once

#include "db.h"
#include "models.h"

#include <string>
#include <vector>

struct CatalogFilter
{
    std::string search;
    int supplier_id = 0;
    int discount_mode = 0;
    int sort_mode = 0;
    int limit = 10;
    int offset = 0;
};

bool load_items(Db& db, const CatalogFilter& filter, std::vector<Item>& items, int& total, std::string& error);
Item item_from_row(const std::vector<std::string>& row);
bool item_load(Db& db, int item_id, Item& item, std::string& error);
bool item_load_by_article(Db& db, const std::string& article, Item& item, std::string& error);
