// Назначение: загрузка справочников и выбор значения в консоли.
// Автор: студент, 30.11.2026.

#include "refs.h"

#include "ui.h"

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
