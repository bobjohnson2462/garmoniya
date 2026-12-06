#include "gui.h"

#include <fstream>
#include <memory>

namespace
{
const int kPageSize = 10;

enum
{
    ID_SEARCH = 1001,
    ID_SUPPLIER,
    ID_DISCOUNT,
    ID_SORT,
    ID_FIND,
    ID_RESET,
    ID_LIST,
    ID_INFO,
    ID_PREV,
    ID_NEXT,
    ID_DETAILS,
    ID_CLOSE
};

struct CatalogState
{
    HWND window = nullptr;
    HWND search = nullptr;
    HWND supplier = nullptr;
    HWND discount = nullptr;
    HWND sort = nullptr;
    HWND list = nullptr;
    HWND info = nullptr;
    HWND prev = nullptr;
    HWND next = nullptr;
    std::vector<RefItem> suppliers;
    CatalogFilter filter;
    int page = 0;
    bool can_filter = false;
};

void catalog_refresh(CatalogState& state)
{
    std::string error;
    state.filter.offset = state.page * state.filter.limit;
    std::vector<Item> items;
    int total = 0;
    if (!load_items(*app().db, state.filter, items, total, error))
    {
        gui_error(state.window, error);
        return;
    }
    int pages = total == 0 ? 1 : (total + state.filter.limit - 1) / state.filter.limit;
    if (state.page >= pages)
    {
        state.page = pages - 1;
        state.filter.offset = state.page * state.filter.limit;
        if (!load_items(*app().db, state.filter, items, total, error))
        {
            gui_error(state.window, error);
            return;
        }
    }

    gui_list_clear(state.list);
    int number = state.page * state.filter.limit + 1;
    for (const auto& item : items)
    {
        long long price = final_price(item.price_cents, item.discount_hundredths);
        std::wstring status;
        if (item.stock_qty == 0)
        {
            status = L"нет на складе";
        }
        else if (item.discount_hundredths > 2500)
        {
            status = L"скидка выше 25%";
        }
        gui_list_add(state.list,
                     {std::to_wstring(number++), to_wide(item.article), to_wide(item.category), to_wide(item.name),
                      to_wide(item.manufacturer), to_wide(item.supplier), to_wide(format_money(price)),
                      to_wide(format_percent(item.discount_hundredths)), std::to_wstring(item.stock_qty), status},
                     item.id);
    }
    gui_set_text(state.info, L"Страница " + std::to_wstring(state.page + 1) + L" из " + std::to_wstring(pages) +
                                 L", всего позиций: " + std::to_wstring(total));
    EnableWindow(state.prev, state.page > 0);
    EnableWindow(state.next, state.page + 1 < pages);
}

void catalog_details(CatalogState& state)
{
    int id = static_cast<int>(gui_list_selected_data(state.list));
    if (id <= 0)
    {
        gui_warn(state.window, "Выберите позицию в списке.");
        return;
    }
    Item item;
    std::string error;
    if (!item_load(*app().db, id, item, error))
    {
        gui_error(state.window, error);
        return;
    }
    std::wstring text = to_wide(item.category) + L" | " + to_wide(item.name) + L"\n\n";
    text += L"Артикул: " + to_wide(item.article) + L"\n";
    text += L"Производитель: " + to_wide(item.manufacturer) + L"\n";
    text += L"Поставщик: " + to_wide(item.supplier) + L"\n";
    text += L"Описание: " + (item.description.empty() ? std::wstring(L"—") : to_wide(item.description)) + L"\n";
    text += L"Фото: " + (item.image_path.empty() ? std::wstring(L"picture.png (заглушка)")
                                                   : to_wide(item.image_path)) +
            L"\n";
    if (item.discount_hundredths > 0)
    {
        text += L"Старая цена: " + to_wide(format_money(item.price_cents)) + L"\n";
        text += L"Цена со скидкой: " +
                to_wide(format_money(final_price(item.price_cents, item.discount_hundredths))) + L"\n";
        text += L"Скидка: " + to_wide(format_percent(item.discount_hundredths)) + L"\n";
    }
    else
    {
        text += L"Цена: " + to_wide(format_money(item.price_cents)) + L"\n";
    }
    text += L"Единица: " + to_wide(item.unit) + L"\n";
    text += L"Остаток: " + std::to_wstring(item.stock_qty) + L"\n";
    if (item.stock_qty == 0)
    {
        text += L"Нет на складе\n";
    }
    if (item.discount_hundredths > 2500)
    {
        text += L"Скидка выше порога 25%\n";
    }
    MessageBoxW(state.window, text.c_str(), L"Карточка позиции", MB_OK | MB_ICONINFORMATION);
}

struct ItemForm
{
    HWND window = nullptr;
    HWND article = nullptr;
    HWND name = nullptr;
    HWND description = nullptr;
    HWND category = nullptr;
    HWND manufacturer = nullptr;
    HWND supplier = nullptr;
    HWND unit = nullptr;
    HWND price = nullptr;
    HWND stock = nullptr;
    HWND discount = nullptr;
    HWND image = nullptr;
    Item item;
    std::vector<RefItem> categories;
    std::vector<RefItem> manufacturers;
    std::vector<RefItem> suppliers;
    std::vector<RefItem> units;
    bool is_new = false;
    bool image_changed = false;
    bool remove_image = false;
    std::string new_image;
    bool done = false;
};

void image_display(ItemForm& state)
{
    if (state.image_changed)
    {
        gui_set_text(state.image, state.remove_image ? L"(изображение будет удалено)" : to_wide(state.new_image));
    }
    else
    {
        gui_set_text(state.image, to_wide(state.item.image_path));
    }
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

void item_save(ItemForm& state)
{
    Item updated = state.item;
    updated.article = trim(to_utf8(gui_text_of(state.article)));
    updated.name = trim(to_utf8(gui_text_of(state.name)));
    updated.description = trim(to_utf8(gui_text_of(state.description)));
    updated.category_id = gui_combo_data(state.category);
    updated.manufacturer_id = gui_combo_data(state.manufacturer);
    updated.supplier_id = gui_combo_data(state.supplier);
    updated.unit_id = gui_combo_data(state.unit);

    bool ok = false;
    updated.price_cents = parse_money(to_utf8(gui_text_of(state.price)), ok);
    if (!ok)
    {
        gui_warn(state.window, "Неверная цена. Пример: 18990.50");
        return;
    }
    int stock = 0;
    std::wstring stock_text = gui_text_of(state.stock);
    if (stock_text.empty() || stock_text.size() > 6)
    {
        gui_warn(state.window, "Укажите количество на складе (целое число).");
        return;
    }
    for (wchar_t ch : stock_text)
    {
        if (ch < L'0' || ch > L'9')
        {
            gui_warn(state.window, "Количество на складе — целое число.");
            return;
        }
    }
    stock = std::stoi(stock_text);
    updated.stock_qty = stock;
    int discount = parse_percent(to_utf8(gui_text_of(state.discount)), ok);
    if (!ok)
    {
        gui_warn(state.window, "Скидка должна быть числом от 0 до 100.");
        return;
    }
    updated.discount_hundredths = discount;

    std::string error;
    if (!validate_item(updated, error))
    {
        gui_error(state.window, error);
        return;
    }

    if (state.image_changed)
    {
        if (state.remove_image)
        {
            updated.image_path.clear();
        }
        else if (!state.new_image.empty())
        {
            std::string stored;
            std::string image_error;
            if (!image_upload(app().config, state.new_image, stored, image_error))
            {
                gui_error(state.window, image_error);
                return;
            }
            updated.image_path = stored;
        }
    }

    if (state.is_new)
    {
        if (item_create(*app().db, updated, app().user.id, *app().history, error))
        {
            state.item = updated;
            state.done = true;
            DestroyWindow(state.window);
            return;
        }
        if (!updated.image_path.empty() && updated.image_path != state.item.image_path)
        {
            image_remove(app().config, updated.image_path);
        }
        gui_error(state.window, error);
        return;
    }

    FileRestore restore;
    if (state.item.image_path != updated.image_path && !state.item.image_path.empty())
    {
        restore.path = image_full_path(app().config, state.item.image_path);
        restore.bytes = read_file_bytes(restore.path);
    }
    if (item_update(*app().db, state.item, updated, restore, app().user.id, *app().history, error))
    {
        if (state.item.image_path != updated.image_path)
        {
            image_remove(app().config, state.item.image_path);
        }
        state.item = updated;
        state.done = true;
        DestroyWindow(state.window);
        return;
    }
    if (state.image_changed && !updated.image_path.empty() && updated.image_path != state.item.image_path)
    {
        image_remove(app().config, updated.image_path);
    }
    gui_error(state.window, error);
}

bool item_form(Item& item, bool is_new, HWND owner)
{
    auto state = std::make_shared<ItemForm>();
    state->item = item;
    state->is_new = is_new;

    std::string error;
    if (!load_categories(*app().db, state->categories, error) ||
        !load_manufacturers(*app().db, state->manufacturers, error) ||
        !load_suppliers(*app().db, state->suppliers, error) || !load_units(*app().db, state->units, error))
    {
        gui_error(owner, error.empty() ? "Не удалось загрузить справочники." : error);
        return false;
    }

    state->window = gui_window(is_new ? L"Новая позиция" : L"Изменение позиции", 640, 460,
                               [state](HWND window, UINT message, WPARAM wparam, LPARAM lparam) -> LRESULT
                               {
                                   if (message == WM_COMMAND)
                                   {
                                       int id = LOWORD(wparam);
                                       if (id == IDOK)
                                       {
                                           item_save(*state);
                                           return 0;
                                       }
                                       if (id == 1001)
                                       {
                                           std::string path;
                                           if (gui_open_file(window, path,
                                                             L"Изображения\0*.png;*.jpg;*.jpeg;*.bmp;*.gif\0"
                                                             L"Все файлы\0*.*\0\0"))
                                           {
                                               state->image_changed = true;
                                               state->remove_image = false;
                                               state->new_image = path;
                                               image_display(*state);
                                           }
                                           return 0;
                                       }
                                       if (id == 1002)
                                       {
                                           state->image_changed = true;
                                           state->remove_image = true;
                                           state->new_image.clear();
                                           image_display(*state);
                                           return 0;
                                       }
                                       if (id == IDCANCEL)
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
        return false;
    }

    gui_text(state->window, L"Артикул*", 20, 24, 110, 20);
    state->article = gui_edit(state->window, 201, to_wide(item.article), 140, 20, 480, 26);
    gui_text(state->window, L"Наименование*", 20, 59, 110, 20);
    state->name = gui_edit(state->window, 202, to_wide(item.name), 140, 55, 480, 26);
    gui_text(state->window, L"Описание", 20, 94, 110, 20);
    state->description = gui_edit(state->window, 203, to_wide(item.description), 140, 90, 480, 26);

    gui_text(state->window, L"Категория*", 20, 129, 110, 20);
    state->category = gui_combo(state->window, 204, 140, 125, 480, 200);
    gui_combo_fill(state->category, state->categories, L"");
    gui_combo_select(state->category, item.category_id);

    gui_text(state->window, L"Производитель*", 20, 164, 110, 20);
    state->manufacturer = gui_combo(state->window, 205, 140, 160, 480, 200);
    gui_combo_fill(state->manufacturer, state->manufacturers, L"");
    gui_combo_select(state->manufacturer, item.manufacturer_id);

    gui_text(state->window, L"Поставщик*", 20, 199, 110, 20);
    state->supplier = gui_combo(state->window, 206, 140, 195, 480, 200);
    gui_combo_fill(state->supplier, state->suppliers, L"");
    gui_combo_select(state->supplier, item.supplier_id);

    gui_text(state->window, L"Единица*", 20, 234, 110, 20);
    state->unit = gui_combo(state->window, 207, 140, 230, 480, 200);
    gui_combo_fill(state->unit, state->units, L"");
    gui_combo_select(state->unit, item.unit_id);

    gui_text(state->window, L"Цена, руб.", 20, 269, 110, 20);
    state->price = gui_edit(state->window, 208, price_text(item.price_cents), 140, 265, 170, 26);
    gui_text(state->window, L"Скидка, %", 330, 269, 90, 20);
    state->discount = gui_edit(state->window, 209, percent_text(item.discount_hundredths), 430, 265, 80, 26);

    gui_text(state->window, L"Остаток", 20, 304, 110, 20);
    state->stock = gui_edit(state->window, 210, std::to_wstring(item.stock_qty), 140, 300, 170, 26);

    gui_text(state->window, L"Фото", 20, 339, 110, 20);
    state->image = gui_edit(state->window, 211, to_wide(item.image_path), 140, 335, 320, 26, ES_READONLY);
    gui_button(state->window, 1001, L"Обзор...", 470, 334, 90, 28);
    gui_button(state->window, 1002, L"Убрать", 568, 334, 52, 28);

    gui_button(state->window, IDOK, L"Сохранить", 320, 400, 140, 32, true);
    gui_button(state->window, IDCANCEL, L"Отмена", 470, 400, 150, 32);
    gui_focus(state->article);
    gui_modal(state->window);

    if (state->done)
    {
        item = state->item;
    }
    return state->done;
}

enum
{
    ID_ADD = 3001,
    ID_EDIT,
    ID_DELETE,
    ID_REFRESH,
    ID_ITEMS_CLOSE,
    ID_ITEMS_LIST,
    ID_ITEMS_INFO
};

struct ItemsState
{
    HWND window = nullptr;
    HWND list = nullptr;
    HWND info = nullptr;
    std::vector<Item> items;
};

void items_refresh(ItemsState& state)
{
    CatalogFilter filter;
    filter.limit = 500;
    filter.offset = 0;
    int total = 0;
    std::string error;
    if (!load_items(*app().db, filter, state.items, total, error))
    {
        gui_error(state.window, error);
        return;
    }
    gui_list_clear(state.list);
    int number = 1;
    for (const auto& item : state.items)
    {
        gui_list_add(state.list,
                     {std::to_wstring(number++), to_wide(item.article), to_wide(item.name), to_wide(item.category),
                      to_wide(format_money(item.price_cents)), to_wide(format_percent(item.discount_hundredths)),
                      std::to_wstring(item.stock_qty), to_wide(item.unit)},
                     item.id);
    }
    std::wstring info = L"Всего позиций: " + std::to_wstring(total);
    if (total > static_cast<int>(state.items.size()))
    {
        info += L" (показаны первые " + std::to_wstring(state.items.size()) + L")";
    }
    gui_set_text(state.info, info);
}

const Item* selected_item(ItemsState& state)
{
    int id = static_cast<int>(gui_list_selected_data(state.list));
    if (id <= 0)
    {
        return nullptr;
    }
    for (const auto& item : state.items)
    {
        if (item.id == id)
        {
            return &item;
        }
    }
    return nullptr;
}
}

void gui_catalog()
{
    bool can_filter = app().user.role == "manager" || app().user.role == "admin";
    auto state = std::make_shared<CatalogState>();
    state->can_filter = can_filter;
    state->filter.limit = kPageSize;

    std::string error;
    if (!load_suppliers(*app().db, state->suppliers, error))
    {
        gui_error(nullptr, error);
        return;
    }

    state->window = gui_window(gui_screen_title(L"Каталог"), 1080, 640,
                               [state](HWND window, UINT message, WPARAM wparam, LPARAM lparam) -> LRESULT
                               {
                                   if (message == WM_COMMAND)
                                   {
                                       int id = LOWORD(wparam);
                                       if (id == ID_FIND && state->can_filter)
                                       {
                                           state->filter.search = gui_utf8_of(state->search);
                                           state->filter.supplier_id = gui_combo_data(state->supplier);
                                           state->filter.discount_mode = gui_combo_data(state->discount);
                                           state->filter.sort_mode = gui_combo_data(state->sort);
                                           state->page = 0;
                                           catalog_refresh(*state);
                                           return 0;
                                       }
                                       if (id == ID_RESET && state->can_filter)
                                       {
                                           state->filter = CatalogFilter();
                                           state->filter.limit = kPageSize;
                                           state->page = 0;
                                           gui_set_text(state->search, L"");
                                           gui_combo_select(state->supplier, 0);
                                           gui_combo_select(state->discount, 0);
                                           gui_combo_select(state->sort, 0);
                                           catalog_refresh(*state);
                                           return 0;
                                       }
                                       if (id == ID_PREV && state->page > 0)
                                       {
                                           --state->page;
                                           catalog_refresh(*state);
                                           return 0;
                                       }
                                       if (id == ID_NEXT)
                                       {
                                           ++state->page;
                                           catalog_refresh(*state);
                                           return 0;
                                       }
                                       if (id == ID_DETAILS)
                                       {
                                           catalog_details(*state);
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
                                       if (header->idFrom == ID_LIST && header->code == NM_DBLCLK)
                                       {
                                           catalog_details(*state);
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

    gui_text(state->window, L"Поиск:", 20, 18, 60, 20);
    state->search = gui_edit(state->window, ID_SEARCH, L"", 80, 14, 260, 26);
    gui_text(state->window, L"Поставщик:", 355, 18, 70, 20);
    state->supplier = gui_combo(state->window, ID_SUPPLIER, 430, 14, 200, 250);
    gui_combo_fill(state->supplier, state->suppliers, L"Все поставщики");

    gui_text(state->window, L"Скидка:", 20, 54, 60, 20);
    state->discount = gui_combo(state->window, ID_DISCOUNT, 80, 50, 180, 160);
    gui_combo_add(state->discount, L"Любая", 0);
    gui_combo_add(state->discount, L"Со скидкой", 1);
    gui_combo_add(state->discount, L"Выше порога 25%", 2);
    SendMessageW(state->discount, CB_SETCURSEL, 0, 0);

    gui_text(state->window, L"Сортировка:", 280, 54, 80, 20);
    state->sort = gui_combo(state->window, ID_SORT, 360, 50, 220, 200);
    gui_combo_add(state->sort, L"По артикулу", 0);
    gui_combo_add(state->sort, L"Остаток по возрастанию", 1);
    gui_combo_add(state->sort, L"Остаток по убыванию", 2);
    gui_combo_add(state->sort, L"Скидка по возрастанию", 3);
    gui_combo_add(state->sort, L"Скидка по убыванию", 4);
    SendMessageW(state->sort, CB_SETCURSEL, 0, 0);

    gui_button(state->window, ID_FIND, L"Найти", 600, 48, 100, 30);
    gui_button(state->window, ID_RESET, L"Сбросить", 710, 48, 110, 30);
    if (!can_filter)
    {
        EnableWindow(state->search, FALSE);
        EnableWindow(state->supplier, FALSE);
        EnableWindow(state->discount, FALSE);
        EnableWindow(state->sort, FALSE);
        EnableWindow(GetDlgItem(state->window, ID_FIND), FALSE);
        EnableWindow(GetDlgItem(state->window, ID_RESET), FALSE);
        gui_text(state->window, L"Поиск, фильтры и сортировка доступны менеджеру и администратору.", 20, 88, 700, 20);
    }

    state->list = gui_list(state->window, ID_LIST, 20, can_filter ? 90 : 114, 1040, can_filter ? 460 : 436);
    gui_list_columns(state->list,
                     {{L"№", 45},
                      {L"Артикул", 90},
                      {L"Категория", 120},
                      {L"Наименование", 220},
                      {L"Производитель", 120},
                      {L"Поставщик", 120},
                      {L"Цена", 100},
                      {L"Скидка", 65},
                      {L"Остаток", 65},
                      {L"Состояние", 130}});
    state->info = gui_text(state->window, L"", 20, 566, 500, 20);
    state->prev = gui_button(state->window, ID_PREV, L"◀ Назад", 520, 560, 110, 30);
    state->next = gui_button(state->window, ID_NEXT, L"Вперёд ▶", 640, 560, 110, 30);
    gui_button(state->window, ID_DETAILS, L"Карточка", 760, 560, 120, 30);
    gui_button(state->window, ID_CLOSE, L"Закрыть", 940, 560, 120, 30);

    catalog_refresh(*state);
    gui_modal(state->window);
}

void gui_items()
{
    auto state = std::make_shared<ItemsState>();
    state->window = gui_window(gui_screen_title(L"Позиции каталога"), 1000, 600,
                               [state](HWND window, UINT message, WPARAM wparam, LPARAM lparam) -> LRESULT
                               {
                                   if (message == WM_COMMAND)
                                   {
                                       int id = LOWORD(wparam);
                                       if (id == ID_ADD)
                                       {
                                           Item item;
                                           if (item_form(item, true, window))
                                           {
                                               items_refresh(*state);
                                           }
                                           return 0;
                                       }
                                       if (id == ID_EDIT)
                                       {
                                           const Item* selected = selected_item(*state);
                                           if (selected == nullptr)
                                           {
                                               gui_warn(window, "Выберите позицию в списке.");
                                               return 0;
                                           }
                                           Item item = *selected;
                                           Item editable;
                                           std::string error;
                                           if (!item_load(*app().db, item.id, editable, error))
                                           {
                                               gui_error(window, error);
                                               return 0;
                                           }
                                           if (item_form(editable, false, window))
                                           {
                                               items_refresh(*state);
                                           }
                                           return 0;
                                       }
                                       if (id == ID_DELETE)
                                       {
                                           const Item* selected = selected_item(*state);
                                           if (selected == nullptr)
                                           {
                                               gui_warn(window, "Выберите позицию в списке.");
                                               return 0;
                                           }
                                           std::wstring question = L"Удалить позицию " + to_wide(selected->article) +
                                                                   L" — " + to_wide(selected->name) + L"?";
                                           if (!gui_confirm(window, to_utf8(question)))
                                           {
                                               return 0;
                                           }
                                           std::string error;
                                           if (item_delete(*app().db, selected->id, app().user.id, *app().history,
                                                           error))
                                           {
                                               gui_info(window, "Позиция удалена.");
                                               items_refresh(*state);
                                           }
                                           else
                                           {
                                               gui_error(window, error);
                                           }
                                           return 0;
                                       }
                                       if (id == ID_REFRESH)
                                       {
                                           items_refresh(*state);
                                           return 0;
                                       }
                                       if (id == ID_ITEMS_CLOSE)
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
                               });
    if (state->window == nullptr)
    {
        return;
    }

    state->list = gui_list(state->window, ID_ITEMS_LIST, 20, 20, 960, 480);
    gui_list_columns(state->list,
                     {{L"№", 45},
                      {L"Артикул", 100},
                      {L"Наименование", 300},
                      {L"Категория", 150},
                      {L"Цена", 120},
                      {L"Скидка", 80},
                      {L"Остаток", 80},
                      {L"Ед.", 60}});
    state->info = gui_text(state->window, L"", 20, 512, 460, 20);
    gui_button(state->window, ID_ADD, L"Добавить", 20, 540, 130, 32);
    gui_button(state->window, ID_EDIT, L"Изменить", 160, 540, 130, 32);
    gui_button(state->window, ID_DELETE, L"Удалить", 300, 540, 130, 32);
    gui_button(state->window, ID_REFRESH, L"Обновить", 440, 540, 130, 32);
    gui_button(state->window, ID_ITEMS_CLOSE, L"Закрыть", 850, 540, 130, 32);

    items_refresh(*state);
    gui_modal(state->window);
}
