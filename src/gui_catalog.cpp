#include "gui.h"

#include <gdiplus.h>
#include <algorithm>
#include <fstream>
#include <memory>

namespace
{
const int kPageSize = 10;
const int kCardHeight = 120;
const int kCardGap = 8;
const wchar_t* kCardClass = L"GarmoniyaCardPanel";

enum
{
    ID_SEARCH = 1001,
    ID_SUPPLIER,
    ID_DISCOUNT,
    ID_SORT,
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
    HWND cards = nullptr;
    HWND info = nullptr;
    HWND prev = nullptr;
    HWND next = nullptr;
    std::vector<RefItem> suppliers;
    std::vector<Item> items;
    std::vector<HBITMAP> images;
    CatalogFilter filter;
    int page = 0;
    int selected = -1;
    int scroll = 0;
    bool can_filter = false;
};

HFONT card_font(bool bold)
{
    static HFONT normal = CreateFontW(-15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                      OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                      DEFAULT_PITCH | FF_DONTCARE, L"Calibri");
    static HFONT bold_font = CreateFontW(-17, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                         OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                         DEFAULT_PITCH | FF_DONTCARE, L"Calibri");
    return bold ? bold_font : normal;
}

void draw_text(HDC dc, HFONT font, COLORREF color, const std::wstring& text, RECT rect, UINT flags)
{
    HGDIOBJ old = SelectObject(dc, font);
    SetTextColor(dc, color);
    SetBkMode(dc, TRANSPARENT);
    DrawTextW(dc, text.c_str(), static_cast<int>(text.size()), &rect, flags);
    SelectObject(dc, old);
}

void free_images(CatalogState& state)
{
    for (HBITMAP image : state.images)
    {
        if (image != nullptr)
        {
            DeleteObject(image);
        }
    }
    state.images.clear();
}

std::string placeholder_image()
{
    return app().config.base_dir + "\\data\\picture.png";
}

void load_images(CatalogState& state)
{
    free_images(state);
    Gdiplus::GdiplusStartupInput input;
    ULONG_PTR token = 0;
    Gdiplus::GdiplusStartup(&token, &input, nullptr);
    std::string stub = placeholder_image();
    for (const auto& item : state.items)
    {
        std::string path = item.image_path.empty() ? stub : image_full_path(app().config, item.image_path);
        HBITMAP image = nullptr;
        Gdiplus::Bitmap source(to_wide(path).c_str());
        if (source.GetLastStatus() == Gdiplus::Ok)
        {
            source.GetHBITMAP(Gdiplus::Color(255, 255, 255), &image);
        }
        if (image == nullptr && path != stub)
        {
            Gdiplus::Bitmap fallback(to_wide(stub).c_str());
            if (fallback.GetLastStatus() == Gdiplus::Ok)
            {
                fallback.GetHBITMAP(Gdiplus::Color(255, 255, 255), &image);
            }
        }
        state.images.push_back(image);
    }
    Gdiplus::GdiplusShutdown(token);
}

void draw_card(HDC dc, const Item& item, HBITMAP image, int left, int top, int width, bool selected)
{
    bool big_discount = item.discount_hundredths > 2500;
    bool out_of_stock = item.stock_qty <= 0;
    COLORREF background = RGB(0xED, 0xE5, 0xE0);
    if (big_discount)
    {
        background = RGB(0x48, 0xA9, 0x99);
    }
    else if (out_of_stock)
    {
        background = RGB(0xB5, 0xDE, 0xF2);
    }

    RECT card = {left, top, left + width, top + kCardHeight};
    HBRUSH brush = CreateSolidBrush(background);
    FillRect(dc, &card, brush);
    DeleteObject(brush);

    HPEN border = CreatePen(PS_SOLID, selected ? 2 : 1, selected ? RGB(0x6E, 0x2C, 0x00) : RGB(0x9A, 0x8C, 0x82));
    HGDIOBJ old_pen = SelectObject(dc, border);
    HGDIOBJ old_brush = SelectObject(dc, GetStockObject(NULL_BRUSH));
    Rectangle(dc, card.left, card.top, card.right, card.bottom);
    SelectObject(dc, old_brush);
    SelectObject(dc, old_pen);
    DeleteObject(border);

    RECT photo = {left + 12, top + 16, left + 144, top + 104};
    HBRUSH white = CreateSolidBrush(RGB(255, 255, 255));
    FillRect(dc, &photo, white);
    DeleteObject(white);
    if (image != nullptr)
    {
        BITMAP info;
        GetObjectW(image, sizeof(info), &info);
        HDC memory = CreateCompatibleDC(dc);
        HGDIOBJ old_image = SelectObject(memory, image);
        SetStretchBltMode(dc, HALFTONE);
        StretchBlt(dc, photo.left, photo.top, photo.right - photo.left, photo.bottom - photo.top, memory, 0, 0,
                   info.bmWidth, info.bmHeight, SRCCOPY);
        SelectObject(memory, old_image);
        DeleteDC(memory);
    }
    else
    {
        draw_text(dc, card_font(false), RGB(0x60, 0x60, 0x60), L"picture.png", photo,
                  DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
    FrameRect(dc, &photo, static_cast<HBRUSH>(GetStockObject(GRAY_BRUSH)));

    int info_left = left + 156;
    int info_right = left + width - 200;
    int y = top + 10;
    std::wstring title = to_wide(item.category) + L" | " + to_wide(item.name);
    RECT line = {info_left, y, info_right, y + 22};
    draw_text(dc, card_font(true), RGB(0x1A, 0x1A, 0x1A), title, line, DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
    y += 24;

    std::wstring description = item.description.empty() ? L"Описание не заполнено" : to_wide(item.description);
    line = {info_left, y, info_right, y + 18};
    draw_text(dc, card_font(false), RGB(0x3A, 0x3A, 0x3A), description, line, DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
    y += 20;

    line = {info_left, y, info_right, y + 18};
    draw_text(dc, card_font(false), RGB(0x1A, 0x1A, 0x1A), L"Производитель: " + to_wide(item.manufacturer), line,
              DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
    y += 18;

    line = {info_left, y, info_right, y + 18};
    draw_text(dc, card_font(false), RGB(0x1A, 0x1A, 0x1A), L"Поставщик: " + to_wide(item.supplier), line,
              DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
    y += 20;

    int x = info_left;
    if (item.discount_hundredths > 0)
    {
        std::wstring old_price = to_wide(format_money(item.price_cents));
        draw_text(dc, card_font(false), RGB(0xC0, 0x39, 0x2B), old_price, {x, y, x + 220, y + 20},
                  DT_LEFT | DT_SINGLELINE);
        SIZE size = {0, 0};
        HGDIOBJ old = SelectObject(dc, card_font(false));
        GetTextExtentPoint32W(dc, old_price.c_str(), static_cast<int>(old_price.size()), &size);
        SelectObject(dc, old);
        HPEN strike = CreatePen(PS_SOLID, 1, RGB(0xC0, 0x39, 0x2B));
        HGDIOBJ old_strike = SelectObject(dc, strike);
        MoveToEx(dc, x, y + size.cy / 2, nullptr);
        LineTo(dc, x + size.cx, y + size.cy / 2);
        SelectObject(dc, old_strike);
        DeleteObject(strike);
        x += size.cx + 12;
    }
    long long shown_price = final_price(item.price_cents, item.discount_hundredths);
    draw_text(dc, card_font(true), RGB(0x1A, 0x1A, 0x1A), to_wide(format_money(shown_price)),
              {x, y, x + 220, y + 20}, DT_LEFT | DT_SINGLELINE);

    std::wstring stock = L"Остаток: " + std::to_wstring(item.stock_qty) + L" " + to_wide(item.unit);
    draw_text(dc, card_font(false), RGB(0x1A, 0x1A, 0x1A), stock, {info_right - 220, y, info_right, y + 20},
              DT_RIGHT | DT_SINGLELINE);

    int discount_left = left + width - 190;
    HPEN separator = CreatePen(PS_SOLID, 1, RGB(0x9A, 0x8C, 0x82));
    HGDIOBJ old_separator = SelectObject(dc, separator);
    MoveToEx(dc, discount_left - 10, top + 12, nullptr);
    LineTo(dc, discount_left - 10, top + kCardHeight - 12);
    SelectObject(dc, old_separator);
    DeleteObject(separator);

    draw_text(dc, card_font(false), RGB(0x1A, 0x1A, 0x1A), L"Скидка",
              {discount_left, top + 10, left + width - 12, top + 28}, DT_CENTER | DT_SINGLELINE);
    draw_text(dc, card_font(true), RGB(0x1A, 0x1A, 0x1A), to_wide(format_percent(item.discount_hundredths)),
              {discount_left, top + 32, left + width - 12, top + 60}, DT_CENTER | DT_SINGLELINE);

    int mark_y = top + kCardHeight - 42;
    if (big_discount)
    {
        draw_text(dc, card_font(false), RGB(0x1A, 0x1A, 0x1A), L"скидка выше 25%",
                  {discount_left, mark_y, left + width - 12, mark_y + 16}, DT_CENTER | DT_SINGLELINE);
        mark_y += 16;
    }
    if (out_of_stock)
    {
        draw_text(dc, card_font(false), RGB(0xC0, 0x39, 0x2B), L"нет на складе",
                  {discount_left, mark_y, left + width - 12, mark_y + 16}, DT_CENTER | DT_SINGLELINE);
    }
}

void paint_cards(HDC dc, RECT area, const CatalogState& state)
{
    HBRUSH background = CreateSolidBrush(RGB(255, 255, 255));
    FillRect(dc, &area, background);
    DeleteObject(background);
    int top = 8 - state.scroll;
    for (size_t index = 0; index < state.items.size(); ++index)
    {
        int card_top = top + static_cast<int>(index) * (kCardHeight + kCardGap);
        if (card_top + kCardHeight <= 0 || card_top >= area.bottom)
        {
            continue;
        }
        HBITMAP image = index < state.images.size() ? state.images[index] : nullptr;
        draw_card(dc, state.items[index], image, 8, card_top, area.right - 28,
                  static_cast<int>(index) == state.selected);
    }
}

LRESULT CALLBACK card_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    auto* state = reinterpret_cast<CatalogState*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    switch (message)
    {
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
    {
        PAINTSTRUCT paint;
        HDC dc = BeginPaint(window, &paint);
        RECT area;
        GetClientRect(window, &area);
        if (state != nullptr)
        {
            paint_cards(dc, area, *state);
        }
        EndPaint(window, &paint);
        return 0;
    }
    case WM_PRINTCLIENT:
    {
        RECT area;
        GetClientRect(window, &area);
        if (state != nullptr)
        {
            paint_cards(reinterpret_cast<HDC>(wparam), area, *state);
        }
        return 0;
    }
    case WM_LBUTTONDOWN:
    {
        if (state == nullptr)
        {
            break;
        }
        int y = static_cast<short>(HIWORD(lparam)) + state->scroll - 8;
        int index = y < 0 ? -1 : y / (kCardHeight + kCardGap);
        if (index >= 0 && index < static_cast<int>(state->items.size()))
        {
            state->selected = index;
            SetFocus(window);
            InvalidateRect(window, nullptr, FALSE);
        }
        return 0;
    }
    case WM_LBUTTONDBLCLK:
        if (state != nullptr)
        {
            SendMessageW(GetParent(window), WM_COMMAND, MAKEWPARAM(ID_DETAILS, 0), 0);
        }
        return 0;
    case WM_MOUSEWHEEL:
    {
        if (state == nullptr)
        {
            break;
        }
        RECT area;
        GetClientRect(window, &area);
        int content = 16 + static_cast<int>(state->items.size()) * (kCardHeight + kCardGap);
        int limit = content > area.bottom ? content - area.bottom : 0;
        state->scroll -= (GET_WHEEL_DELTA_WPARAM(wparam) / WHEEL_DELTA) * 60;
        if (state->scroll < 0)
        {
            state->scroll = 0;
        }
        if (state->scroll > limit)
        {
            state->scroll = limit;
        }
        SetScrollPos(window, SB_VERT, state->scroll, TRUE);
        InvalidateRect(window, nullptr, FALSE);
        return 0;
    }
    case WM_VSCROLL:
    {
        if (state == nullptr)
        {
            break;
        }
        RECT area;
        GetClientRect(window, &area);
        int content = 16 + static_cast<int>(state->items.size()) * (kCardHeight + kCardGap);
        int limit = content > area.bottom ? content - area.bottom : 0;
        int position = state->scroll;
        switch (LOWORD(wparam))
        {
        case SB_LINEUP:
            position -= 40;
            break;
        case SB_LINEDOWN:
            position += 40;
            break;
        case SB_PAGEUP:
            position -= area.bottom;
            break;
        case SB_PAGEDOWN:
            position += area.bottom;
            break;
        case SB_THUMBTRACK:
        case SB_THUMBPOSITION:
            position = HIWORD(wparam);
            break;
        }
        if (position < 0)
        {
            position = 0;
        }
        if (position > limit)
        {
            position = limit;
        }
        state->scroll = position;
        SetScrollPos(window, SB_VERT, position, TRUE);
        InvalidateRect(window, nullptr, FALSE);
        return 0;
    }
    case WM_KEYDOWN:
        if (state != nullptr)
        {
            if (wparam == VK_DOWN || wparam == VK_UP)
            {
                int next = state->selected + (wparam == VK_DOWN ? 1 : -1);
                if (next >= 0 && next < static_cast<int>(state->items.size()))
                {
                    state->selected = next;
                    InvalidateRect(window, nullptr, FALSE);
                }
                return 0;
            }
            if (wparam == VK_RETURN)
            {
                SendMessageW(GetParent(window), WM_COMMAND, MAKEWPARAM(ID_DETAILS, 0), 0);
                return 0;
            }
        }
        break;
    case WM_DESTROY:
        if (state != nullptr)
        {
            free_images(*state);
        }
        return 0;
    }
    return DefWindowProcW(window, message, wparam, lparam);
}

HWND card_panel(HWND parent, int id, int x, int y, int width, int height, CatalogState* state)
{
    static bool registered = false;
    HINSTANCE instance = GetModuleHandleW(nullptr);
    if (!registered)
    {
        WNDCLASSEXW info = {};
        info.cbSize = sizeof(info);
        info.style = CS_DBLCLKS;
        info.lpfnWndProc = card_proc;
        info.hInstance = instance;
        info.hCursor = LoadCursorW(nullptr, IDC_HAND);
        info.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
        info.lpszClassName = kCardClass;
        RegisterClassExW(&info);
        registered = true;
    }
    HWND panel = CreateWindowExW(WS_EX_CLIENTEDGE, kCardClass, L"", WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_TABSTOP,
                                 x, y, width, height, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                                 instance, nullptr);
    if (panel != nullptr)
    {
        SetWindowLongPtrW(panel, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(state));
    }
    return panel;
}

void card_update_scroll(HWND panel, const CatalogState& state)
{
    RECT area;
    GetClientRect(panel, &area);
    int content = 16 + static_cast<int>(state.items.size()) * (kCardHeight + kCardGap);
    SCROLLINFO info = {};
    info.cbSize = sizeof(info);
    info.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
    info.nMin = 0;
    info.nMax = content > 0 ? content - 1 : 0;
    info.nPage = static_cast<UINT>(area.bottom);
    info.nPos = state.scroll;
    SetScrollInfo(panel, SB_VERT, &info, TRUE);
}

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

    state.items = items;
    load_images(state);
    state.selected = -1;
    state.scroll = 0;
    card_update_scroll(state.cards, state);
    InvalidateRect(state.cards, nullptr, TRUE);
    gui_set_text(state.info, L"Страница " + std::to_wstring(state.page + 1) + L" из " + std::to_wstring(pages) +
                                 L", всего позиций: " + std::to_wstring(total));
    EnableWindow(state.prev, state.page > 0);
    EnableWindow(state.next, state.page + 1 < pages);
}

void catalog_details(CatalogState& state)
{
    if (state.selected < 0 || state.selected >= static_cast<int>(state.items.size()))
    {
        gui_warn(state.window, "Выберите карточку позиции.");
        return;
    }
    int id = state.items[static_cast<size_t>(state.selected)].id;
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
    HWND hint = nullptr;
    HWND error_field = nullptr;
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

void form_error(ItemForm& state, HWND field, const std::string& text)
{
    state.error_field = field;
    gui_set_text(state.hint, to_wide(text));
    if (field != nullptr)
    {
        SetFocus(field);
    }
    InvalidateRect(state.window, nullptr, TRUE);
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
    state.error_field = nullptr;
    gui_set_text(state.hint, L"");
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
        form_error(state, state.price, "Неверная цена. Пример: 18990.50");
        return;
    }
    int stock = 0;
    std::wstring stock_text = gui_text_of(state.stock);
    if (stock_text.empty() || stock_text.size() > 6)
    {
        form_error(state, state.stock, "Укажите количество на складе (целое число).");
        return;
    }
    for (wchar_t ch : stock_text)
    {
        if (ch < L'0' || ch > L'9')
        {
            form_error(state, state.stock, "Количество на складе — целое число.");
            return;
        }
    }
    stock = std::stoi(stock_text);
    updated.stock_qty = stock;
    int discount = parse_percent(to_utf8(gui_text_of(state.discount)), ok);
    if (!ok)
    {
        form_error(state, state.discount, "Скидка должна быть числом от 0 до 100.");
        return;
    }
    updated.discount_hundredths = discount;

    std::string error;
    if (!validate_item(updated, error))
    {
        form_error(state, state.article, error);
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
                form_error(state, nullptr, image_error);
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
                                   if (message == WM_CTLCOLORSTATIC)
                                   {
                                       HWND control = reinterpret_cast<HWND>(lparam);
                                       if (control == state->hint)
                                       {
                                           HDC dc = reinterpret_cast<HDC>(wparam);
                                           SetTextColor(dc, RGB(0xC0, 0x39, 0x2B));
                                           SetBkColor(dc, RGB(255, 255, 255));
                                           return reinterpret_cast<LRESULT>(GetStockObject(WHITE_BRUSH));
                                       }
                                   }
                                   if (message == WM_PAINT)
                                   {
                                       PAINTSTRUCT paint;
                                       HDC dc = BeginPaint(window, &paint);
                                       if (state->error_field != nullptr)
                                       {
                                           RECT field;
                                           GetWindowRect(state->error_field, &field);
                                           MapWindowPoints(HWND_DESKTOP, window,
                                                           reinterpret_cast<POINT*>(&field), 2);
                                           HPEN pen = CreatePen(PS_SOLID, 2, RGB(0xC0, 0x39, 0x2B));
                                           HGDIOBJ old_pen = SelectObject(dc, pen);
                                           HGDIOBJ old_brush = SelectObject(dc, GetStockObject(NULL_BRUSH));
                                           Rectangle(dc, field.left - 2, field.top - 2, field.right + 2,
                                                     field.bottom + 2);
                                           SelectObject(dc, old_brush);
                                           SelectObject(dc, old_pen);
                                           DeleteObject(pen);
                                       }
                                       EndPaint(window, &paint);
                                       return 0;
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

    state->hint = gui_text(state->window, L"", 20, 372, 600, 20);
    if (!is_new)
    {
        gui_text(state->window, L"Идентификатор: " + std::to_wstring(item.id) + L" (только чтение)", 140, 2,
                 480, 16);
    }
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
                                       int code = HIWORD(wparam);
                                       bool live = (id == ID_SEARCH && code == EN_CHANGE) ||
                                                   (id == ID_SUPPLIER && code == CBN_SELCHANGE) ||
                                                   (id == ID_DISCOUNT && code == CBN_SELCHANGE) ||
                                                   (id == ID_SORT && code == CBN_SELCHANGE);
                                       if (live && state->can_filter)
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
    gui_text(state->window, L"Поставщик:", 355, 18, 80, 20);
    state->supplier = gui_combo(state->window, ID_SUPPLIER, 440, 14, 180, 250);
    gui_combo_fill(state->supplier, state->suppliers, L"Все поставщики");

    gui_text(state->window, L"Скидка:", 20, 54, 60, 20);
    state->discount = gui_combo(state->window, ID_DISCOUNT, 80, 50, 180, 160);
    gui_combo_add(state->discount, L"Любая", 0);
    gui_combo_add(state->discount, L"Со скидкой", 1);
    gui_combo_add(state->discount, L"Выше порога 25%", 2);
    SendMessageW(state->discount, CB_SETCURSEL, 0, 0);

    gui_text(state->window, L"Сортировка:", 280, 54, 95, 20);
    state->sort = gui_combo(state->window, ID_SORT, 380, 50, 210, 200);
    gui_combo_add(state->sort, L"По артикулу", 0);
    gui_combo_add(state->sort, L"Остаток по возрастанию", 1);
    gui_combo_add(state->sort, L"Остаток по убыванию", 2);
    gui_combo_add(state->sort, L"Скидка по возрастанию", 3);
    gui_combo_add(state->sort, L"Скидка по убыванию", 4);
    SendMessageW(state->sort, CB_SETCURSEL, 0, 0);

    gui_button(state->window, ID_RESET, L"Сбросить", 630, 48, 110, 30);
    if (!can_filter)
    {
        EnableWindow(state->search, FALSE);
        EnableWindow(state->supplier, FALSE);
        EnableWindow(state->discount, FALSE);
        EnableWindow(state->sort, FALSE);
        EnableWindow(GetDlgItem(state->window, ID_RESET), FALSE);
        gui_text(state->window, L"Поиск, фильтры и сортировка доступны менеджеру и администратору.", 20, 88, 700, 20);
    }

    state->cards = card_panel(state->window, ID_LIST, 20, can_filter ? 90 : 114, 1040, can_filter ? 456 : 432,
                              state.get());
    state->info = gui_text(state->window, L"", 140, 566, 360, 20);
    gui_button(state->window, ID_CLOSE, L"◀ Назад", 20, 560, 110, 30);
    state->prev = gui_button(state->window, ID_PREV, L"◀", 520, 560, 44, 30);
    state->next = gui_button(state->window, ID_NEXT, L"▶", 572, 560, 44, 30);
    gui_button(state->window, ID_DETAILS, L"Карточка", 640, 560, 120, 30);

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
                                   if (message == WM_NOTIFY)
                                   {
                                       NMHDR* header = reinterpret_cast<NMHDR*>(lparam);
                                       if (header->idFrom == ID_ITEMS_LIST && header->code == NM_DBLCLK)
                                       {
                                           SendMessageW(window, WM_COMMAND, MAKEWPARAM(ID_EDIT, 0), 0);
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
    gui_button(state->window, ID_ADD, L"Добавить товар", 20, 540, 160, 32);
    gui_button(state->window, ID_EDIT, L"Изменить", 190, 540, 130, 32);
    gui_button(state->window, ID_DELETE, L"Удалить", 330, 540, 130, 32);
    gui_button(state->window, ID_REFRESH, L"Обновить", 470, 540, 130, 32);
    gui_button(state->window, ID_ITEMS_CLOSE, L"◀ Назад", 850, 540, 130, 32);

    items_refresh(*state);
    gui_modal(state->window);
}
