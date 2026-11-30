// Назначение: формы заказа: просмотр с правкой, создание и удаление.
// Автор: студент, 30.11.2026.

#include "screen_orders_internal.h"

#include "catalog.h"
#include "dates.h"
#include "money.h"
#include "orders.h"
#include "refs.h"
#include "security.h"
#include "text.h"
#include "ui.h"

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
