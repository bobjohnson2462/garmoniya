// Назначение: экран каталога с карточками, поиском, фильтрами и сортировкой.
// Автор: студент, 30.11.2026.

#include "screens.h"

#include "catalog.h"
#include "money.h"
#include "refs.h"
#include "text.h"
#include "ui.h"

#include <iostream>
#include <string>
#include <vector>

namespace
{
int card_background(const Item& item)
{
    if (item.discount_hundredths > 2500)
    {
        return ui::kDiscountBackground;
    }
    if (item.stock_qty == 0)
    {
        return ui::kEmptyBackground;
    }
    return 0;
}

void print_card(const Item& item, int number)
{
    int background = card_background(item);
    int foreground = background == 0 ? ui::kDefault : ui::kBlack;
    set_color(foreground, background);
    std::cout << "  -------------------------------------------------------------------------\n";
    std::cout << "  " << number << ". " << item.category << " | " << item.name << "\n";
    if (item.discount_hundredths > 2500)
    {
        std::cout << "      [скидка выше порога 25%]\n";
    }
    if (item.stock_qty == 0)
    {
        std::cout << "      [нет на складе]\n";
    }
    std::cout << "      Фото: " << (item.image_path.empty() ? "picture.png (заглушка)" : item.image_path) << "\n";
    std::cout << "      " << (item.description.empty() ? "—" : item.description) << "\n";
    std::cout << "      Производитель: " << item.manufacturer << " | Поставщик: " << item.supplier << "\n";

    if (item.discount_hundredths > 0)
    {
        set_color(ui::kRed, background);
        std::cout << "      Старая цена: " << format_money(item.price_cents) << "\n";
        set_color(foreground, background);
        std::cout << "      Цена со скидкой: " << format_money(final_price(item.price_cents, item.discount_hundredths))
                  << "\n";
    }
    else
    {
        std::cout << "      Цена: " << format_money(item.price_cents) << "\n";
    }
    std::cout << "      Ед.: " << item.unit << " | Остаток: " << item.stock_qty
              << " | Скидка: " << format_percent(item.discount_hundredths) << "\n";
    std::cout << "  -------------------------------------------------------------------------\n";
    reset_color();
}

std::string supplier_name(const std::vector<RefItem>& suppliers, int supplier_id)
{
    for (const auto& supplier : suppliers)
    {
        if (supplier.id == supplier_id)
        {
            return supplier.name;
        }
    }
    return "все";
}

std::string discount_title(int mode)
{
    if (mode == 1)
    {
        return "со скидкой";
    }
    if (mode == 2)
    {
        return "выше порога 25%";
    }
    return "любая";
}

std::string sort_title(int mode)
{
    switch (mode)
    {
    case 1:
        return "остаток по возрастанию";
    case 2:
        return "остаток по убыванию";
    case 3:
        return "скидка по возрастанию";
    case 4:
        return "скидка по убыванию";
    default:
        return "по артикулу";
    }
}

void draw_catalog(const User& user, const CatalogFilter& filter, const std::vector<RefItem>& suppliers,
                  const std::vector<Item>& items, int total, int page, int pages)
{
    clear_screen();
    print_app_header("Каталог", user.full_name);
    bool can_filter = user.role == "manager" || user.role == "admin";
    if (can_filter)
    {
        std::cout << "  Поиск: \"" << filter.search << "\" | Поставщик: " << supplier_name(suppliers, filter.supplier_id)
                  << " | Скидка: " << discount_title(filter.discount_mode)
                  << " | Сортировка: " << sort_title(filter.sort_mode) << "\n";
    }
    else
    {
        print_info("Просмотр каталога. Поиск, фильтры и сортировка доступны менеджеру и администратору.");
    }
    std::cout << "  Страница " << (page + 1) << " из " << pages << ", всего позиций: " << total << "\n\n";
    if (items.empty())
    {
        print_warn("Ничего не найдено.");
    }
    int number = page * filter.limit + 1;
    for (const auto& item : items)
    {
        print_card(item, number++);
    }
    std::cout << "\n  n — следующая страница, p — предыдущая, 0 — назад";
    if (can_filter)
    {
        std::cout << "\n  1 — поиск, 2 — поставщик, 3 — скидка, 4 — сортировка";
    }
    std::cout << "\n";
}

int read_discount_mode()
{
    std::cout << "    0) любая\n    1) со скидкой\n    2) выше порога 25%\n";
    return read_int("  Режим: ", 0, 2);
}

int read_sort_mode()
{
    std::cout << "    0) по артикулу\n    1) остаток ↑\n    2) остаток ↓\n    3) скидка ↑\n    4) скидка ↓\n";
    return read_int("  Режим: ", 0, 4);
}
} // namespace

void catalog_screen(Db& db, const User& user)
{
    bool can_filter = user.role == "manager" || user.role == "admin";
    std::vector<RefItem> suppliers;
    std::string error;
    if (!load_suppliers(db, suppliers, error))
    {
        print_error(error);
        pause_screen();
        return;
    }

    CatalogFilter filter;
    int page = 0;
    for (;;)
    {
        std::vector<Item> items;
        int total = 0;
        filter.offset = page * filter.limit;
        if (!load_items(db, filter, items, total, error))
        {
            print_error(error);
            pause_screen();
            return;
        }
        int pages = total == 0 ? 1 : (total + filter.limit - 1) / filter.limit;
        draw_catalog(user, filter, suppliers, items, total, page, pages);

        std::string command = read_text("  Команда (0 — назад): ");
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
            continue;
        }
        if (iequals(command, "p"))
        {
            if (page > 0)
            {
                --page;
            }
            continue;
        }
        if (!can_filter)
        {
            print_warn("Доступно: n — следующая, p — предыдущая, 0 — назад.");
            continue;
        }
        if (command == "1")
        {
            filter.search = read_text("  Поиск (пусто — сбросить): ");
            filter.sort_mode = 0;
            page = 0;
        }
        else if (command == "2")
        {
            filter.supplier_id = choose_ref(suppliers, "Поставщики:", true, "Все поставщики");
            page = 0;
        }
        else if (command == "3")
        {
            int mode = read_discount_mode();
            if (mode >= 0)
            {
                filter.discount_mode = mode;
                page = 0;
            }
        }
        else if (command == "4")
        {
            int mode = read_sort_mode();
            if (mode >= 0)
            {
                filter.sort_mode = mode;
                page = 0;
            }
        }
        else
        {
            print_warn("Неизвестная команда.");
            pause_screen();
        }
    }
}
