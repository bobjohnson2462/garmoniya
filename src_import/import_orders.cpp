// Назначение: загрузка заказов из Orders_import.xlsx.
// Автор: студент, 30.11.2026.

#include "import_loaders.h"

#include "import_rules.h"
#include "money.h"
#include "security.h"
#include "text.h"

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
