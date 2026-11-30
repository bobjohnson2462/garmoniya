// Назначение: заказы, состав заказов и согласованное изменение остатков.
// Автор: студент, 30.11.2026.

#include "orders.h"

#include "dates.h"
#include "money.h"
#include "orders_internal.h"

#include <set>

const char* kHeaderSelect =
    "SELECT o.id_order, o.order_number, o.id_order_status, s.name, o.id_pickup_point, p.address, o.id_customer, "
    "       cu.full_name, CONVERT(NVARCHAR(10), o.order_date, 23), "
    "       ISNULL(CONVERT(NVARCHAR(10), o.delivery_date, 23), N''), o.pickup_code, o.total_amount "
    "FROM shop_order o "
    "JOIN order_status s ON s.id_order_status = o.id_order_status "
    "JOIN pickup_point p ON p.id_pickup_point = o.id_pickup_point "
    "JOIN app_user cu ON cu.id_user = o.id_customer";

Order order_from_row(const std::vector<std::string>& row)
{
    Order order;
    order.id = std::stoi(row[0]);
    order.number = row[1];
    order.status_id = std::stoi(row[2]);
    order.status = row[3];
    order.pickup_id = std::stoi(row[4]);
    order.pickup_address = row[5];
    order.customer_id = std::stoi(row[6]);
    order.customer_name = row[7];
    order.order_date = row[8];
    order.delivery_date = row[9];
    order.pickup_code = row[10];
    order.total_cents = money_from_sql(row[11]);
    return order;
}

bool exec_statement(Db& db, const DbStatement& statement, std::string& error)
{
    return statement.params.empty() ? db.exec(statement.sql, error)
                                    : db.exec_params(statement.sql, statement.params, error);
}

DbStatement line_insert_statement(int order_id, const OrderLine& line)
{
    DbStatement statement;
    statement.sql = "INSERT INTO order_item (id_order, id_item, quantity, unit_price, discount_percent) "
                    "VALUES (?, ?, ?, ?, ?)";
    statement.params.push_back(std::to_string(order_id));
    statement.params.push_back(std::to_string(line.item_id));
    statement.params.push_back(std::to_string(line.quantity));
    statement.params.push_back(money_to_sql(line.unit_price_cents));
    statement.params.push_back(percent_to_sql(line.discount_hundredths));
    return statement;
}

void append_stock(std::vector<DbStatement>& statements, const std::vector<OrderLine>& lines, int sign)
{
    std::string operation = sign > 0 ? " + ?" : " - ?";
    for (const auto& line : lines)
    {
        DbStatement statement;
        statement.sql = "UPDATE item SET stock_qty = stock_qty" + operation + " WHERE id_item = ?";
        statement.params.push_back(std::to_string(line.quantity));
        statement.params.push_back(std::to_string(line.item_id));
        statements.push_back(statement);
    }
}

std::vector<DbStatement> restore_order_statements(const Order& order)
{
    std::vector<DbStatement> statements;
    statements.push_back({"DELETE FROM shop_order WHERE id_order = ?", Params{std::to_string(order.id)}});
    statements.push_back({"SET IDENTITY_INSERT shop_order ON", Params()});

    DbStatement insert;
    insert.sql = "INSERT INTO shop_order (id_order, order_number, id_order_status, id_pickup_point, id_customer, "
                 "order_date, delivery_date, pickup_code, total_amount) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)";
    insert.params.push_back(std::to_string(order.id));
    insert.params.push_back(order.number);
    insert.params.push_back(std::to_string(order.status_id));
    insert.params.push_back(std::to_string(order.pickup_id));
    insert.params.push_back(std::to_string(order.customer_id));
    insert.params.push_back(order.order_date);
    insert.params.push_back(order.delivery_date.empty() ? Param() : Param(order.delivery_date));
    insert.params.push_back(order.pickup_code);
    insert.params.push_back(money_to_sql(order.total_cents));
    statements.push_back(insert);
    statements.push_back({"SET IDENTITY_INSERT shop_order OFF", Params()});

    for (const auto& line : order.lines)
    {
        statements.push_back(line_insert_statement(order.id, line));
    }
    return statements;
}

bool order_number_exists(Db& db, const std::string& number, int exclude_id, bool& exists, std::string& error)
{
    Params params;
    params.push_back(number);
    params.push_back(std::to_string(exclude_id));
    Rows rows;
    if (!db.query_params("SELECT COUNT(*) FROM shop_order WHERE order_number = ? AND id_order <> ?", params, rows,
                         error))
    {
        return false;
    }
    exists = std::stoi(rows[0][0]) > 0;
    return true;
}

