// Назначение: демонстрационные пользователи и заказы для первого запуска.
// Автор: студент, 30.11.2026.

#include "demo_data.h"

#include "models.h"
#include "money.h"
#include "security.h"
#include "text.h"

#include <string>
#include <vector>

namespace
{
struct DemoUser
{
    const char* login;
    const char* password;
    const char* role;
    const char* full_name;
    const char* phone;
    const char* email;
    const char* gender;
    const char* birth;
};

const DemoUser kDemoUsers[] = {
    {"admin", "admin123", "admin", "Иванов Иван Иванович", "+7 (495) 111-22-33", "admin@garmoniya.ru", "м",
     "1980-02-15"},
    {"manager", "manager123", "manager", "Петрова Мария Сергеевна", "+7 (916) 222-33-44", "manager@garmoniya.ru", "ж",
     "1988-07-21"},
    {"client", "client123", "client", "Смирнов Алексей Петрович", "+7 (916) 123-45-67", "alex@mail.ru", "м",
     "1990-05-14"},
    {"orlova", "client123", "client", "Орлова Мария Ивановна", "8 (916) 123-45-67", "maria@mail.ru", "ж", "1992-08-03"},
    {"kuznetsov", "client123", "client", "Кузнецов Дмитрий Сергеевич", "+7 (916) 555-11-22", "dk@mail.ru", "м",
     "1988-01-22"},
    {"kuznetsov2", "client123", "client", "Кузнецов Дмитрий Сергеевич", "+7 (916) 555-33-44", "kuznecov@bk.ru", "м",
     "1988-01-22"},
    {"sokolova", "client123", "client", "Соколова Анна Викторовна", "+7 (903) 777-88-99", "anna@yandex.ru", "ж",
     "1995-11-30"},
    {"popov", "client123", "client", "Попов Игорь Олегович", "+7 (925) 000-11-22", "popov@mail.ru", "м", "1985-03-09"},
};

struct DemoLine
{
    const char* article;
    int quantity;
};

struct DemoOrder
{
    const char* number;
    const char* login;
    const char* status;
    int pickup_id;
    const char* order_date;
    const char* delivery_date;
    const char* code;
    const DemoLine* lines;
    int line_count;
};

const DemoLine kOrderOneLines[] = {{"G-001", 1}, {"A-001", 2}};
const DemoLine kOrderTwoLines[] = {{"K-001", 1}};
const DemoLine kOrderThreeLines[] = {{"U-002", 1}, {"A-004", 1}};

const DemoOrder kDemoOrders[] = {
    {"ORD-2026-0001", "client", "Завершён", 1, "2026-11-20", "2026-11-25", "4821", kOrderOneLines, 2},
    {"ORD-2026-0002", "orlova", "Готов к выдаче", 2, "2026-11-27", "2026-11-30", "7315", kOrderTwoLines, 1},
    {"ORD-2026-0003", "kuznetsov", "Новый", 3, "2026-11-29", "", "2044", kOrderThreeLines, 2},
};

bool lookup_int(Db& db, const std::string& sql, const std::string& parameter, int& value, std::string& error)
{
    Params params;
    params.push_back(parameter);
    Rows rows;
    if (!db.query_params(sql, params, rows, error))
    {
        return false;
    }
    if (rows.empty())
    {
        error = "Не найдено значение: " + parameter;
        return false;
    }
    value = std::stoi(rows[0][0]);
    return true;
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

bool load_demo_line(Db& db, const DemoLine& source, OrderLine& line, std::string& error)
{
    Params params;
    params.push_back(std::string(source.article));
    Rows rows;
    const char* sql = "SELECT i.id_item, i.price, i.discount_percent, u.name, i.name "
                      "FROM item i JOIN unit u ON u.id_unit = i.id_unit WHERE i.article = ?";
    if (!db.query_params(sql, params, rows, error))
    {
        return false;
    }
    if (rows.empty())
    {
        error = "В справочнике позиций нет артикула " + std::string(source.article);
        return false;
    }
    line.item_id = std::stoi(rows[0][0]);
    line.unit_price_cents = money_from_sql(rows[0][1]);
    line.discount_hundredths = percent_from_sql(rows[0][2]);
    line.unit = rows[0][3];
    line.name = rows[0][4];
    line.article = source.article;
    line.quantity = source.quantity;
    return true;
}

bool insert_demo_order(Db& db, Order& order, std::string& error)
{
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
        return false;
    }
    order.id = std::stoi(rows[0][0]);
    for (const auto& line : order.lines)
    {
        Params line_params;
        line_params.push_back(std::to_string(order.id));
        line_params.push_back(std::to_string(line.item_id));
        line_params.push_back(std::to_string(line.quantity));
        line_params.push_back(money_to_sql(line.unit_price_cents));
        line_params.push_back(percent_to_sql(line.discount_hundredths));
        if (!db.exec_params("INSERT INTO order_item (id_order, id_item, quantity, unit_price, discount_percent) "
                            "VALUES (?, ?, ?, ?, ?)",
                            line_params, error))
        {
            return false;
        }
        Params stock;
        stock.push_back(std::to_string(line.quantity));
        stock.push_back(std::to_string(line.item_id));
        if (!db.exec_params("UPDATE item SET stock_qty = stock_qty - ? WHERE id_item = ?", stock, error))
        {
            return false;
        }
    }
    return true;
}

bool seed_one_order(Db& db, const DemoOrder& source, std::string& error)
{
    Order order;
    order.number = source.number;
    order.order_date = source.order_date;
    order.delivery_date = source.delivery_date;
    order.pickup_code = source.code;
    order.pickup_id = source.pickup_id;
    if (!lookup_int(db, "SELECT id_user FROM app_user WHERE login = ?", source.login, order.customer_id, error) ||
        !lookup_int(db, "SELECT id_order_status FROM order_status WHERE name = ?", source.status, order.status_id,
                    error))
    {
        return false;
    }
    for (int index = 0; index < source.line_count; ++index)
    {
        OrderLine line;
        if (!load_demo_line(db, source.lines[index], line, error))
        {
            return false;
        }
        order.lines.push_back(line);
    }
    order.total_cents = order_total(order.lines);

    if (!db.begin(error))
    {
        return false;
    }
    if (!insert_demo_order(db, order, error))
    {
        std::string ignored;
        db.rollback(ignored);
        return false;
    }
    return db.commit(error);
}
} // namespace

