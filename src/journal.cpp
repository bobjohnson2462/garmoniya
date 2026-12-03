// Назначение: журнал действий пользователей.
// Автор: студент, 30.11.2026.

#include "app.h"

#include <windows.h>
#include <string>



#include <string>

void journal_add(Db& db, int user_id, const std::string& action, const std::string& entity,
                 const std::string& entity_id, const std::string& details)
{
    if (user_id <= 0)
    {
        return;
    }
    Params params;
    params.push_back(std::to_string(user_id));
    params.push_back(action);
    params.push_back(entity);
    params.push_back(entity_id.empty() ? Param() : Param(entity_id));
    params.push_back(details.empty() ? Param() : Param(details));
    std::string error;
    db.exec_params("INSERT INTO action_log (id_user, action_type, entity, entity_id, details) VALUES (?, ?, ?, ?, ?)",
                   params, error);
}

bool journal_load(Db& db, const JournalFilter& filter, int limit, std::vector<JournalEntry>& entries,
                  std::string& error)
{
    std::string sql =
        "SELECT CONVERT(NVARCHAR(10), l.created_at, 104) + N' ' + CONVERT(NVARCHAR(8), l.created_at, 108), "
        "       u.full_name, l.action_type, l.entity, ISNULL(l.entity_id, N''), ISNULL(l.details, N'') "
        "FROM action_log l JOIN app_user u ON u.id_user = l.id_user WHERE 1 = 1";
    Params params;
    if (filter.user_id > 0)
    {
        sql += " AND l.id_user = ?";
        params.push_back(std::to_string(filter.user_id));
    }
    if (!filter.action.empty())
    {
        sql += " AND l.action_type = ?";
        params.push_back(filter.action);
    }
    if (!filter.date_from.empty())
    {
        sql += " AND l.created_at >= ?";
        params.push_back(filter.date_from);
    }
    if (!filter.date_to.empty())
    {
        sql += " AND l.created_at < DATEADD(DAY, 1, CAST(? AS DATE))";
        params.push_back(filter.date_to);
    }
    sql += " ORDER BY l.id_log DESC OFFSET 0 ROWS FETCH NEXT " + std::to_string(limit) + " ROWS ONLY";

    Rows rows;
    if (!db.query_params(sql, params, rows, error))
    {
        return false;
    }
    entries.clear();
    for (const auto& row : rows)
    {
        JournalEntry entry;
        entry.created_at = row[0];
        entry.user_name = row[1];
        entry.action = row[2];
        entry.entity = row[3];
        entry.entity_id = row[4];
        entry.details = row[5];
        entries.push_back(entry);
    }
    return true;
}

bool journal_users(Db& db, std::vector<RefItem>& users, std::string& error)
{
    Rows rows;
    if (!db.query("SELECT id_user, full_name FROM app_user ORDER BY full_name", rows, error))
    {
        return false;
    }
    users.clear();
    for (const auto& row : rows)
    {
        RefItem ref;
        ref.id = std::stoi(row[0]);
        ref.name = row[1];
        users.push_back(ref);
    }
    return true;
}
