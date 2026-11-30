// Назначение: общие функции утилиты импорта и запись отчёта (ДН-05).
// Автор: студент, 30.11.2026.

#include "import_common.h"

#include "text.h"

#include <fstream>

namespace
{
std::string csv_escape(const std::string& text)
{
    bool need_quotes = text.find(';') != std::string::npos || text.find('"') != std::string::npos ||
                       text.find('\n') != std::string::npos || text.find('\r') != std::string::npos;
    if (!need_quotes)
    {
        return text;
    }
    std::string result = "\"";
    for (char ch : text)
    {
        if (ch == '"')
        {
            result += "\"\"";
        }
        else if (ch != '\r')
        {
            result += ch;
        }
    }
    result += "\"";
    return result;
}
} // namespace

void ImportContext::accept(bool changed)
{
    stats.accepted += 1;
    if (changed)
    {
        stats.fixed += 1;
    }
}

void ImportContext::reject(int row, const std::string& column, const std::string& reason, const std::string& raw)
{
    RejectRow item;
    item.file = file_name;
    item.row = row;
    item.column = column;
    item.reason = reason;
    item.raw = raw;
    rejects.push_back(item);
    stats.rejected += 1;
}

void ImportContext::fix(int row, const std::string& column, const std::string& note)
{
    FixNote item;
    item.row = row;
    item.column = column;
    item.note = note;
    fixes.push_back(item);
}

std::string cell(const std::vector<std::string>& row, size_t index)
{
    return index < row.size() ? row[index] : std::string();
}

std::string join_row(const std::vector<std::string>& row)
{
    std::string result;
    for (size_t i = 0; i < row.size(); ++i)
    {
        std::string value = trim(row[i]);
        if (value.empty())
        {
            continue;
        }
        if (!result.empty())
        {
            result += " | ";
        }
        result += value;
    }
    return result;
}

std::string column_letter(size_t index)
{
    std::string letters;
    size_t value = index + 1;
    while (value > 0)
    {
        size_t rem = (value - 1) % 26;
        letters = static_cast<char>('A' + rem) + letters;
        value = (value - 1) / 26;
    }
    return letters;
}

bool write_import_report(const ImportContext& context, const std::string& kind, const std::string& started_at,
                         const std::string& finished_at, const std::string& report_path,
                         const std::string& rejects_path)
{
    std::ofstream report(report_path.c_str(), std::ios::binary);
    if (!report.good())
    {
        return false;
    }
    report << "\xEF\xBB\xBF";
    report << "ОТЧЁТ О ЗАГРУЗКЕ ДАННЫХ\n";
    report << "Файл: " << context.file_name << "\n";
    report << "Тип данных: " << kind << "\n";
    report << "Начало: " << started_at << "\n";
    report << "Окончание: " << finished_at << "\n\n";
    report << "Всего записей: " << context.stats.total << "\n";
    report << "Принято без изменений: " << (context.stats.accepted - context.stats.fixed) << "\n";
    report << "Принято после исправления: " << context.stats.fixed << "\n";
    report << "Отклонено: " << context.stats.rejected << "\n\n";

    report << "ИСПРАВЛЕНИЯ (" << context.fixes.size() << "):\n";
    for (const auto& note : context.fixes)
    {
        report << "  строка " << note.row << ", столбец " << note.column << ": " << note.note << "\n";
    }
    report << "\n";

    report << "ПРИЧИНЫ ОТКЛОНЕНИЯ (" << context.rejects.size() << "):\n";
    for (const auto& item : context.rejects)
    {
        report << "  строка " << item.row << ", столбец " << item.column << ": " << item.reason;
        if (!item.raw.empty())
        {
            report << " [данные: " << item.raw << "]";
        }
        report << "\n";
    }
    report << "\n";

    report << "ПРИМЕЧАНИЯ:\n";
    for (const auto& note : context.notes)
    {
        report << "  " << note << "\n";
    }
    report.close();
    if (!report.good())
    {
        return false;
    }

    std::ofstream rejected(rejects_path.c_str(), std::ios::binary);
    if (!rejected.good())
    {
        return false;
    }
    rejected << "\xEF\xBB\xBF";
    rejected << "Файл;Строка;Столбец;Причина;Исходные данные\n";
    for (const auto& item : context.rejects)
    {
        rejected << csv_escape(item.file) << ";" << item.row << ";" << csv_escape(item.column) << ";"
                 << csv_escape(item.reason) << ";" << csv_escape(item.raw) << "\n";
    }
    rejected.close();
    return rejected.good();
}

bool ensure_lookup_id(Db& db, const std::string& table, const std::string& id_column, const std::string& name_column,
                      const std::string& name, int& id, std::string& error)
{
    Params params;
    params.push_back(name);
    Rows rows;
    std::string select = "SELECT " + id_column + " FROM " + table + " WHERE " + name_column + " = ?";
    if (!db.query_params(select, params, rows, error))
    {
        return false;
    }
    if (!rows.empty())
    {
        id = std::atoi(rows[0][0].c_str());
        return true;
    }
    std::string insert = "INSERT INTO " + table + " (" + name_column + ") OUTPUT INSERTED." + id_column + " VALUES (?)";
    if (!db.query_params(insert, params, rows, error))
    {
        return false;
    }
    if (rows.empty())
    {
        error = "СУБД не вернула идентификатор новой записи справочника " + table + ".";
        return false;
    }
    id = std::atoi(rows[0][0].c_str());
    return true;
}
