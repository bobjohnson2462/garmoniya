// Назначение: загрузка пунктов выдачи из Pickup_points_import.xlsx.
// Автор: студент, 30.11.2026.

#include "import_loaders.h"

#include "import_rules.h"
#include "text.h"

#include <map>
#include <set>

namespace
{
struct PointInfo
{
    int id = 0;
    std::string work_hours;
    std::string phone;
    int import_no = 0;
};
} // namespace

bool import_pickup_points(ImportContext& context, const XlsxSheet& sheet, std::string& error)
{
    Db& db = context.db;
    if (sheet.rows.size() < 2)
    {
        error = "Файл не содержит строк данных.";
        return false;
    }
    if (!db.begin(error))
    {
        return false;
    }

    Rows old_rows;
    if (!db.query("SELECT id_pickup_point, address FROM pickup_point WHERE address_norm IS NULL OR address_norm = ''",
                  old_rows, error))
    {
        db.rollback(error);
        return false;
    }
    for (const auto& old : old_rows)
    {
        Params update;
        update.push_back(norm_address(old[1]));
        update.push_back(old[0]);
        if (!db.exec_params("UPDATE pickup_point SET address_norm = ? WHERE id_pickup_point = ?", update, error))
        {
            db.rollback(error);
            return false;
        }
    }

    std::map<std::string, PointInfo> known;
    int next_no = 1;
    Rows existing;
    if (!db.query("SELECT id_pickup_point, work_hours, phone, address_norm, ISNULL(import_no, 0) FROM pickup_point",
                  existing, error))
    {
        db.rollback(error);
        return false;
    }
    for (const auto& row : existing)
    {
        PointInfo info;
        info.id = std::atoi(row[0].c_str());
        info.work_hours = row[1];
        info.phone = row[2];
        info.import_no = std::atoi(row[4].c_str());
        if (info.import_no >= next_no)
        {
            next_no = info.import_no + 1;
        }
        if (!row[3].empty())
        {
            known[row[3]] = info;
        }
    }

    std::set<std::string> seen_in_file;
    for (size_t index = 1; index < sheet.rows.size(); ++index)
    {
        const std::vector<std::string>& row = sheet.rows[index];
        int row_no = static_cast<int>(index) + 1;
        std::string raw = join_row(row);
        if (raw.empty())
        {
            continue;
        }
        context.stats.total += 1;
        if (context.progress)
        {
            context.progress(context.stats.total, static_cast<int>(sheet.rows.size()) - 1);
        }
        bool changed = false;

        std::string address = collapse_spaces(cell(row, 0));
        if (address.empty())
        {
            context.reject(row_no, "A", "пустой адрес пункта выдачи", raw);
            continue;
        }
        std::string norm = norm_address(address);
        if (norm.empty())
        {
            context.reject(row_no, "A", "адрес не удалось нормализовать", raw);
            continue;
        }
        std::string hours = collapse_spaces(cell(row, 1));
        if (hours.empty())
        {
            hours = "не указано";
            context.fix(row_no, "B", "режим работы не указан");
            changed = true;
        }
        std::string phone_raw = trim(cell(row, 2));
        std::string phone = clean_phone(phone_raw);
        if (phone.empty())
        {
            phone = "не указан";
            context.fix(row_no, "C", "телефон отсутствует или некорректен");
            changed = true;
        }

        if (seen_in_file.find(norm) != seen_in_file.end())
        {
            context.reject(row_no, "A", "повтор адреса в файле (строка пропущена)", raw);
            continue;
        }
        seen_in_file.insert(norm);

        auto found = known.find(norm);
        if (found != known.end())
        {
            bool same = found->second.work_hours == hours && found->second.phone == phone;
            if (same)
            {
                context.accept(changed);
                continue;
            }
            Params update;
            update.push_back(hours);
            update.push_back(phone);
            update.push_back(std::to_string(found->second.id));
            if (!db.exec_params("UPDATE pickup_point SET work_hours = ?, phone = ? WHERE id_pickup_point = ?", update,
                                error))
            {
                db.rollback(error);
                return false;
            }
            context.fix(row_no, "A", "пункт выдачи уже есть в БД, данные обновлены");
            context.accept(true);
            continue;
        }

        Params insert;
        insert.push_back(address);
        insert.push_back(hours);
        insert.push_back(phone);
        insert.push_back(norm);
        insert.push_back(std::to_string(next_no));
        Rows created;
        if (!db.query_params("INSERT INTO pickup_point (address, work_hours, phone, address_norm, import_no) "
                             "OUTPUT INSERTED.id_pickup_point VALUES (?, ?, ?, ?, ?)",
                             insert, created, error))
        {
            db.rollback(error);
            return false;
        }
        PointInfo info;
        info.id = created.empty() ? 0 : std::atoi(created[0][0].c_str());
        info.work_hours = hours;
        info.phone = phone;
        info.import_no = next_no;
        known[norm] = info;
        next_no += 1;
        context.accept(changed);
    }

    return db.commit(error);
}
