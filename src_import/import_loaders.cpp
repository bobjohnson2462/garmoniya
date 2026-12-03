// Назначение: загрузчики данных заказчика по видам файлов.
// Автор: студент, 30.11.2026.

#include "import.h"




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




#include <map>

namespace
{
const char* kDefaultPassword = "client123";

int role_id(Db& db, const std::string& role, std::string& error)
{
    Params params;
    params.push_back(role);
    Rows rows;
    if (!db.query_params("SELECT id_role FROM role WHERE name = ?", params, rows, error))
    {
        return 0;
    }
    return rows.empty() ? 0 : std::atoi(rows[0][0].c_str());
}
} // namespace

bool import_users(ImportContext& context, const XlsxSheet& sheet, std::string& error)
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

    std::map<std::string, int> roles;
    std::map<std::string, std::string> seen;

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

        std::string role = clean_role(cell(row, 0));
        if (role.empty())
        {
            context.reject(row_no, "A", "неизвестная роль", raw);
            continue;
        }
        std::string full_name = collapse_spaces(cell(row, 1));
        if (full_name.empty())
        {
            context.reject(row_no, "B", "пустое ФИО", raw);
            continue;
        }
        std::string login = trim(cell(row, 2));
        if (login.empty())
        {
            context.reject(row_no, "C", "пустой логин", raw);
            continue;
        }
        std::string password = trim(cell(row, 3));

        std::string phone_raw = trim(cell(row, 4));
        std::string phone = clean_phone(phone_raw);
        if (!phone_raw.empty() && phone.empty())
        {
            context.reject(row_no, "E", "телефон не удалось привести к формату +7XXXXXXXXXX", raw);
            continue;
        }
        std::string phone_norm = phone.empty() ? std::string() : phone.substr(1);

        std::string email_raw = trim(cell(row, 5));
        std::string email = clean_email(email_raw);
        if (!email_raw.empty() && email.empty())
        {
            context.fix(row_no, "F", "некорректный email удалён");
            changed = true;
        }

        std::string gender_raw = trim(cell(row, 6));
        std::string gender = clean_gender(gender_raw);
        if (!gender_raw.empty() && gender.empty())
        {
            context.fix(row_no, "G", "неизвестный пол удалён");
            changed = true;
        }

        std::string birth_raw = trim(cell(row, 7));
        std::string birth;
        if (!birth_raw.empty() && !parse_date_any(birth_raw, birth))
        {
            context.reject(row_no, "H", "некорректная дата рождения", raw);
            continue;
        }

        std::string login_key = utf8_lower(login);
        if (seen.find(login_key) != seen.end())
        {
            context.reject(row_no, "C", "дубликат логина в файле", raw);
            continue;
        }
        seen[login_key] = full_name;

        if (roles.find(role) == roles.end())
        {
            int id = role_id(db, role, error);
            if (id == 0)
            {
                if (error.empty())
                {
                    error = "В таблице role нет роли " + role + ".";
                }
                db.rollback(error);
                return false;
            }
            roles[role] = id;
        }
        int id_role = roles[role];

        Params key;
        key.push_back(login);
        Rows existing;
        if (!db.query_params("SELECT id_user, id_role, full_name, phone_norm, email_norm, gender, "
                             "CONVERT(varchar(10), birth_date, 23) FROM app_user WHERE login = ?",
                             key, existing, error))
        {
            db.rollback(error);
            return false;
        }

        bool need_password = false;
        if (password.empty())
        {
            password = kDefaultPassword;
            need_password = existing.empty();
            if (!need_password)
            {
                password.clear();
            }
            if (need_password)
            {
                context.fix(row_no, "D", "пустой пароль заменён на client123");
                changed = true;
            }
        }

        if (existing.empty())
        {
            PasswordHash hash;
            if (!make_password_hash(password, hash))
            {
                error = "Не удалось вычислить хэш пароля.";
                db.rollback(error);
                return false;
            }
            Params insert;
            insert.push_back(std::to_string(id_role));
            insert.push_back(full_name);
            insert.push_back(login);
            insert.push_back(hash.salt_hex);
            insert.push_back(hash.hash_hex);
            insert.push_back(phone.empty() ? Param() : Param(phone));
            insert.push_back(phone_norm.empty() ? Param() : Param(phone_norm));
            insert.push_back(email.empty() ? Param() : Param(email));
            insert.push_back(email.empty() ? Param() : Param(email));
            insert.push_back(gender.empty() ? Param() : Param(gender));
            insert.push_back(birth.empty() ? Param() : Param(birth));
            if (!db.exec_params("INSERT INTO app_user (id_role, full_name, login, password_salt, password_hash, "
                                "phone, phone_norm, email, email_norm, gender, birth_date) "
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
        bool same = current[1] == std::to_string(id_role) && current[2] == full_name && current[3] == phone_norm &&
                    current[4] == email && current[5] == gender && current[6] == birth;
        if (same)
        {
            context.accept(changed);
            continue;
        }
        Params update;
        update.push_back(std::to_string(id_role));
        update.push_back(full_name);
        update.push_back(phone.empty() ? Param() : Param(phone));
        update.push_back(phone_norm.empty() ? Param() : Param(phone_norm));
        update.push_back(email.empty() ? Param() : Param(email));
        update.push_back(email.empty() ? Param() : Param(email));
        update.push_back(gender.empty() ? Param() : Param(gender));
        update.push_back(birth.empty() ? Param() : Param(birth));
        update.push_back(current[0]);
        if (!db.exec_params("UPDATE app_user SET id_role = ?, full_name = ?, phone = ?, phone_norm = ?, email = ?, "
                            "email_norm = ?, gender = ?, birth_date = ? WHERE id_user = ?",
                            update, error))
        {
            db.rollback(error);
            return false;
        }
        context.fix(row_no, "C", "пользователь уже есть в БД, контактные данные обновлены");
        context.accept(true);
    }

    return db.commit(error);
}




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




#include <map>
#include <set>

namespace
{
struct ItemInfo
{
    int id = 0;
    long long price_cents = 0;
    int discount = 0;
};

std::string digits_only(const std::string& text)
{
    std::string result;
    for (char ch : text)
    {
        if (ch >= '0' && ch <= '9')
        {
            result += ch;
        }
    }
    return result;
}

// Адрес в заказе может быть записан без индекса: сравниваем по окончанию строки.
int find_by_address(const std::map<std::string, int>& addresses, const std::string& address)
{
    std::string key = norm_address(address);
    auto exact = addresses.find(key);
    if (exact != addresses.end())
    {
        return exact->second;
    }
    if (key.empty())
    {
        return 0;
    }
    for (const auto& pair : addresses)
    {
        const std::string& stored = pair.first;
        if (stored.size() <= key.size())
        {
            continue;
        }
        size_t offset = stored.size() - key.size();
        if (stored[offset - 1] == ' ' && stored.compare(offset, key.size(), key) == 0)
        {
            return pair.second;
        }
    }
    return 0;
}
} // namespace

bool import_orders(ImportContext& context, const XlsxSheet& sheet, std::string& error)
{
    Db& db = context.db;
    if (sheet.rows.size() < 2)
    {
        error = "Файл не содержит строк данных.";
        return false;
    }

    std::map<std::string, ItemInfo> items;
    std::map<std::string, int> pickup_by_address;
    std::map<int, int> pickup_by_number;
    std::map<std::string, int> users;
    std::map<std::string, int> statuses;

    Rows rows;
    if (!db.query("SELECT article, id_item, price, discount_percent FROM item", rows, error))
    {
        return false;
    }
    for (const auto& row : rows)
    {
        ItemInfo info;
        info.id = std::atoi(row[1].c_str());
        info.price_cents = money_from_sql(row[2]);
        info.discount = percent_from_sql(row[3]);
        items[clean_article(row[0])] = info;
    }

    if (!db.query("SELECT id_pickup_point, address, ISNULL(import_no, 0) FROM pickup_point", rows, error))
    {
        return false;
    }
    for (const auto& row : rows)
    {
        int id = std::atoi(row[0].c_str());
        pickup_by_address[norm_address(row[1])] = id;
        int import_no = std::atoi(row[2].c_str());
        if (import_no > 0)
        {
            pickup_by_number[import_no] = id;
        }
    }

    if (!db.query("SELECT id_user, full_name FROM app_user", rows, error))
    {
        return false;
    }
    for (const auto& row : rows)
    {
        users[norm_name(row[1])] = std::atoi(row[0].c_str());
    }

    if (!db.query("SELECT id_order_status, name FROM order_status", rows, error))
    {
        return false;
    }
    for (const auto& row : rows)
    {
        statuses[utf8_lower(row[1])] = std::atoi(row[0].c_str());
    }

    if (!db.begin(error))
    {
        return false;
    }

    std::set<std::string> seen_numbers;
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

        std::string number = clean_order_number(cell(row, 0));
        if (number.empty())
        {
            context.reject(row_no, "A", "пустой номер заказа", raw);
            continue;
        }
        if (seen_numbers.find(number) != seen_numbers.end())
        {
            context.reject(row_no, "A", "повтор номера заказа в файле", raw);
            continue;
        }
        seen_numbers.insert(number);

        Params key;
        key.push_back(number);
        Rows found;
        if (!db.query_params("SELECT COUNT(*) FROM shop_order WHERE order_number = ?", key, found, error))
        {
            db.rollback(error);
            return false;
        }
        if (!found.empty() && std::atoi(found[0][0].c_str()) > 0)
        {
            context.accept(false);
            continue;
        }

        std::string order_date;
        if (!parse_date_any(cell(row, 2), order_date))
        {
            context.reject(row_no, "C", "некорректная дата заказа", raw);
            continue;
        }
        std::string delivery_raw = trim(cell(row, 3));
        std::string delivery_date;
        if (!delivery_raw.empty())
        {
            if (!parse_date_any(delivery_raw, delivery_date))
            {
                context.reject(row_no, "D", "некорректная дата доставки", raw);
                continue;
            }
            if (delivery_date < order_date)
            {
                context.reject(row_no, "D", "дата доставки раньше даты заказа", raw);
                continue;
            }
        }

        std::string pickup_raw = trim(cell(row, 4));
        int pickup_id = 0;
        if (!pickup_raw.empty() && digits_only(pickup_raw) == pickup_raw)
        {
            int number_value = std::atoi(pickup_raw.c_str());
            auto by_number = pickup_by_number.find(number_value);
            if (by_number != pickup_by_number.end())
            {
                pickup_id = by_number->second;
            }
        }
        if (pickup_id == 0 && !pickup_raw.empty())
        {
            pickup_id = find_by_address(pickup_by_address, pickup_raw);
        }
        if (pickup_id == 0)
        {
            context.reject(row_no, "E", "пункт выдачи не найден в справочнике", raw);
            continue;
        }

        std::string customer_key = norm_name(cell(row, 5));
        if (customer_key.empty())
        {
            context.reject(row_no, "F", "не указан клиент", raw);
            continue;
        }
        auto customer = users.find(customer_key);
        if (customer == users.end())
        {
            context.reject(row_no, "F", "клиент не найден среди пользователей", raw);
            continue;
        }

        std::string code = digits_only(cell(row, 6));
        if (code.empty())
        {
            code = random_code(3);
            context.fix(row_no, "G", "код получения не указан, сгенерирован");
            changed = true;
        }
        if (code.size() > 10)
        {
            code = code.substr(0, 10);
            context.fix(row_no, "G", "код получения обрезан до 10 цифр");
            changed = true;
        }

        std::string status_key = utf8_lower(trim(cell(row, 7)));
        auto status = statuses.find(status_key);
        if (status == statuses.end())
        {
            context.reject(row_no, "H", "неизвестный статус заказа", raw);
            continue;
        }

        std::vector<std::pair<std::string, int>> composition;
        if (!parse_composition(cell(row, 1), composition))
        {
            context.reject(row_no, "B", "состав заказа не распознан", raw);
            continue;
        }
        bool bad_line = false;
        std::string bad_article;
        long long total = 0;
        for (const auto& line : composition)
        {
            auto item = items.find(clean_article(line.first));
            if (item == items.end())
            {
                bad_line = true;
                bad_article = line.first;
                break;
            }
            if (line.second <= 0)
            {
                bad_line = true;
                bad_article = line.first + " (количество " + std::to_string(line.second) + ")";
                break;
            }
            total += final_price(item->second.price_cents, item->second.discount) * line.second;
        }
        if (bad_line)
        {
            context.reject(row_no, "B", "недопустимая позиция состава: " + bad_article, raw);
            continue;
        }

        Params insert;
        insert.push_back(number);
        insert.push_back(std::to_string(status->second));
        insert.push_back(std::to_string(pickup_id));
        insert.push_back(std::to_string(customer->second));
        insert.push_back(order_date);
        insert.push_back(delivery_date.empty() ? Param() : Param(delivery_date));
        insert.push_back(code);
        insert.push_back(money_to_sql(total));
        Rows created;
        if (!db.query_params("INSERT INTO shop_order (order_number, id_order_status, id_pickup_point, id_customer, "
                             "order_date, delivery_date, pickup_code, total_amount) "
                             "OUTPUT INSERTED.id_order VALUES (?, ?, ?, ?, ?, ?, ?, ?)",
                             insert, created, error))
        {
            db.rollback(error);
            return false;
        }
        int order_id = created.empty() ? 0 : std::atoi(created[0][0].c_str());
        if (order_id == 0)
        {
            error = "СУБД не вернула идентификатор заказа.";
            db.rollback(error);
            return false;
        }

        for (const auto& line : composition)
        {
            const ItemInfo& item = items[clean_article(line.first)];
            Params line_params;
            line_params.push_back(std::to_string(order_id));
            line_params.push_back(std::to_string(item.id));
            line_params.push_back(std::to_string(line.second));
            line_params.push_back(money_to_sql(item.price_cents));
            line_params.push_back(percent_to_sql(item.discount));
            if (!db.exec_params("INSERT INTO order_item (id_order, id_item, quantity, unit_price, discount_percent) "
                                "VALUES (?, ?, ?, ?, ?)",
                                line_params, error))
            {
                db.rollback(error);
                return false;
            }
        }
        context.accept(changed);
    }

    return db.commit(error);
}




