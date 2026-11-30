// Назначение: журнал действий пользователей.
// Автор: студент, 30.11.2026.

#pragma once

#include "db.h"
#include "models.h"

#include <string>
#include <vector>

struct JournalEntry
{
    std::string created_at;
    std::string user_name;
    std::string action;
    std::string entity;
    std::string entity_id;
    std::string details;
};

struct JournalFilter
{
    int user_id = 0;
    std::string action;
    std::string date_from;
    std::string date_to;
};

void journal_add(Db& db, int user_id, const std::string& action, const std::string& entity,
                 const std::string& entity_id, const std::string& details);
bool journal_load(Db& db, const JournalFilter& filter, int limit, std::vector<JournalEntry>& entries,
                  std::string& error);
bool journal_users(Db& db, std::vector<RefItem>& users, std::string& error);
