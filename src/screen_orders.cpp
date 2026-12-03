// Назначение: экраны списка, просмотра и формы заказа.
// Автор: студент, 30.11.2026.

#include "app.h"

#include <windows.h>
#include <iostream>
#include <vector>




#include <iostream>
#include <vector>

void orders_screen(Db& db, const User& user, History& history)
{
    const int kPageSize = 10;
    bool admin = user.role == "admin";
    int page = 0;
    for (;;)
    {
        std::vector<Order> orders;
        int total = 0;
        std::string error;
        if (!orders_load(db, orders, total, page * kPageSize, kPageSize, error))
        {
            print_error(error);
            pause_screen();
            return;
        }
        int pages = total == 0 ? 1 : (total + kPageSize - 1) / kPageSize;
        if (page >= pages)
        {
            page = pages - 1;
            continue;
        }

        clear_screen();
        print_app_header("Заказы", user.full_name);
        std::cout << "  Всего заказов: " << total << ", страница " << (page + 1) << " из " << pages << "\n\n";
        for (const auto& order : orders)
        {
            std::cout << "  " << order.number << " | " << iso_to_display(order.order_date) << " | " << order.status
                      << " | " << order.customer_name << " | " << format_money(order.total_cents)
                      << " | доставка: " << iso_to_display(order.delivery_date) << " | " << order.pickup_address
                      << "\n";
        }
        if (orders.empty())
        {
            print_warn("Заказов пока нет.");
        }
        std::cout << "\n  n — следующая, p — предыдущая, 0 — назад\n";
        std::cout << "  1 — открыть заказ";
        if (admin)
        {
            std::cout << ", 2 — добавить, 3 — удалить";
        }
        std::cout << "\n";

        std::string command = read_text("  Команда: ");
        if (command.empty() || command == "0")
        {
            return;
        }
        if (iequals(command, "n"))
        {
            if (page + 1 < pages)
            {
                ++page;
            }
        }
        else if (iequals(command, "p"))
        {
            if (page > 0)
            {
                --page;
            }
        }
        else if (command == "1")
        {
            std::string number = read_text("  Номер заказа: ");
            Order order;
            if (!order_load_by_number(db, number, order, error))
            {
                print_error(error);
                pause_screen();
                continue;
            }
            view_order(db, user, history, order);
        }
        else if (command == "2" && admin)
        {
            create_order_flow(db, user, history);
        }
        else if (command == "3" && admin)
        {
            delete_order_flow(db, user, history);
        }
        else
        {
            print_warn("Неизвестная команда.");
            pause_screen();
        }
    }
}




#include <iostream>

std::string ref_name(const std::vector<RefItem>& items, int id)
{
    for (const auto& item : items)
    {
        if (item.id == id)
        {
            return item.name;
        }
    }
    return std::string();
}

long long line_sum(const OrderLine& line)
{
    return final_price(line.unit_price_cents, line.discount_hundredths) * line.quantity;
}

void print_lines(const Order& order)
{
    std::cout << "  Состав заказа:\n";
    if (order.lines.empty())
    {
        std::cout << "    (пусто)\n";
        return;
    }
    int number = 1;
    for (const auto& line : order.lines)
    {
        std::cout << "   " << number++ << ") " << line.article << " | " << line.name << " | " << line.quantity << " "
                  << line.unit << " × " << format_money(line.unit_price_cents);
        if (line.discount_hundredths > 0)
        {
            std::cout << " (скидка " << format_percent(line.discount_hundredths) << ")";
        }
        std::cout << " = " << format_money(line_sum(line)) << "\n";
    }
}

void print_order(const Order& order)
{
    std::cout << "  Номер: " << order.number << " | Статус: " << order.status << "\n";
    std::cout << "  Клиент: " << order.customer_name << "\n";
    std::cout << "  Пункт выдачи: " << order.pickup_address << "\n";
    std::cout << "  Дата заказа: " << iso_to_display(order.order_date)
              << " | Дата доставки: " << iso_to_display(order.delivery_date) << "\n";
    std::cout << "  Код получения: " << order.pickup_code << "\n";
    print_lines(order);
    std::cout << "  ИТОГО: " << format_money(order_total(order.lines)) << "\n";
}




#include <iostream>
#include <vector>