bool seed_demo_users(Db& db, std::string& error)
{
    for (const auto& demo : kDemoUsers)
    {
        Params check;
        check.push_back(std::string(demo.login));
        Rows rows;
        if (!db.query_params("SELECT COUNT(*) FROM app_user WHERE login = ?", check, rows, error))
        {
            return false;
        }
        if (std::stoi(rows[0][0]) > 0)
        {
            continue;
        }

        int role_id = 0;
        if (!lookup_int(db, "SELECT id_role FROM role WHERE name = ?", demo.role, role_id, error))
        {
            return false;
        }
        PasswordHash hash;
        if (!make_password_hash(demo.password, hash))
        {
            error = "Не удалось вычислить хэш пароля.";
            return false;
        }

        Params params;
        params.push_back(std::to_string(role_id));
        params.push_back(demo.full_name);
        params.push_back(demo.login);
        params.push_back(hash.salt_hex);
        params.push_back(hash.hash_hex);
        params.push_back(demo.phone);
        params.push_back(normalize_phone(demo.phone));
        params.push_back(demo.email);
        params.push_back(normalize_email(demo.email));
        params.push_back(demo.gender);
        params.push_back(demo.birth);
        const char* sql = "INSERT INTO app_user (id_role, full_name, login, password_salt, password_hash, phone, "
                          "phone_norm, email, email_norm, gender, birth_date) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)";
        if (!db.exec_params(sql, params, error))
        {
            return false;
        }
    }
    return true;
}

bool seed_demo_orders(Db& db, std::string& error)
{
    Rows rows;
    if (!db.query("SELECT COUNT(*) FROM shop_order", rows, error))
    {
        return false;
    }
    if (std::stoi(rows[0][0]) > 0)
    {
        return true;
    }
    for (const auto& demo : kDemoOrders)
    {
        if (!seed_one_order(db, demo, error))
        {
            return false;
        }
    }
    return true;
}
