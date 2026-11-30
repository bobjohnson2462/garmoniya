// Назначение: выбор статуса, клиента, пункта выдачи и дат заказа.
// Автор: студент, 30.11.2026.

#include "screen_orders_internal.h"

#include "dates.h"
#include "refs.h"
#include "ui.h"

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