bool add_line(Db& db, Order& draft)
{
    std::string article = read_text("  Артикул позиции (0 — отмена): ");
    if (article.empty() || article == "0")
    {
        return false;
    }
    Item item;
    std::string error;
    if (!item_load_by_article(db, article, item, error))
    {
        print_error(error);
        return false;
    }
    for (const auto& line : draft.lines)
    {
        if (line.item_id == item.id)
        {
            print_warn("Позиция уже в заказе — измените количество.");
            return false;
        }
    }
    int quantity = read_int("  Количество: ", 1, 100000);
    if (quantity <= 0)
    {
        return false;
    }
    OrderLine line;
    line.item_id = item.id;
    line.article = item.article;
    line.name = item.name;
    line.unit = item.unit;
    line.quantity = quantity;
    line.unit_price_cents = item.price_cents;
    line.discount_hundredths = item.discount_hundredths;
    draft.lines.push_back(line);
    return true;
}

bool edit_lines(Db& db, Order& draft, const Order* original)
{
    for (;;)
    {
        clear_screen();
        print_app_header("Состав заказа", "");
        print_lines(draft);
        std::cout << "  Итого: " << format_money(order_total(draft.lines)) << "\n\n";
        std::string command = read_text("  a — добавить, d — удалить, q — количество, 0 — готово: ");
        if (command.empty() || command == "0")
        {
            return true;
        }
        Order copy = draft;
        bool changed = false;
        if (iequals(command, "a"))
        {
            changed = add_line(db, copy);
        }
        else if (iequals(command, "d"))
        {
            int number = read_int("  Номер строки: ", 1, static_cast<int>(copy.lines.size()));
            if (number > 0)
            {
                copy.lines.erase(copy.lines.begin() + (number - 1));
                changed = true;
            }
        }
        else if (iequals(command, "q"))
        {
            int number = read_int("  Номер строки: ", 1, static_cast<int>(copy.lines.size()));
            int quantity = read_int("  Новое количество: ", 1, 100000);
            if (number > 0 && quantity > 0)
            {
                copy.lines[static_cast<size_t>(number - 1)].quantity = quantity;
                changed = true;
            }
        }
        else
        {
            print_warn("Неизвестная команда.");
            continue;
        }
        if (!changed)
        {
            continue;
        }
        std::string error;
        if (!order_check_stock(db, copy, original, error))
        {
            print_error(error);
            pause_screen();
            continue;
        }
        draft = copy;
    }
}

void view_order(Db& db, const User& user, History& history, const Order& original)
{
    if (user.role != "admin")
    {
        clear_screen();
        print_app_header("Заказ " + original.number, user.full_name);
        print_order(original);
        pause_screen();
        return;
    }

    Order draft = original;
    for (;;)
    {
        clear_screen();
        print_app_header("Заказ " + original.number, user.full_name);
        print_order(draft);
        std::cout << "\n  1 — состав, 2 — статус, 3 — даты, 4 — пункт выдачи, 5 — клиент\n";
        std::cout << "  6 — сохранить, 0 — назад без сохранения\n";
        int choice = read_int("  Выбор: ", 0, 6);
        if (choice <= 0)
        {
            return;
        }
        if (choice == 1)
        {
            edit_lines(db, draft, &original);
            continue;
        }
        if (choice == 2 && choose_status(db, draft))
        {
            continue;
        }
        if (choice == 3)
        {
            edit_dates(draft);
            continue;
        }
        if (choice == 4 && choose_pickup(db, draft))
        {
            continue;
        }
        if (choice == 5 && choose_customer(db, draft))
        {
            continue;
        }
        if (choice != 6)
        {
            continue;
        }
        if (order_status_is_final(original) &&
            !ask_yes_no("Заказ в конечном статусе «" + original.status + "». Сохранить изменения?"))
        {
            continue;
        }
        std::string error;
        if (order_update(db, original, draft, user.id, history, error))
        {
            print_ok("Заказ сохранён. Итого: " + format_money(draft.total_cents));
            pause_screen();
            return;
        }
        print_error(error);
        pause_screen();
    }
}

