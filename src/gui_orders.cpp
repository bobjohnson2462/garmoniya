#include "gui.h"

#include <memory>

namespace
{
const int kPageSize = 10;

enum
{
    ID_ORDERS_LIST = 4001,
    ID_OPEN,
    ID_ADD,
    ID_DELETE,
    ID_REFRESH,
    ID_PREV,
    ID_NEXT,
    ID_INFO,
    ID_CLOSE
};

struct OrdersState
{
    HWND window = nullptr;
    HWND list = nullptr;
    HWND info = nullptr;
    HWND prev = nullptr;
    HWND next = nullptr;
    int page = 0;
    bool admin = false;
};

void orders_refresh(OrdersState& state)
{
    std::vector<Order> orders;
    int total = 0;
    std::string error;
    if (!orders_load(*app().db, orders, total, state.page * kPageSize, kPageSize, error))
    {
        gui_error(state.window, error);
        return;
    }
    int pages = total == 0 ? 1 : (total + kPageSize - 1) / kPageSize;
    if (state.page >= pages)
    {
        state.page = pages - 1;
        if (!orders_load(*app().db, orders, total, state.page * kPageSize, kPageSize, error))
        {
            gui_error(state.window, error);
            return;
        }
    }
    gui_list_clear(state.list);
    for (const auto& order : orders)
    {
        gui_list_add(state.list,
                     {to_wide(order.number), to_wide(iso_to_display(order.order_date)), to_wide(order.status),
                      to_wide(order.customer_name), to_wide(format_money(order.total_cents)),
                      to_wide(iso_to_display(order.delivery_date)), to_wide(order.pickup_address)},
                     order.id);
    }
    gui_set_text(state.info, L"Страница " + std::to_wstring(state.page + 1) + L" из " + std::to_wstring(pages) +
                                 L", всего заказов: " + std::to_wstring(total));
    EnableWindow(state.prev, state.page > 0);
    EnableWindow(state.next, state.page + 1 < pages);
}

void order_window(const Order& source, bool is_new, HWND owner);

struct OrderForm
{
    HWND window = nullptr;
    HWND number = nullptr;
    HWND order_date = nullptr;
    HWND delivery_date = nullptr;
    HWND pickup_code = nullptr;
    HWND customer = nullptr;
    HWND status = nullptr;
    HWND pickup = nullptr;
    HWND list = nullptr;
    HWND total = nullptr;
    HWND add_button = nullptr;
    HWND qty_button = nullptr;
    HWND delete_button = nullptr;
    HWND save_button = nullptr;
    Order original;
    Order edited;
    std::vector<RefItem> clients;
    std::vector<RefItem> statuses;
    std::vector<RefItem> points;
    std::vector<Item> items;
    bool is_new = false;
    bool can_edit = false;
    bool done = false;
};

long long line_sum(const OrderLine& line)
{
    return final_price(line.unit_price_cents, line.discount_hundredths) * line.quantity;
}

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

void order_lines_fill(OrderForm& state)
{
    gui_list_clear(state.list);
    int number = 1;
    for (const auto& line : state.edited.lines)
    {
        gui_list_add(state.list,
                     {std::to_wstring(number++), to_wide(line.article), to_wide(line.name),
                      std::to_wstring(line.quantity), to_wide(format_money(line.unit_price_cents)),
                      to_wide(format_percent(line.discount_hundredths)), to_wide(format_money(line_sum(line))),
                      to_wide(line.unit)},
                     number - 2);
    }
    state.edited.total_cents = order_total(state.edited.lines);
    gui_set_text(state.total, L"Итого: " + to_wide(format_money(state.edited.total_cents)) + L" | позиций: " +
                                  std::to_wstring(state.edited.lines.size()));
}

void order_add_line(OrderForm& state)
{
    if (state.items.empty())
    {
        gui_warn(state.window, "В каталоге нет позиций для добавления.");
        return;
    }

    struct LineState
    {
        HWND window = nullptr;
        HWND combo = nullptr;
        HWND quantity = nullptr;
        int item_id = 0;
        int qty = 0;
        bool accepted = false;
    };
    auto line = std::make_shared<LineState>();

    line->window = gui_window(gui_screen_title(L"Добавление позиции"), 620, 190,
                              [line](HWND window, UINT message, WPARAM wparam, LPARAM lparam) -> LRESULT
                              {
                                  if (message == WM_COMMAND)
                                  {
                                      if (LOWORD(wparam) == IDOK)
                                      {
                                          std::wstring text = gui_text_of(line->quantity);
                                          if (text.empty())
                                          {
                                              gui_warn(window, "Укажите количество.");
                                              return 0;
                                          }
                                          for (wchar_t ch : text)
                                          {
                                              if (ch < L'0' || ch > L'9')
                                              {
                                                  gui_warn(window, "Количество — целое число.");
                                                  return 0;
                                              }
                                          }
                                          if (text.size() > 6)
                                          {
                                              gui_warn(window, "Количество должно быть от 1 до 100000.");
                                              return 0;
                                          }
                                          int qty = std::stoi(text);
                                          if (qty <= 0 || qty > 100000)
                                          {
                                              gui_warn(window, "Количество должно быть от 1 до 100000.");
                                              return 0;
                                          }
                                          line->item_id = gui_combo_data(line->combo);
                                          line->qty = qty;
                                          line->accepted = true;
                                          DestroyWindow(window);
                                          return 0;
                                      }
                                      if (LOWORD(wparam) == IDCANCEL)
                                      {
                                          DestroyWindow(window);
                                          return 0;
                                      }
                                  }
                                  if (message == WM_CLOSE)
                                  {
                                      DestroyWindow(window);
                                      return 0;
                                  }
                                  return DefWindowProcW(window, message, wparam, lparam);
                              },
                              state.window);
    if (line->window == nullptr)
    {
        return;
    }
    gui_text(line->window, L"Позиция:", 20, 24, 90, 20);
    line->combo = gui_combo(line->window, 5001, 110, 20, 490, 300);
    for (const auto& item : state.items)
    {
        long long price = final_price(item.price_cents, item.discount_hundredths);
        std::wstring text = to_wide(item.article) + L" | " + to_wide(item.name) + L" | " +
                            to_wide(format_money(price)) + L" | остаток " + std::to_wstring(item.stock_qty);
        gui_combo_add(line->combo, text, item.id);
    }
    SendMessageW(line->combo, CB_SETCURSEL, 0, 0);
    gui_text(line->window, L"Количество:", 20, 64, 90, 20);
    line->quantity = gui_edit(line->window, 5002, L"1", 110, 60, 120, 26);
    gui_button(line->window, IDOK, L"Добавить", 300, 120, 130, 30, true);
    gui_button(line->window, IDCANCEL, L"Отмена", 450, 120, 130, 30);
    gui_focus(line->quantity);
    gui_modal(line->window);
    if (!line->accepted || line->item_id <= 0)
    {
        return;
    }

    for (const auto& existing : state.edited.lines)
    {
        if (existing.item_id == line->item_id)
        {
            gui_warn(state.window, "Эта позиция уже есть в заказе — измените количество.");
            return;
        }
    }

    const Item* found = nullptr;
    for (const auto& item : state.items)
    {
        if (item.id == line->item_id)
        {
            found = &item;
            break;
        }
    }
    if (found == nullptr)
    {
        return;
    }

    Order copy = state.edited;
    OrderLine added;
    added.item_id = found->id;
    added.article = found->article;
    added.name = found->name;
    added.unit = found->unit;
    added.quantity = line->qty;
    added.unit_price_cents = found->price_cents;
    added.discount_hundredths = found->discount_hundredths;
    copy.lines.push_back(added);
    std::string error;
    if (!order_check_stock(*app().db, copy, state.is_new ? nullptr : &state.original, error))
    {
        gui_error(state.window, error);
        return;
    }
    state.edited = copy;
    order_lines_fill(state);
}

void order_change_quantity(OrderForm& state)
{
    int index = gui_list_selected(state.list);
    if (index < 0 || index >= static_cast<int>(state.edited.lines.size()))
    {
        gui_warn(state.window, "Выберите строку заказа.");
        return;
    }
    std::wstring value = std::to_wstring(state.edited.lines[static_cast<size_t>(index)].quantity);
    if (!gui_input(state.window, L"Количество", L"Новое количество:", value))
    {
        return;
    }
    if (value.empty())
    {
        return;
    }
    for (wchar_t ch : value)
    {
        if (ch < L'0' || ch > L'9')
        {
            gui_warn(state.window, "Количество — целое число.");
            return;
        }
    }
    if (value.size() > 6)
    {
        gui_warn(state.window, "Количество должно быть от 1 до 100000.");
        return;
    }
    int qty = std::stoi(value);
    if (qty <= 0 || qty > 100000)
    {
        gui_warn(state.window, "Количество должно быть от 1 до 100000.");
        return;
    }
    Order copy = state.edited;
    copy.lines[static_cast<size_t>(index)].quantity = qty;
    std::string error;
    if (!order_check_stock(*app().db, copy, state.is_new ? nullptr : &state.original, error))
    {
        gui_error(state.window, error);
        return;
    }
    state.edited = copy;
    order_lines_fill(state);
}

void order_remove_line(OrderForm& state)
{
    int index = gui_list_selected(state.list);
    if (index < 0 || index >= static_cast<int>(state.edited.lines.size()))
    {
        gui_warn(state.window, "Выберите строку заказа.");
        return;
    }
    state.edited.lines.erase(state.edited.lines.begin() + index);
    order_lines_fill(state);
}

void order_save(OrderForm& state)
{
    Order updated = state.edited;
    updated.number = trim(to_utf8(gui_text_of(state.number)));
    std::string iso;
    std::string date_text = trim(to_utf8(gui_text_of(state.order_date)));
    if (!parse_date_ddmmyyyy(date_text, iso))
    {
        gui_warn(state.window, "Дата заказа должна быть в формате дд.мм.гггг.");
        return;
    }
    updated.order_date = iso;
    std::string delivery_text = trim(to_utf8(gui_text_of(state.delivery_date)));
    if (delivery_text.empty())
    {
        updated.delivery_date.clear();
    }
    else if (!parse_date_ddmmyyyy(delivery_text, iso))
    {
        gui_warn(state.window, "Дата доставки должна быть в формате дд.мм.гггг.");
        return;
    }
    else
    {
        updated.delivery_date = iso;
    }
    updated.pickup_code = trim(to_utf8(gui_text_of(state.pickup_code)));
    updated.customer_id = gui_combo_data(state.customer);
    updated.customer_name = ref_name(state.clients, updated.customer_id);
    updated.status_id = gui_combo_data(state.status);
    updated.status = ref_name(state.statuses, updated.status_id);
    updated.pickup_id = gui_combo_data(state.pickup);
    updated.pickup_address = ref_name(state.points, updated.pickup_id);
    updated.total_cents = order_total(updated.lines);

    if (!state.is_new && order_status_is_final(state.original))
    {
        std::string question = "Заказ в конечном статусе «" + state.original.status + "». Сохранить изменения?";
        if (!gui_confirm(state.window, question))
        {
            return;
        }
    }

    std::string error;
    bool ok = false;
    if (state.is_new)
    {
        ok = order_create(*app().db, updated, app().user.id, *app().history, error);
    }
    else
    {
        ok = order_update(*app().db, state.original, updated, app().user.id, *app().history, error);
    }
    if (!ok)
    {
        gui_error(state.window, error);
        return;
    }
    state.edited = updated;
    state.done = true;
    gui_info(state.window, (state.is_new ? "Заказ создан. Итого: " : "Заказ сохранён. Итого: ") +
                               format_money(updated.total_cents));
    DestroyWindow(state.window);
}

void order_window(const Order& source, bool is_new, HWND owner)
{
    auto state = std::make_shared<OrderForm>();
    state->original = source;
    state->edited = source;
    state->is_new = is_new;
    state->can_edit = app().user.role == "admin";

    std::string error;
    if (!load_clients(*app().db, state->clients, error) || !load_statuses(*app().db, state->statuses, error) ||
        !load_pickup_points(*app().db, state->points, error))
    {
        gui_error(owner, error.empty() ? "Не удалось загрузить справочники." : error);
        return;
    }

    CatalogFilter filter;
    filter.limit = 1000;
    int total = 0;
    load_items(*app().db, filter, state->items, total, error);

    if (is_new)
    {
        state->edited.number = order_suggest_number(*app().db);
        state->edited.order_date = today_iso();
        state->edited.pickup_code = random_code(4);
        if (!state->statuses.empty())
        {
            state->edited.status_id = state->statuses.front().id;
            state->edited.status = state->statuses.front().name;
        }
        if (!state->clients.empty())
        {
            state->edited.customer_id = state->clients.front().id;
            state->edited.customer_name = state->clients.front().name;
        }
        if (!state->points.empty())
        {
            state->edited.pickup_id = state->points.front().id;
            state->edited.pickup_address = state->points.front().name;
        }
    }

    std::wstring title = is_new ? L"Новый заказ" : L"Заказ " + to_wide(state->edited.number);
    state->window = gui_window(title, 1060, 560,
                               [state](HWND window, UINT message, WPARAM wparam, LPARAM lparam) -> LRESULT
                               {
                                   if (message == WM_COMMAND)
                                   {
                                       int id = LOWORD(wparam);
                                       if (id == 5101 && state->can_edit)
                                       {
                                           order_add_line(*state);
                                           return 0;
                                       }
                                       if (id == 5102 && state->can_edit)
                                       {
                                           order_change_quantity(*state);
                                           return 0;
                                       }
                                       if (id == 5103 && state->can_edit)
                                       {
                                           order_remove_line(*state);
                                           return 0;
                                       }
                                       if (id == 5104 && state->can_edit)
                                       {
                                           order_save(*state);
                                           return 0;
                                       }
                                       if (id == 5105)
                                       {
                                           DestroyWindow(window);
                                           return 0;
                                       }
                                   }
                                   if (message == WM_CLOSE)
                                   {
                                       DestroyWindow(window);
                                       return 0;
                                   }
                                   return DefWindowProcW(window, message, wparam, lparam);
                               },
                               owner);
    if (state->window == nullptr)
    {
        return;
    }

    gui_text(state->window, L"Номер:", 20, 20, 55, 20);
    state->number = gui_edit(state->window, 5201, to_wide(state->edited.number), 80, 16, 150, 26,
                             is_new ? ES_AUTOHSCROLL : ES_AUTOHSCROLL | ES_READONLY);
    gui_text(state->window, L"Дата:", 250, 20, 40, 20);
    state->order_date = gui_edit(state->window, 5202, to_wide(iso_to_display(state->edited.order_date)), 295, 16,
                                 110, 26);
    gui_text(state->window, L"Доставка:", 420, 20, 65, 20);
    state->delivery_date = gui_edit(state->window, 5203, to_wide(iso_to_display(state->edited.delivery_date)), 490,
                                    16, 110, 26);
    gui_text(state->window, L"Код:", 615, 20, 35, 20);
    state->pickup_code = gui_edit(state->window, 5204, to_wide(state->edited.pickup_code), 655, 16, 90, 26);

    gui_text(state->window, L"Клиент:", 20, 56, 55, 20);
    state->customer = gui_combo(state->window, 5205, 80, 52, 300, 250);
    gui_combo_fill(state->customer, state->clients, L"");
    gui_combo_select(state->customer, state->edited.customer_id);

    gui_text(state->window, L"Статус:", 395, 56, 55, 20);
    state->status = gui_combo(state->window, 5206, 455, 52, 160, 200);
    gui_combo_fill(state->status, state->statuses, L"");
    gui_combo_select(state->status, state->edited.status_id);

    gui_text(state->window, L"Пункт:", 630, 56, 55, 20);
    state->pickup = gui_combo(state->window, 5207, 690, 52, 350, 250);
    gui_combo_fill(state->pickup, state->points, L"");
    gui_combo_select(state->pickup, state->edited.pickup_id);

    state->list = gui_list(state->window, 5208, 20, 95, 1020, 350);
    gui_list_columns(state->list,
                     {{L"№", 45},
                      {L"Артикул", 90},
                      {L"Наименование", 330},
                      {L"Кол-во", 70},
                      {L"Цена", 110},
                      {L"Скидка", 70},
                      {L"Сумма", 120},
                      {L"Ед.", 60}});

    state->total = gui_text(state->window, L"", 20, 452, 600, 20);
    state->add_button = gui_button(state->window, 5101, L"Добавить позицию", 20, 485, 150, 32);
    state->qty_button = gui_button(state->window, 5102, L"Изменить кол-во", 180, 485, 140, 32);
    state->delete_button = gui_button(state->window, 5103, L"Удалить позицию", 330, 485, 140, 32);
    state->save_button = gui_button(state->window, 5104, L"Сохранить", 760, 485, 130, 32, true);
    gui_button(state->window, 5105, L"◀ Назад", 900, 485, 130, 32);

    if (!state->can_edit)
    {
        EnableWindow(state->order_date, FALSE);
        EnableWindow(state->delivery_date, FALSE);
        EnableWindow(state->pickup_code, FALSE);
        EnableWindow(state->customer, FALSE);
        EnableWindow(state->status, FALSE);
        EnableWindow(state->pickup, FALSE);
        EnableWindow(state->add_button, FALSE);
        EnableWindow(state->qty_button, FALSE);
        EnableWindow(state->delete_button, FALSE);
        EnableWindow(state->save_button, FALSE);
    }

    order_lines_fill(*state);
    gui_modal(state->window);
}
}

