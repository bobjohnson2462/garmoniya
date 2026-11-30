// Назначение: стек отмены и повтора операций администратора.
// Автор: студент, 30.11.2026.

#include "history.h"

#include "journal.h"

#include <cstdio>
#include <fstream>

bool run_statements(Db& db, const std::vector<DbStatement>& statements, std::string& error)
{
    if (!db.begin(error))
    {
        return false;
    }
    for (size_t index = 0; index < statements.size(); ++index)
    {
        const DbStatement& statement = statements[index];
        bool ok = statement.params.empty() ? db.exec(statement.sql, error)
                                           : db.exec_params(statement.sql, statement.params, error);
        if (!ok)
        {
            if (error.empty())
            {
                error = "неизвестная ошибка ODBC";
            }
            error = "шаг " + std::to_string(index + 1) + " из " + std::to_string(statements.size()) + ": " + error;
            std::string ignored;
            db.rollback(ignored);
            // SET IDENTITY_INSERT не откатывается транзакцией, поэтому выключаем его принудительно.
            db.exec("SET IDENTITY_INSERT item OFF", ignored);
            db.exec("SET IDENTITY_INSERT shop_order OFF", ignored);
            return false;
        }
    }
    return db.commit(error);
}

History::History(int max_depth) : max_depth_(max_depth < 1 ? 1 : max_depth)
{
}

void History::remember(const DbCommand& command)
{
    undo_stack_.push_back(command);
    while (static_cast<int>(undo_stack_.size()) > max_depth_)
    {
        undo_stack_.pop_front();
    }
    redo_stack_.clear();
}

bool History::can_undo() const
{
    return !undo_stack_.empty();
}

bool History::can_redo() const
{
    return !redo_stack_.empty();
}

std::vector<std::string> History::undo_titles() const
{
    std::vector<std::string> titles;
    for (auto it = undo_stack_.rbegin(); it != undo_stack_.rend(); ++it)
    {
        titles.push_back(it->title);
    }
    return titles;
}

std::vector<std::string> History::redo_titles() const
{
    std::vector<std::string> titles;
    for (auto it = redo_stack_.rbegin(); it != redo_stack_.rend(); ++it)
    {
        titles.push_back(it->title);
    }
    return titles;
}

bool History::run(Db& db, const std::vector<DbStatement>& statements, std::string& error)
{
    return run_statements(db, statements, error);
}

bool History::undo(Db& db, int user_id, std::string& info)
{
    if (undo_stack_.empty())
    {
        info = "Нет операций для отмены.";
        return false;
    }
    DbCommand command = undo_stack_.back();
    std::string error;
    if (!run(db, command.undo, error))
    {
        info = "Не удалось отменить операцию: " + error;
        return false;
    }
    if (!command.undo_file.path.empty() && !command.undo_file.bytes.empty())
    {
        std::ofstream file(command.undo_file.path, std::ios::binary | std::ios::trunc);
        if (file.good())
        {
            file.write(command.undo_file.bytes.data(),
                       static_cast<std::streamsize>(command.undo_file.bytes.size()));
        }
    }
    undo_stack_.pop_back();
    redo_stack_.push_back(command);
    journal_add(db, user_id, "Отмена", "Операция", "", command.title);
    info = "Отменено: " + command.title;
    return true;
}

bool History::redo(Db& db, int user_id, std::string& info)
{
    if (redo_stack_.empty())
    {
        info = "Нет отменённых операций для повтора.";
        return false;
    }
    DbCommand command = redo_stack_.back();
    std::string error;
    if (!run(db, command.redo, error))
    {
        info = "Не удалось повторить операцию: " + error;
        return false;
    }
    if (!command.undo_file.path.empty() && !command.undo_file.bytes.empty())
    {
        std::remove(command.undo_file.path.c_str());
    }
    redo_stack_.pop_back();
    undo_stack_.push_back(command);
    journal_add(db, user_id, "Повтор", "Операция", "", command.title);
    info = "Повторено: " + command.title;
    return true;
}
