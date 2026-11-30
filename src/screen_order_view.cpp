// Назначение: вывод заказа и его строк на экран.
// Автор: студент, 30.11.2026.

#include "screen_orders_internal.h"

#include "dates.h"
#include "money.h"
#include "orders.h"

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
