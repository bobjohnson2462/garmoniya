// Назначение: операции изменения заказа: создание, редактирование, удаление.
// Автор: студент, 30.11.2026.

#include "orders.h"

#include "orders_internal.h"

#include "journal.h"
#include "money.h"

#include <string>
#include <vector>

bool order_create(Db& db, Order& order, int user_id, History& history, std::string& error)
{
    if (!validate_order(order, error))
    {
        return false;
    }
    bool exists = false;
    if (!order_number_exists(db, order.number, 0, exists, error))
    {
        return false;
    }
    if (exists)
    {
        error = "Номер заказа " + order.number + " уже используется.";
        return false;
    }
    if (!order_check_stock(db, order, nullptr, error))
    {
        return false;
    }

    if (!db.begin(error))
    {
        return false;
    }
    Params header;
    header.push_back(order.number);
    header.push_back(std::to_string(order.status_id));
    header.push_back(std::to_string(order.pickup_id));
    header.push_back(std::to_string(order.customer_id));
    header.push_back(order.order_date);
    header.push_back(order.delivery_date.empty() ? Param() : Param(order.delivery_date));
    header.push_back(order.pickup_code);
    header.push_back(money_to_sql(order.total_cents));
    Rows rows;
    const char* sql =
        "INSERT INTO shop_order (order_number, id_order_status, id_pickup_point, id_customer, order_date, "
        "delivery_date, pickup_code, total_amount) OUTPUT INSERTED.id_order VALUES (?, ?, ?, ?, ?, ?, ?, ?)";
    if (!db.query_params(sql, header, rows, error))
    {
        std::string ignored;
        db.rollback(ignored);
        return false;
    }
    order.id = std::stoi(rows[0][0]);

    std::vector<DbStatement> statements;
    for (const auto& line : order.lines)
    {
        statements.push_back(line_insert_statement(order.id, line));
    }
    append_stock(statements, order.lines, -1);
    for (const auto& statement : statements)
    {
        if (!exec_statement(db, statement, error))
        {
            std::string ignored;
            db.rollback(ignored);
            return false;
        }
    }
    if (!db.commit(error))
    {
        return false;
    }

    DbCommand command;
    command.title = "Добавление заказа " + order.number;
    append_stock(command.undo, order.lines, 1);
    command.undo.push_back({"DELETE FROM shop_order WHERE id_order = ?", Params{std::to_string(order.id)}});
    command.redo = restore_order_statements(order);
    append_stock(command.redo, order.lines, -1);
    history.remember(command);
    journal_add(db, user_id, "Добавление", "Заказ", order.number, order.customer_name);
    return true;
}

bool order_update(Db& db, const Order& original, const Order& updated, int user_id, History& history,
                  std::string& error)
{
    Order edited = updated;
    if (!validate_order(edited, error))
    {
        return false;
    }
    bool exists = false;
    if (!order_number_exists(db, edited.number, original.id, exists, error))
    {
        return false;
    }
    if (exists)
    {
        error = "Номер заказа " + edited.number + " уже используется.";
        return false;
    }
    if (!order_check_stock(db, edited, &original, error))
    {
        return false;
    }

    std::vector<DbStatement> redo;
    append_stock(redo, original.lines, 1);
    std::vector<DbStatement> restored = restore_order_statements(edited);
    redo.insert(redo.end(), restored.begin(), restored.end());
    append_stock(redo, edited.lines, -1);
    if (!run_statements(db, redo, error))
    {
        return false;
    }

    std::vector<DbStatement> undo;
    append_stock(undo, edited.lines, 1);
    restored = restore_order_statements(original);
    undo.insert(undo.end(), restored.begin(), restored.end());
    append_stock(undo, original.lines, -1);

    DbCommand command;
    command.title = "Изменение заказа " + edited.number;
    command.undo = undo;
    command.redo = redo;
    history.remember(command);
    journal_add(db, user_id, "Редактирование", "Заказ", edited.number, edited.customer_name);
    return true;
}

bool order_delete(Db& db, int order_id, int user_id, History& history, std::string& error)
{
    Order order;
    if (!order_load(db, order_id, order, error))
    {
        return false;
    }
    std::vector<DbStatement> redo;
    append_stock(redo, order.lines, 1);
    redo.push_back({"DELETE FROM shop_order WHERE id_order = ?", Params{std::to_string(order.id)}});
    if (!run_statements(db, redo, error))
    {
        return false;
    }

    DbCommand command;
    command.title = "Удаление заказа " + order.number;
    command.undo = restore_order_statements(order);
    append_stock(command.undo, order.lines, -1);
    command.redo = redo;
    history.remember(command);
    journal_add(db, user_id, "Удаление", "Заказ", order.number, order.customer_name);
    return true;
}