void gui_orders()
{
    auto state = std::make_shared<OrdersState>();
    state->admin = app().user.role == "admin";

    state->window = gui_window(gui_screen_title(L"Заказы"), 1080, 600,
                               [state](HWND window, UINT message, WPARAM wparam, LPARAM lparam) -> LRESULT
                               {
                                   if (message == WM_COMMAND)
                                   {
                                       int id = LOWORD(wparam);
                                       if (id == ID_OPEN)
                                       {
                                           int order_id = static_cast<int>(gui_list_selected_data(state->list));
                                           if (order_id <= 0)
                                           {
                                               gui_warn(window, "Выберите заказ в списке.");
                                               return 0;
                                           }
                                           Order order;
                                           std::string error;
                                           if (!order_load(*app().db, order_id, order, error))
                                           {
                                               gui_error(window, error);
                                               return 0;
                                           }
                                           order_window(order, false, window);
                                           orders_refresh(*state);
                                           return 0;
                                       }
                                       if (id == ID_ADD && state->admin)
                                       {
                                           Order order;
                                           order_window(order, true, window);
                                           orders_refresh(*state);
                                           return 0;
                                       }
                                       if (id == ID_DELETE && state->admin)
                                       {
                                           int order_id = static_cast<int>(gui_list_selected_data(state->list));
                                           if (order_id <= 0)
                                           {
                                               gui_warn(window, "Выберите заказ в списке.");
                                               return 0;
                                           }
                                           Order order;
                                           std::string error;
                                           if (!order_load(*app().db, order_id, order, error))
                                           {
                                               gui_error(window, error);
                                               return 0;
                                           }
                                           if (!gui_confirm(window, "Удалить заказ " + order.number +
                                                                        "? Остатки будут восстановлены."))
                                           {
                                               return 0;
                                           }
                                           if (order_delete(*app().db, order.id, app().user.id, *app().history,
                                                            error))
                                           {
                                               gui_info(window, "Заказ удалён, остатки восстановлены.");
                                               orders_refresh(*state);
                                           }
                                           else
                                           {
                                               gui_error(window, error);
                                           }
                                           return 0;
                                       }
                                       if (id == ID_REFRESH)
                                       {
                                           orders_refresh(*state);
                                           return 0;
                                       }
                                       if (id == ID_PREV && state->page > 0)
                                       {
                                           --state->page;
                                           orders_refresh(*state);
                                           return 0;
                                       }
                                       if (id == ID_NEXT)
                                       {
                                           ++state->page;
                                           orders_refresh(*state);
                                           return 0;
                                       }
                                       if (id == ID_CLOSE)
                                       {
                                           DestroyWindow(window);
                                           return 0;
                                       }
                                   }
                                   if (message == WM_NOTIFY)
                                   {
                                       NMHDR* header = reinterpret_cast<NMHDR*>(lparam);
                                       if (header->idFrom == ID_ORDERS_LIST && header->code == NM_DBLCLK)
                                       {
                                           int order_id = static_cast<int>(gui_list_selected_data(state->list));
                                           if (order_id > 0)
                                           {
                                               Order order;
                                               std::string error;
                                               if (order_load(*app().db, order_id, order, error))
                                               {
                                                   order_window(order, false, window);
                                                   orders_refresh(*state);
                                               }
                                           }
                                           return 0;
                                       }
                                   }
                                   if (message == WM_CLOSE)
                                   {
                                       DestroyWindow(window);
                                       return 0;
                                   }
                                   return DefWindowProcW(window, message, wparam, lparam);
                               });
    if (state->window == nullptr)
    {
        return;
    }

    state->list = gui_list(state->window, ID_ORDERS_LIST, 20, 20, 1040, 460);
    gui_list_columns(state->list,
                     {{L"Номер", 80},
                      {L"Дата", 90},
                      {L"Статус", 110},
                      {L"Клиент", 220},
                      {L"Сумма", 120},
                      {L"Доставка", 90},
                      {L"Пункт выдачи", 300}});
    state->info = gui_text(state->window, L"", 20, 496, 500, 20);
    state->prev = gui_button(state->window, ID_PREV, L"◀ Назад", 520, 490, 110, 30);
    state->next = gui_button(state->window, ID_NEXT, L"Вперёд ▶", 640, 490, 110, 30);
    gui_button(state->window, ID_OPEN, L"Открыть", 760, 490, 110, 30);
    if (state->admin)
    {
        gui_button(state->window, ID_ADD, L"Добавить", 20, 530, 120, 30);
        gui_button(state->window, ID_DELETE, L"Удалить", 150, 530, 120, 30);
        gui_button(state->window, ID_REFRESH, L"Обновить", 280, 530, 120, 30);
    }
    gui_button(state->window, ID_CLOSE, L"◀ Назад", 940, 530, 120, 30);

    orders_refresh(*state);
    gui_modal(state->window);
}