bool validate_order(Order& order, std::string& error)
{
    if (order.number.empty() || order.number.size() > 30)
    {
        error = "Номер заказа обязателен и не длиннее 30 символов.";
        return false;
    }
    if (order.status_id <= 0 || order.pickup_id <= 0 || order.customer_id <= 0)
    {
        error = "Выберите клиента, пункт выдачи и статус заказа.";
        return false;
    }
    if (order.order_date.empty() || order.order_date.size() != 10)
    {
        error = "Укажите дату заказа.";
        return false;
    }
    if (!order.delivery_date.empty() && order.delivery_date < order.order_date)
    {
        error = "Дата доставки не может быть раньше даты заказа.";
        return false;
    }
    if (order.pickup_code.empty())
    {
        error = "Укажите код получения.";
        return false;
    }
    if (order.lines.empty())
    {
        error = "Состав заказа не может быть пустым.";
        return false;
    }

    std::set<int> items;
    for (const auto& line : order.lines)
    {
        if (line.quantity <= 0)
        {
            error = "Количество в заказе должно быть положительным.";
            return false;
        }
        if (line.unit_price_cents < 0 || line.discount_hundredths < 0 || line.discount_hundredths > 10000)
        {
            error = "Некорректная цена или скидка в составе заказа.";
            return false;
        }
        if (!items.insert(line.item_id).second)
        {
            error = "Позиция «" + line.name + "» добавлена в заказ дважды.";
            return false;
        }
    }
    order.total_cents = order_total(order.lines);
    return true;
}

int old_quantity(const Order* old_order, int item_id)
{
    if (old_order == nullptr)
    {
        return 0;
    }
    for (const auto& line : old_order->lines)
    {
        if (line.item_id == item_id)
        {
            return line.quantity;
        }
    }
    return 0;
}

long long order_total(const std::vector<OrderLine>& lines)
{
    long long total = 0;
    for (const auto& line : lines)
    {
        total += final_price(line.unit_price_cents, line.discount_hundredths) * line.quantity;
    }
    return total;
}

bool order_status_is_final(const Order& order)
{
    return order.status == "Завершён" || order.status == "Отменён";
}

bool order_check_stock(Db& db, const Order& order, const Order* old_order, std::string& error)
{
    for (const auto& line : order.lines)
    {
        Params params;
        params.push_back(std::to_string(line.item_id));
        Rows rows;
        if (!db.query_params("SELECT stock_qty, name FROM item WHERE id_item = ?", params, rows, error))
        {
            return false;
        }
        if (rows.empty())
        {
            error = "Позиция «" + line.name + "» больше не существует.";
            return false;
        }
        int available = std::stoi(rows[0][0]) + old_quantity(old_order, line.item_id);
        if (line.quantity > available)
        {
            error = "Недостаточно остатка «" + rows[0][1] + "»: доступно " + std::to_string(available) +
                    ", запрошено " + std::to_string(line.quantity) + ".";
            return false;
        }
    }
    return true;
}

bool order_load(Db& db, int order_id, Order& order, std::string& error)
{
    Params params;
    params.push_back(std::to_string(order_id));
    Rows rows;
    if (!db.query_params(std::string(kHeaderSelect) + " WHERE o.id_order = ?", params, rows, error))
    {
        return false;
    }
    if (rows.empty())
    {
        error = "Заказ не найден.";
        return false;
    }
    order = order_from_row(rows[0]);

    Rows line_rows;
    const char* sql = "SELECT oi.id_item, i.article, i.name, oi.quantity, oi.unit_price, oi.discount_percent, "
                      "       u.name "
                      "FROM order_item oi JOIN item i ON i.id_item = oi.id_item "
                      "JOIN unit u ON u.id_unit = i.id_unit WHERE oi.id_order = ? ORDER BY oi.id_order_item";
    if (!db.query_params(sql, params, line_rows, error))
    {
        return false;
    }
    order.lines.clear();
    for (const auto& row : line_rows)
    {
        OrderLine line;
        line.item_id = std::stoi(row[0]);
        line.article = row[1];
        line.name = row[2];
        line.quantity = std::stoi(row[3]);
        line.unit_price_cents = money_from_sql(row[4]);
        line.discount_hundredths = percent_from_sql(row[5]);
        line.unit = row[6];
        order.lines.push_back(line);
    }
    return true;
}

bool order_load_by_number(Db& db, const std::string& number, Order& order, std::string& error)
{
    Params params;
    params.push_back(number);
    Rows rows;
    if (!db.query_params(std::string(kHeaderSelect) + " WHERE o.order_number = ?", params, rows, error))
    {
        return false;
    }
    if (rows.empty())
    {
        error = "Заказ " + number + " не найден.";
        return false;
    }
    return order_load(db, std::stoi(rows[0][0]), order, error);
}

bool orders_load(Db& db, std::vector<Order>& orders, int& total, int offset, int limit, std::string& error)
{
    Rows count_rows;
    if (!db.query("SELECT COUNT(*) FROM shop_order", count_rows, error))
    {
        return false;
    }
    total = count_rows.empty() ? 0 : std::stoi(count_rows[0][0]);
    std::string sql = std::string(kHeaderSelect) + " ORDER BY o.order_date DESC, o.id_order DESC OFFSET " +
                      std::to_string(offset) + " ROWS FETCH NEXT " + std::to_string(limit) + " ROWS ONLY";
    Rows rows;
    if (!db.query(sql, rows, error))
    {
        return false;
    }
    orders.clear();
    for (const auto& row : rows)
    {
        orders.push_back(order_from_row(row));
    }
    return true;
}

std::string order_suggest_number(Db& db)
{
    Rows rows;
    std::string error;
    int next = 1;
    if (db.query("SELECT ISNULL(MAX(id_order), 0) + 1 FROM shop_order", rows, error) && !rows.empty())
    {
        next = std::stoi(rows[0][0]);
    }
    std::string padded = std::to_string(next);
    while (padded.size() < 4)
    {
        padded = "0" + padded;
    }
    return "ORD-" + today_iso().substr(0, 4) + "-" + padded;
}
