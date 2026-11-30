// Назначение: экран управления позициями каталога (роль администратора).
// Автор: студент, 30.11.2026.

#include "screens.h"

#include "catalog.h"
#include "image_tools.h"
#include "items.h"
#include "money.h"
#include "refs.h"
#include "text.h"
#include "ui.h"

#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace
{
std::string keep_suffix(const std::string& current)
{
    return current.empty() ? std::string() : " [" + current + "]";
}

bool ask_money(const std::string& label, long long& value)
{
    std::string text = read_text("  " + label + " [" + format_money(value) + "]: ");
    if (text.empty())
    {
        return true;
    }
    bool ok = false;
    long long parsed = parse_money(text, ok);
    if (!ok)
    {
        print_warn("Неверная сумма. Пример: 18990.50");
        return false;
    }
    value = parsed;
    return true;
}

bool ask_percent(const std::string& label, int& value)
{
    std::string text = read_text("  " + label + " [" + format_percent(value) + "]: ");
    if (text.empty())
    {
        return true;
    }
    bool ok = false;
    int parsed = parse_percent(text, ok);
    if (!ok)
    {
        print_warn("Скидка должна быть числом от 0 до 100.");
        return false;
    }
    value = parsed;
    return true;
}

bool ask_int(const std::string& label, int& value, int min_value, int max_value)
{
    std::string text = read_text("  " + label + " [" + std::to_string(value) + "]: ");
    if (text.empty())
    {
        return true;
    }
    for (char ch : text)
    {
        if (ch < '0' || ch > '9')
        {
            print_warn("Введите целое число.");
            return false;
        }
    }
    int parsed = std::atoi(text.c_str());
    if (parsed < min_value || parsed > max_value)
    {
        print_warn("Допустимый диапазон: " + std::to_string(min_value) + ".." + std::to_string(max_value) + ".");
        return false;
    }
    value = parsed;
    return true;
}

int pick_ref_keep(const std::vector<RefItem>& items, const std::string& title, int current)
{
    print_refs(items, title);
    int choice = read_int("  Номер (0 — оставить текущее): ", 0, static_cast<int>(items.size()));
    if (choice <= 0)
    {
        return current;
    }
    return items[static_cast<size_t>(choice - 1)].id;
}

bool load_form_refs(Db& db, std::vector<RefItem>& categories, std::vector<RefItem>& manufacturers,
                    std::vector<RefItem>& suppliers, std::vector<RefItem>& units)
{
    std::string error;
    return load_categories(db, categories, error) && load_manufacturers(db, manufacturers, error) &&
           load_suppliers(db, suppliers, error) && load_units(db, units, error);
}

bool item_form(Db& db, const Config& config, Item& item, bool is_new)
{
    std::cout << "  Поля со * обязательны. Пустой ввод оставляет текущее значение.\n";
    std::string article = read_text("  Артикул*" + keep_suffix(item.article) + ": ");
    if (article.empty())
    {
        if (is_new)
        {
            return false;
        }
    }
    else
    {
        item.article = article;
    }

    std::string name = read_text("  Наименование*" + keep_suffix(item.name) + ": ");
    if (!name.empty())
    {
        item.name = name;
    }
    if (item.name.empty())
    {
        print_error("Наименование обязательно.");
        return false;
    }
    std::string description = read_text("  Описание" + keep_suffix(item.description) + ": ");
    if (!description.empty())
    {
        item.description = description;
    }

    std::vector<RefItem> categories;
    std::vector<RefItem> manufacturers;
    std::vector<RefItem> suppliers;
    std::vector<RefItem> units;
    if (!load_form_refs(db, categories, manufacturers, suppliers, units))
    {
        print_error("Не удалось загрузить справочники.");
        return false;
    }
    item.category_id = pick_ref_keep(categories, "Категории:", item.category_id);
    item.manufacturer_id = pick_ref_keep(manufacturers, "Производители:", item.manufacturer_id);
    item.supplier_id = pick_ref_keep(suppliers, "Поставщики:", item.supplier_id);
    item.unit_id = pick_ref_keep(units, "Единицы измерения:", item.unit_id);

    if (!ask_money("Цена", item.price_cents) || !ask_int("Количество на складе", item.stock_qty, 0, 1000000) ||
        !ask_percent("Скидка, %", item.discount_hundredths))
    {
        return false;
    }
    std::string image = read_text("  Файл фото (путь к файлу; 0 — убрать)" + keep_suffix(item.image_path) + ": ");
    if (image == "0")
    {
        item.image_path.clear();
    }
    else if (!image.empty())
    {
        std::string stored;
        std::string image_error;
        if (!image_upload(config, image, stored, image_error))
        {
            print_error(image_error);
            return false;
        }
        item.image_path = stored;
        print_info("Изображение приведено к 300×200: " + stored);
    }

    std::string error;
    if (!validate_item(item, error))
    {
        print_error(error);
        return false;
    }
    return true;
}

std::string read_file_bytes(const std::string& path)
{
    std::ifstream file(path, std::ios::binary);
    if (!file.good())
    {
        return std::string();
    }
    return std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
}

void add_item_flow(Db& db, const Config& config, const User& user, History& history)
{
    Item item;
    if (!item_form(db, config, item, true))
    {
        print_warn("Добавление отменено.");
        pause_screen();
        return;
    }
    std::string error;
    if (item_create(db, item, user.id, history, error))
    {
        print_ok("Позиция " + item.article + " добавлена.");
    }
    else
    {
        if (!item.image_path.empty())
        {
            image_remove(config, item.image_path);
        }
        print_error(error);
    }
    pause_screen();
}

void edit_item_flow(Db& db, const Config& config, const User& user, History& history)
{
    std::string article = read_text("  Артикул для изменения (0 — отмена): ");
    if (article.empty() || article == "0")
    {
        return;
    }
    Item original;
    std::string error;
    if (!item_load_by_article(db, article, original, error))
    {
        print_error(error);
        pause_screen();
        return;
    }
    Item updated = original;
    if (!item_form(db, config, updated, false))
    {
        print_warn("Изменение отменено.");
        pause_screen();
        return;
    }

    FileRestore image_restore;
    if (original.image_path != updated.image_path && !original.image_path.empty())
    {
        image_restore.path = image_full_path(config, original.image_path);
        image_restore.bytes = read_file_bytes(image_restore.path);
    }

    if (item_update(db, original, updated, image_restore, user.id, history, error))
    {
        if (original.image_path != updated.image_path)
        {
            image_remove(config, original.image_path);
        }
        print_ok("Позиция сохранена.");
    }
    else
    {
        if (original.image_path != updated.image_path)
        {
            image_remove(config, updated.image_path);
        }
        print_error(error);
    }
    pause_screen();
}

void delete_item_flow(Db& db, const User& user, History& history)
{
    std::string article = read_text("  Артикул для удаления (0 — отмена): ");
    if (article.empty() || article == "0")
    {
        return;
    }
    Item item;
    std::string error;
    if (!item_load_by_article(db, article, item, error))
    {
        print_error(error);
        pause_screen();
        return;
    }
    std::cout << "  Будет удалена позиция: " << item.article << " — " << item.name << "\n";
    if (!ask_yes_no("Удалить позицию?"))
    {
        return;
    }
    if (item_delete(db, item.id, user.id, history, error))
    {
        print_ok("Позиция удалена.");
    }
    else
    {
        print_error(error);
    }
    pause_screen();
}
} // namespace

