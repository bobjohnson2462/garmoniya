// Назначение: экран заказов с просмотром, созданием и редактированием.
// Автор: студент, 30.11.2026.

#include "screens.h"

#include "dates.h"
#include "money.h"
#include "orders.h"
#include "screen_orders_internal.h"
#include "text.h"
#include "ui.h"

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