#include <set>

bool import_devices(ImportContext& context, const XlsxSheet& sheet, std::string& error)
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

        std::string event_time;
        if (!parse_datetime_any(cell(row, 0), event_time))
        {
            context.reject(row_no, "A", "некорректные дата и время события", raw);
            continue;
        }
        std::string device = clean_device(cell(row, 1));
        if (device.empty())
        {
            context.reject(row_no, "B", "пустое имя устройства", raw);
            continue;
        }
        std::string event = clean_event(cell(row, 2));
        if (event.empty())
        {
            context.reject(row_no, "C", "неизвестное событие", raw);
            continue;
        }

        std::string unit = utf8_lower(trim(cell(row, 4)));
        std::string value_raw = trim(cell(row, 3));
        Param tone;
        Param volume;
        if (unit.find("%") != std::string::npos)
        {
            int percent = 0;
            if (parse_int_any(value_raw, percent))
            {
                if (percent < 0 || percent > 100)
                {
                    percent = percent < 0 ? 0 : 100;
                    context.fix(row_no, "D", "громкость вне диапазона 0..100 ограничена");
                    changed = true;
                }
                volume = std::to_string(percent);
            }
            else if (!value_raw.empty())
            {
                context.fix(row_no, "D", "некорректная громкость «" + value_raw + "» заменена на пустое значение");
                changed = true;
            }
        }
        else if (unit.find("гц") != std::string::npos || unit.find("hz") != std::string::npos)
        {
            int hz = 0;
            if (parse_tone_hz(value_raw, hz))
            {
                tone = std::to_string(hz);
            }
            else if (!value_raw.empty())
            {
                context.fix(row_no, "D", "некорректная частота «" + value_raw + "» заменена на пустое значение");
                changed = true;
            }
        }

        std::string comment = collapse_spaces(cell(row, 5));
        int duration = extract_duration_ms(comment);

        std::string key = event_time + "|" + device + "|" + event;
        if (seen_in_file.find(key) != seen_in_file.end())
        {
            context.reject(row_no, "A", "повтор события в файле (строка пропущена)", raw);
            continue;
        }
        seen_in_file.insert(key);

        Params check;
        check.push_back(event_time);
        check.push_back(device);
        check.push_back(event);
        Rows found;
        if (!db.query_params("SELECT COUNT(*) FROM device_event WHERE event_time = ? AND device_name = ? AND "
                             "event_name = ?",
                             check, found, error))
        {
            db.rollback(error);
            return false;
        }
        if (!found.empty() && std::atoi(found[0][0].c_str()) > 0)
        {
            context.accept(false);
            continue;
        }

        Params insert;
        insert.push_back(event_time);
        insert.push_back(device);
        insert.push_back(event);
        insert.push_back(tone);
        insert.push_back(duration > 0 ? Param(std::to_string(duration)) : Param());
        insert.push_back(volume);
        insert.push_back(comment.empty() ? Param() : Param(comment));
        insert.push_back("импорт");
        if (!db.exec_params("INSERT INTO device_event (event_time, device_name, event_name, tone_hz, duration_ms, "
                            "volume_percent, message, source) VALUES (?, ?, ?, ?, ?, ?, ?, ?)",
                            insert, error))
        {
            db.rollback(error);
            return false;
        }
        context.accept(changed);
    }

    return db.commit(error);
}
