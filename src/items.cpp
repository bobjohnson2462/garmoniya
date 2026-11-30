// Назначение: добавление, изменение и удаление позиций каталога.
// Автор: студент, 30.11.2026.

#include "items.h"

#include "catalog.h"
#include "journal.h"
#include "money.h"

namespace
{
Params item_values(const Item& item)
{
    Params params;
    params.push_back(item.article);
    params.push_back(std::to_string(item.category_id));
    params.push_back(item.name);
    params.push_back(item.description.empty() ? Param() : Param(item.description));
    params.push_back(std::to_string(item.manufacturer_id));
    params.push_back(std::to_string(item.supplier_id));
    params.push_back(money_to_sql(item.price_cents));
    params.push_back(std::to_string(item.unit_id));
    params.push_back(std::to_string(item.stock_qty));
    params.push_back(percent_to_sql(item.discount_hundredths));
    params.push_back(item.image_path.empty() ? Param() : Param(item.image_path));
    return params;
}

std::vector<DbStatement> item_insert_statements(const Item& item, bool with_id)
{
    std::vector<DbStatement> statements;
    Params values = item_values(item);
    std::string columns = "article, id_category, name, description, id_manufacturer, id_supplier, price, id_unit, "
                          "stock_qty, discount_percent, image_path";
    std::string marks = "?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?";
    if (with_id)
    {
        columns = "id_item, " + columns;
        marks = "?, " + marks;
        values.insert(values.begin(), std::to_string(item.id));
        statements.push_back({"SET IDENTITY_INSERT item ON", Params()});
    }
    DbStatement insert;
    insert.sql = "INSERT INTO item (" + columns + ") VALUES (" + marks + ")";
    insert.params = values;
    statements.push_back(insert);
    if (with_id)
    {
        statements.push_back({"SET IDENTITY_INSERT item OFF", Params()});
    }
    return statements;
}

DbStatement item_update_statement(const Item& item)
{
    DbStatement statement;
    statement.sql = "UPDATE item SET article = ?, id_category = ?, name = ?, description = ?, id_manufacturer = ?, "
                    "id_supplier = ?, price = ?, id_unit = ?, stock_qty = ?, discount_percent = ?, image_path = ? "
                    "WHERE id_item = ?";
    statement.params = item_values(item);
    statement.params.push_back(std::to_string(item.id));
    return statement;
}

DbStatement item_delete_statement(int item_id)
{
    return {"DELETE FROM item WHERE id_item = ?", Params{std::to_string(item_id)}};
}

std::vector<DbStatement> item_insert_cleanup(const Item& item)
{
    std::vector<DbStatement> statements;
    statements.push_back(item_delete_statement(item.id));
    return statements;
}
} // namespace

bool validate_item(const Item& item, std::string& error)
{
    if (item.article.empty() || item.article.size() > 20)
    {
        error = "Артикул обязателен и не длиннее 20 символов.";
        return false;
    }
    if (item.category_id <= 0 || item.manufacturer_id <= 0 || item.supplier_id <= 0 || item.unit_id <= 0)
    {
        error = "Выберите категорию, производителя, поставщика и единицу измерения.";
        return false;
    }
    if (item.name.empty() || item.name.size() > 150)
    {
        error = "Наименование обязательно и не длиннее 150 символов.";
        return false;
    }
    if (item.description.size() > 500)
    {
        error = "Описание не длиннее 500 символов.";
        return false;
    }
    if (item.price_cents < 0)
    {
        error = "Цена не может быть отрицательной.";
        return false;
    }
    if (item.stock_qty < 0)
    {
        error = "Количество на складе не может быть отрицательным.";
        return false;
    }
    if (item.discount_hundredths < 0 || item.discount_hundredths > 10000)
    {
        error = "Скидка должна быть от 0 до 100 %.";
        return false;
    }
    return true;
}

bool item_article_exists(Db& db, const std::string& article, int exclude_id, bool& exists, std::string& error)
{
    Params params;
    params.push_back(article);
    params.push_back(std::to_string(exclude_id));
    Rows rows;
    if (!db.query_params("SELECT COUNT(*) FROM item WHERE article = ? AND id_item <> ?", params, rows, error))
    {
        return false;
    }
    exists = std::stoi(rows[0][0]) > 0;
    return true;
}

bool item_create(Db& db, Item& item, int user_id, History& history, std::string& error)
{
    if (!validate_item(item, error))
    {
        return false;
    }
    bool exists = false;
    if (!item_article_exists(db, item.article, 0, exists, error))
    {
        return false;
    }
    if (exists)
    {
        error = "Артикул " + item.article + " уже используется.";
        return false;
    }

    Params params = item_values(item);
    Rows rows;
    const char* sql =
        "INSERT INTO item (article, id_category, name, description, id_manufacturer, id_supplier, price, id_unit, "
        "stock_qty, discount_percent, image_path) OUTPUT INSERTED.id_item VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)";
    if (!db.query_params(sql, params, rows, error))
    {
        return false;
    }
    item.id = std::stoi(rows[0][0]);

    DbCommand command;
    command.title = "Добавление позиции " + item.article;
    command.undo = item_insert_cleanup(item);
    command.redo = item_insert_statements(item, true);
    history.remember(command);
    journal_add(db, user_id, "Добавление", "Позиция", item.article, item.name);
    return true;
}

bool item_update(Db& db, const Item& original, const Item& updated, const FileRestore& image_restore,
                 int user_id, History& history, std::string& error)
{
    if (!validate_item(updated, error))
    {
        return false;
    }
    bool exists = false;
    if (!item_article_exists(db, updated.article, original.id, exists, error))
    {
        return false;
    }
    if (exists)
    {
        error = "Артикул " + updated.article + " уже используется.";
        return false;
    }

    std::vector<DbStatement> statements;
    statements.push_back(item_update_statement(updated));
    if (!run_statements(db, statements, error))
    {
        return false;
    }

    DbCommand command;
    command.title = "Изменение позиции " + updated.article;
    command.undo.push_back(item_update_statement(original));
    command.redo.push_back(item_update_statement(updated));
    command.undo_file = image_restore;
    history.remember(command);
    journal_add(db, user_id, "Редактирование", "Позиция", updated.article, updated.name);
    return true;
}

bool item_delete(Db& db, int item_id, int user_id, History& history, std::string& error)
{
    Item item;
    if (!item_load(db, item_id, item, error))
    {
        return false;
    }

    Params params;
    params.push_back(std::to_string(item_id));
    Rows rows;
    if (!db.query_params("SELECT TOP 1 o.order_number FROM order_item oi "
                         "JOIN shop_order o ON o.id_order = oi.id_order WHERE oi.id_item = ?",
                         params, rows, error))
    {
        return false;
    }
    if (!rows.empty())
    {
        error = "Позиция «" + item.name + "» входит в заказ " + rows[0][0] + " и не может быть удалена.";
        return false;
    }

    std::vector<DbStatement> statements;
    statements.push_back(item_delete_statement(item_id));
    if (!run_statements(db, statements, error))
    {
        return false;
    }

    DbCommand command;
    command.title = "Удаление позиции " + item.article;
    command.undo = item_insert_statements(item, true);
    command.redo = item_insert_cleanup(item);
    history.remember(command);
    journal_add(db, user_id, "Удаление", "Позиция", item.article, item.name);
    return true;
}
