// Назначение: выборка каталога и справочники.
// Автор: студент, 30.11.2026.

#include "app.h"

#include <windows.h>
#include <iostream>




namespace
{
const char* kSelect =
    "SELECT i.id_item, i.article, i.id_category, c.name, i.name, ISNULL(i.description, N''), "
    "       i.id_manufacturer, m.name, i.id_supplier, s.name, i.price, i.id_unit, u.name, i.stock_qty, "
    "       i.discount_percent, ISNULL(i.image_path, N'') "
    "FROM item i "
    "JOIN category c ON c.id_category = i.id_category "
    "JOIN manufacturer m ON m.id_manufacturer = i.id_manufacturer "
    "JOIN supplier s ON s.id_supplier = i.id_supplier "
    "JOIN unit u ON u.id_unit = i.id_unit";

std::string like_pattern(const std::string& word)
{
    std::string result = "%";
    for (char ch : word)
    {
        if (ch == '\\' || ch == '%' || ch == '_' || ch == '[')
        {
            result += '\\';
        }
        result += ch;
    }
    result += "%";
    return result;
}

void append_search(std::string& where, Params& params, const std::string& search)
{
    std::vector<std::string> words = split_words(search);
    int used = 0;
    for (const auto& word : words)
    {
        if (used >= 8)
        {
            break;
        }
        std::string part = word.size() > 40 ? word.substr(0, 40) : word;
        where += " AND (i.name LIKE ? ESCAPE '\\' OR c.name LIKE ? ESCAPE '\\' OR "
                 "ISNULL(i.description, N'') LIKE ? ESCAPE '\\' OR m.name LIKE ? ESCAPE '\\' OR "
                 "s.name LIKE ? ESCAPE '\\' OR u.name LIKE ? ESCAPE '\\')";
        std::string pattern = like_pattern(part);
        for (int index = 0; index < 6; ++index)
        {
            params.push_back(pattern);
        }
        ++used;
    }
}

void append_filters(std::string& where, Params& params, const CatalogFilter& filter)
{
    append_search(where, params, filter.search);
    if (filter.supplier_id > 0)
    {
        where += " AND i.id_supplier = ?";
        params.push_back(std::to_string(filter.supplier_id));
    }
    if (filter.discount_mode == 1)
    {
        where += " AND i.discount_percent > 0";
    }
    else if (filter.discount_mode == 2)
    {
        where += " AND i.discount_percent > 25";
    }
}

std::string order_clause(int sort_mode)
{
    switch (sort_mode)
    {
    case 1:
        return "ORDER BY i.stock_qty ASC, i.article";
    case 2:
        return "ORDER BY i.stock_qty DESC, i.article";
    case 3:
        return "ORDER BY i.discount_percent ASC, i.article";
    case 4:
        return "ORDER BY i.discount_percent DESC, i.article";
    default:
        return "ORDER BY i.article ASC";
    }
}
} // namespace

Item item_from_row(const std::vector<std::string>& row)
{
    Item item;
    item.id = std::stoi(row[0]);
    item.article = row[1];
    item.category_id = std::stoi(row[2]);
    item.category = row[3];
    item.name = row[4];
    item.description = row[5];
    item.manufacturer_id = std::stoi(row[6]);
    item.manufacturer = row[7];
    item.supplier_id = std::stoi(row[8]);
    item.supplier = row[9];
    item.price_cents = money_from_sql(row[10]);
    item.unit_id = std::stoi(row[11]);
    item.unit = row[12];
    item.stock_qty = std::stoi(row[13]);
    item.discount_hundredths = percent_from_sql(row[14]);
    item.image_path = row[15];
    return item;
}

bool load_items(Db& db, const CatalogFilter& filter, std::vector<Item>& items, int& total, std::string& error)
{
    std::string where = " WHERE 1 = 1";
    Params params;
    append_filters(where, params, filter);

    std::string count_sql = std::string("SELECT COUNT(*) FROM item i "
                                        "JOIN category c ON c.id_category = i.id_category "
                                        "JOIN manufacturer m ON m.id_manufacturer = i.id_manufacturer "
                                        "JOIN supplier s ON s.id_supplier = i.id_supplier "
                                        "JOIN unit u ON u.id_unit = i.id_unit") +
                            where;
    Rows count_rows;
    if (!db.query_params(count_sql, params, count_rows, error))
    {
        return false;
    }
    total = count_rows.empty() ? 0 : std::stoi(count_rows[0][0]);

    std::string sql = std::string(kSelect) + where + " " + order_clause(filter.sort_mode) + " OFFSET " +
                      std::to_string(filter.offset) + " ROWS FETCH NEXT " + std::to_string(filter.limit) + " ROWS ONLY";
    Rows rows;
    if (!db.query_params(sql, params, rows, error))
    {
        return false;
    }
    items.clear();
    for (const auto& row : rows)
    {
        items.push_back(item_from_row(row));
    }
    return true;
}