void items_screen(Db& db, const User& user, History& history, const Config& config)
{
    const int kPageSize = 10;
    int page = 0;
    for (;;)
    {
        CatalogFilter filter;
        filter.limit = kPageSize;
        filter.offset = page * kPageSize;
        std::vector<Item> items;
        int total = 0;
        std::string error;
        if (!load_items(db, filter, items, total, error))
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
        print_app_header("Позиции каталога", user.full_name);
        std::cout << "  Всего позиций: " << total << ", страница " << (page + 1) << " из " << pages << "\n\n";
        int number = page * kPageSize + 1;
        for (const auto& item : items)
        {
            std::cout << "  " << number++ << ". " << item.article << " | " << item.name << " | остаток "
                      << item.stock_qty << " | скидка " << format_percent(item.discount_hundredths) << "\n";
        }
        if (items.empty())
        {
            print_warn("Позиций пока нет.");
        }
        std::cout << "\n  n — следующая, p — предыдущая, 0 — назад\n";
        std::cout << "  1 — добавить товар, 2 — изменить, 3 — удалить\n";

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
            add_item_flow(db, config, user, history);
        }
        else if (command == "2")
        {
            edit_item_flow(db, config, user, history);
        }
        else if (command == "3")
        {
            delete_item_flow(db, user, history);
        }
        else
        {
            print_warn("Неизвестная команда.");
            pause_screen();
        }
    }
}
