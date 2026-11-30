// Назначение: загрузка позиций каталога из Items_import.xlsx.
// Автор: студент, 30.11.2026.

#include "import_loaders.h"

#include "import_rules.h"
#include "money.h"
#include "text.h"

#include <filesystem>
#include <map>

namespace fs = std::filesystem;

namespace
{
std::string lower_file_name(const std::string& path)
{
    std::string name = path;
    for (char& ch : name)
    {
        if (ch == '\\')
        {
            ch = '/';
        }
    }
    size_t slash = name.find_last_of('/');
    if (slash != std::string::npos)
    {
        name = name.substr(slash + 1);
    }
    return utf8_lower(trim(name));
}
} // namespace

bool import_items(ImportContext& context, const XlsxSheet& sheet, std::string& error)
{
    Db& db = context.db;
    if (sheet.rows.size() < 2)
    {
        error = "Файл не содержит строк данных.";
        return false;
    }

    std::map<std::string, std::string> image_files;
    std::error_code ec;
    fs::path images_dir = fs::u8path(context.config.path(context.config.image_dir));
    if (fs::exists(images_dir, ec))
    {
        for (const auto& entry : fs::directory_iterator(images_dir, ec))
        {
            if (entry.is_regular_file(ec))
            {
                std::string name = entry.path().filename().u8string();
                image_files[utf8_lower(name)] = name;
            }
        }
    }

    std::map<std::string, int> categories;
    std::map<std::string, int> manufacturers;
    std::map<std::string, int> suppliers;
    std::map<std::string, int> units;
    std::map<std::string, std::string> seen;

    if (!db.begin(error))
    {
        return false;
    }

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

        std::string article = clean_article(cell(row, 0));
        if (article.empty())
        {
            context.reject(row_no, "A", "пустой артикул", raw);
            continue;
        }
        std::string name = collapse_spaces(cell(row, 1));
        if (name.empty())
        {
            context.reject(row_no, "B", "пустое наименование", raw);
            continue;
        }
        std::string category_name = collapse_spaces(cell(row, 2));
        if (category_name.empty())
        {
            context.reject(row_no, "C", "пустая категория", raw);
            continue;
        }
        std::string description = collapse_spaces(cell(row, 3));
        std::string manufacturer_name = collapse_spaces(cell(row, 4));
        if (manufacturer_name.empty())
        {
            manufacturer_name = "Не указан";
            context.fix(row_no, "E", "производитель не указан, подставлено «Не указан»");
            changed = true;
        }
        std::string supplier_name = collapse_spaces(cell(row, 5));
        if (supplier_name.empty())
        {
            supplier_name = "Не указан";
            context.fix(row_no, "F", "поставщик не указан, подставлено «Не указан»");
            changed = true;
        }
        std::string unit_name = collapse_spaces(cell(row, 7));
        if (unit_name.empty())
        {
            unit_name = "шт.";
            context.fix(row_no, "H", "единица измерения не указана, подставлено «шт.»");
            changed = true;
        }

        long long price_cents = 0;
        if (!parse_rub(cell(row, 6), price_cents) || price_cents < 0)
        {
            context.reject(row_no, "G", "цена отсутствует, не число или отрицательна", raw);
            continue;
        }

        std::string stock_raw = trim(cell(row, 8));
        int stock = 0;
        if (stock_raw.empty())
        {
            stock = 0;
        }
        else if (utf8_lower(stock_raw).find("нет") != std::string::npos)
        {
            stock = 0;
            context.fix(row_no, "I", "«нет в наличии» заменено на 0");
            changed = true;
        }
        else if (!parse_int_any(stock_raw, stock))
        {
            context.reject(row_no, "I", "остаток не является целым числом", raw);
            continue;
        }
        else if (stock < 0)
        {
            stock = 0;
            context.fix(row_no, "I", "отрицательный остаток заменён на 0");
            changed = true;
        }

        std::string discount_raw = trim(cell(row, 9));
        int discount = 0;
        if (!discount_raw.empty())
        {
            bool clamped = false;
            if (!parse_percent_any(discount_raw, discount, clamped))
            {
                context.reject(row_no, "J", "скидка не является числом", raw);
                continue;
            }
            if (clamped)
            {
                context.fix(row_no, "J", "скидка вне диапазона 0..100 ограничена");
                changed = true;
            }
        }

        std::string image_path;
        std::string photo_raw = trim(cell(row, 10));
        if (!photo_raw.empty())
        {
            std::string base = lower_file_name(photo_raw);
            auto found = image_files.find(base);
            if (found != image_files.end())
            {
                image_path = found->second;
            }
            else
            {
                context.fix(row_no, "K", "файл изображения не найден, поле очищено");
                changed = true;
            }
        }

        std::string fingerprint = name + "|" + category_name + "|" + manufacturer_name + "|" + supplier_name + "|" +
                                  std::to_string(price_cents) + "|" + unit_name + "|" + std::to_string(stock) + "|" +
                                  std::to_string(discount);
        auto duplicate = seen.find(article);
        if (duplicate != seen.end())
        {
            bool same = duplicate->second == fingerprint;
            context.reject(row_no, "A", same ? "повтор артикула с теми же данными (строка пропущена)"
                                             : "дубликат артикула с отличающимися данными",
                           raw);
            continue;
        }
        seen[article] = fingerprint;

        int category_id = 0;
        int manufacturer_id = 0;
        int supplier_id = 0;
        int unit_id = 0;
        if (categories.find(category_name) == categories.end())
        {
            if (!ensure_lookup_id(db, "category", "id_category", "name", category_name, category_id, error))
            {
                db.rollback(error);
                return false;
            }
            categories[category_name] = category_id;
        }
        else
        {
            category_id = categories[category_name];
        }
        if (manufacturers.find(manufacturer_name) == manufacturers.end())
        {
            if (!ensure_lookup_id(db, "manufacturer", "id_manufacturer", "name", manufacturer_name, manufacturer_id,
                                  error))
            {
                db.rollback(error);
                return false;
            }
            manufacturers[manufacturer_name] = manufacturer_id;
        }
        else
        {
            manufacturer_id = manufacturers[manufacturer_name];
        }
        if (suppliers.find(supplier_name) == suppliers.end())
        {
            if (!ensure_lookup_id(db, "supplier", "id_supplier", "name", supplier_name, supplier_id, error))
            {
                db.rollback(error);
                return false;
            }
            suppliers[supplier_name] = supplier_id;
        }
        else
        {
            supplier_id = suppliers[supplier_name];
        }
        if (units.find(unit_name) == units.end())
        {
            if (!ensure_lookup_id(db, "unit", "id_unit", "name", unit_name, unit_id, error))
            {
                db.rollback(error);
                return false;
            }
            units[unit_name] = unit_id;
        }
        else
        {
            unit_id = units[unit_name];
        }

        Params key;
        key.push_back(article);
        Rows existing;
        if (!db.query_params("SELECT id_item, name, id_category, id_manufacturer, id_supplier, price, id_unit, "
                             "stock_qty, discount_percent, image_path FROM item WHERE article = ?",
                             key, existing, error))
        {
            db.rollback(error);
            return false;
        }

        if (existing.empty())
        {
            Params insert;
            insert.push_back(article);
            insert.push_back(std::to_string(category_id));
            insert.push_back(name);
            insert.push_back(description.empty() ? Param() : Param(description));
            insert.push_back(std::to_string(manufacturer_id));
            insert.push_back(std::to_string(supplier_id));
            insert.push_back(money_to_sql(price_cents));
            insert.push_back(std::to_string(unit_id));
            insert.push_back(std::to_string(stock));
            insert.push_back(percent_to_sql(discount));
            insert.push_back(image_path.empty() ? Param() : Param(image_path));
            if (!db.exec_params("INSERT INTO item (article, id_category, name, description, id_manufacturer, "
                                "id_supplier, price, id_unit, stock_qty, discount_percent, image_path) "
                                "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)",
                                insert, error))
            {
                db.rollback(error);
                return false;
            }
            context.accept(changed);
            continue;
        }

        const std::vector<std::string>& current = existing[0];
        bool same = current[1] == name && current[2] == std::to_string(category_id) &&
                    current[3] == std::to_string(manufacturer_id) && current[4] == std::to_string(supplier_id) &&
                    money_from_sql(current[5]) == price_cents && current[6] == std::to_string(unit_id) &&
                    std::atoi(current[7].c_str()) == stock && percent_from_sql(current[8]) == discount &&
                    current[9] == image_path;
        if (same)
        {
            context.accept(changed);
            continue;
        }

        Params update;
        update.push_back(std::to_string(category_id));
        update.push_back(name);
        update.push_back(description.empty() ? Param() : Param(description));
        update.push_back(std::to_string(manufacturer_id));
        update.push_back(std::to_string(supplier_id));
        update.push_back(money_to_sql(price_cents));
        update.push_back(std::to_string(unit_id));
        update.push_back(std::to_string(stock));
        update.push_back(percent_to_sql(discount));
        update.push_back(image_path.empty() ? Param() : Param(image_path));
        update.push_back(article);
        if (!db.exec_params("UPDATE item SET id_category = ?, name = ?, description = ?, id_manufacturer = ?, "
                            "id_supplier = ?, price = ?, id_unit = ?, stock_qty = ?, discount_percent = ?, "
                            "image_path = ?, row_version = row_version + 1 WHERE article = ?",
                            update, error))
        {
            db.rollback(error);
            return false;
        }
        context.fix(row_no, "A", "позиция уже есть в БД, данные обновлены");
        context.accept(true);
    }

    return db.commit(error);
}