void create_order_flow(Db& db, const User& user, History& history)
{
    Order order;
    order.number = order_suggest_number(db);
    order.order_date = today_iso();
    order.pickup_code = random_code(4);

    std::vector<RefItem> clients;
    std::vector<RefItem> statuses;
    std::vector<RefItem> points;
    std::string error;
    if (!load_clients(db, clients, error) || !load_statuses(db, statuses, error) ||
        !load_pickup_points(db, points, error))
    {
        print_error(error.empty() ? "Не удалось загрузить справочники." : error);
        pause_screen();
        return;
    }

    print_info("Номер: " + order.number + " | дата: " + iso_to_display(order.order_date) +
               " | код получения: " + order.pickup_code);
    std::string number = read_text("  Номер заказа [" + order.number + "]: ");
    if (!number.empty())
    {
        order.number = number;
    }
    int customer = choose_ref(clients, "Клиенты:", false);
    if (customer <= 0)
    {
        return;
    }
    order.customer_id = customer;
    order.customer_name = ref_name(clients, customer);
    int pickup = choose_ref(points, "Пункты выдачи:", false);
    if (pickup <= 0)
    {
        return;
    }
    order.pickup_id = pickup;
    order.pickup_address = ref_name(points, pickup);
    order.status_id = statuses.front().id;
    order.status = statuses.front().name;

    if (!edit_lines(db, order, nullptr))
    {
        return;
    }
    if (!order_create(db, order, user.id, history, error))
    {
        print_error(error);
        pause_screen();
        return;
    }
    print_ok("Заказ " + order.number + " создан. Итого: " + format_money(order.total_cents));
    pause_screen();
}

void delete_order_flow(Db& db, const User& user, History& history)
{
    std::string number = read_text("  Номер заказа для удаления (0 — отмена): ");
    if (number.empty() || number == "0")
    {
        return;
    }
    Order order;
    std::string error;
    if (!order_load_by_number(db, number, order, error))
    {
        print_error(error);
        pause_screen();
        return;
    }
    print_order(order);
    if (!ask_yes_no("Удалить заказ " + order.number + "?"))
    {
        return;
    }
    if (order_delete(db, order.id, user.id, history, error))
    {
        print_ok("Заказ удалён, остатки восстановлены.");
    }
    else
    {
        print_error(error);
    }
    pause_screen();
}




#include <vector>

bool choose_status(Db& db, Order& order)
{
    std::vector<RefItem> statuses;
    std::string error;
    if (!load_statuses(db, statuses, error))
    {
        print_error(error);
        return false;
    }
    int id = choose_ref(statuses, "Статусы:", false);
    if (id <= 0)
    {
        return false;
    }
    order.status_id = id;
    order.status = ref_name(statuses, id);
    return true;
}

bool choose_customer(Db& db, Order& order)
{
    std::vector<RefItem> clients;
    std::string error;
    if (!load_clients(db, clients, error))
    {
        print_error(error);
        return false;
    }
    int id = choose_ref(clients, "Клиенты:", false);
    if (id <= 0)
    {
        return false;
    }
    order.customer_id = id;
    order.customer_name = ref_name(clients, id);
    return true;
}

bool choose_pickup(Db& db, Order& order)
{
    std::vector<RefItem> points;
    std::string error;
    if (!load_pickup_points(db, points, error))
    {
        print_error(error);
        return false;
    }
    int id = choose_ref(points, "Пункты выдачи:", false);
    if (id <= 0)
    {
        return false;
    }
    order.pickup_id = id;
    order.pickup_address = ref_name(points, id);
    return true;
}

void edit_dates(Order& order)
{
    std::string text = read_text("  Дата заказа [" + iso_to_display(order.order_date) + "]: ");
    if (!text.empty())
    {
        std::string iso;
        if (parse_date_ddmmyyyy(text, iso))
        {
            order.order_date = iso;
        }
        else
        {
            print_warn("Неверная дата заказа, оставлено прежнее значение.");
        }
    }
    text = read_text("  Дата доставки [" + iso_to_display(order.delivery_date) + "] (- — очистить): ");
    if (text == "-")
    {
        order.delivery_date.clear();
    }
    else if (!text.empty())
    {
        std::string iso;
        if (parse_date_ddmmyyyy(text, iso))
        {
            order.delivery_date = iso;
        }
        else
        {
            print_warn("Неверная дата доставки, оставлено прежнее значение.");
        }
    }
}