bool item_load(Db& db, int item_id, Item& item, std::string& error)
{
    Params params;
    params.push_back(std::to_string(item_id));
    Rows rows;
    if (!db.query_params(std::string(kSelect) + " WHERE i.id_item = ?", params, rows, error))
    {
        return false;
    }
    if (rows.empty())
    {
        error = "Позиция не найдена.";
        return false;
    }
    item = item_from_row(rows[0]);
    return true;
}

bool item_load_by_article(Db& db, const std::string& article, Item& item, std::string& error)
{
    Params params;
    params.push_back(article);
    Rows rows;
    if (!db.query_params(std::string(kSelect) + " WHERE i.article = ?", params, rows, error))
    {
        return false;
    }
    if (rows.empty())
    {
        error = "Позиция с артикулом " + article + " не найдена.";
        return false;
    }
    item = item_from_row(rows[0]);
    return true;
}




#include <iostream>

bool load_refs(Db& db, const std::string& sql, std::vector<RefItem>& items, std::string& error)
{
    Rows rows;
    if (!db.query(sql, rows, error))
    {
        return false;
    }
    items.clear();
    for (const auto& row : rows)
    {
        RefItem ref;
        ref.id = std::stoi(row[0]);
        ref.name = row[1];
        items.push_back(ref);
    }
    return true;
}

bool load_categories(Db& db, std::vector<RefItem>& items, std::string& error)
{
    return load_refs(db, "SELECT id_category, name FROM category ORDER BY name", items, error);
}

bool load_manufacturers(Db& db, std::vector<RefItem>& items, std::string& error)
{
    return load_refs(db, "SELECT id_manufacturer, name FROM manufacturer ORDER BY name", items, error);
}

bool load_suppliers(Db& db, std::vector<RefItem>& items, std::string& error)
{
    return load_refs(db, "SELECT id_supplier, name FROM supplier ORDER BY name", items, error);
}

bool load_units(Db& db, std::vector<RefItem>& items, std::string& error)
{
    return load_refs(db, "SELECT id_unit, name FROM unit ORDER BY id_unit", items, error);
}

bool load_statuses(Db& db, std::vector<RefItem>& items, std::string& error)
{
    return load_refs(db, "SELECT id_order_status, name FROM order_status ORDER BY id_order_status", items, error);
}

bool load_pickup_points(Db& db, std::vector<RefItem>& items, std::string& error)
{
    return load_refs(db, "SELECT id_pickup_point, address FROM pickup_point ORDER BY address", items, error);
}

bool load_clients(Db& db, std::vector<RefItem>& items, std::string& error)
{
    return load_refs(db,
                     "SELECT u.id_user, u.full_name FROM app_user u JOIN role r ON r.id_role = u.id_role "
                     "WHERE r.name = N'client' ORDER BY u.full_name",
                     items, error);
}

void print_refs(const std::vector<RefItem>& items, const std::string& title)
{
    std::cout << "  " << title << "\n";
    for (size_t index = 0; index < items.size(); ++index)
    {
        std::cout << "    " << (index + 1) << ") " << items[index].name << "\n";
    }
}

int choose_ref(const std::vector<RefItem>& items, const std::string& title, bool allow_zero,
               const std::string& zero_label)
{
    if (items.empty())
    {
        print_warn("Справочник пуст.");
        return 0;
    }
    if (allow_zero)
    {
        std::cout << "  " << title << "\n";
        std::cout << "    0) " << zero_label << "\n";
        for (size_t index = 0; index < items.size(); ++index)
        {
            std::cout << "    " << (index + 1) << ") " << items[index].name << "\n";
        }
    }
    else
    {
        print_refs(items, title);
    }
    int min_value = allow_zero ? 0 : 1;
    int choice = read_int("  Номер: ", min_value, static_cast<int>(items.size()));
    if (choice <= 0)
    {
        return 0;
    }
    return items[static_cast<size_t>(choice - 1)].id;
}
