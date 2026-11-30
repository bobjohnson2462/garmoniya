// Назначение: стек отмены и повтора операций администратора.
// Автор: студент, 30.11.2026.

#pragma once

#include "db.h"

#include <deque>
#include <string>
#include <vector>

struct DbStatement
{
    std::string sql;
    Params params;
};

// Содержимое файла изображения до операции: отмена восстанавливает файл,
// повтор — снова удаляет восстановленный (ФТ-17, ФТ-23).
struct FileRestore
{
    std::string path;
    std::string bytes;
};

struct DbCommand
{
    std::string title;
    std::vector<DbStatement> undo;
    std::vector<DbStatement> redo;
    FileRestore undo_file;
};

bool run_statements(Db& db, const std::vector<DbStatement>& statements, std::string& error);

class History
{
public:
    explicit History(int max_depth = 6);

    void remember(const DbCommand& command);
    bool can_undo() const;
    bool can_redo() const;
    std::vector<std::string> undo_titles() const;
    std::vector<std::string> redo_titles() const;
    bool undo(Db& db, int user_id, std::string& info);
    bool redo(Db& db, int user_id, std::string& info);

private:
    bool run(Db& db, const std::vector<DbStatement>& statements, std::string& error);

    int max_depth_;
    std::deque<DbCommand> undo_stack_;
    std::deque<DbCommand> redo_stack_;
};
