// Назначение: добавление, изменение и удаление позиций каталога.
// Автор: студент, 30.11.2026.

#pragma once

#include "db.h"
#include "history.h"
#include "models.h"

#include <string>
#include <vector>

bool validate_item(const Item& item, std::string& error);
bool item_article_exists(Db& db, const std::string& article, int exclude_id, bool& exists, std::string& error);
bool item_create(Db& db, Item& item, int user_id, History& history, std::string& error);
bool item_update(Db& db, const Item& original, const Item& updated, const FileRestore& image_restore,
                 int user_id, History& history, std::string& error);
bool item_delete(Db& db, int item_id, int user_id, History& history, std::string& error);
