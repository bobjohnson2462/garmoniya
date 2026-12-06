#include "gui.h"

#include <commdlg.h>
#include <memory>

namespace
{
const wchar_t* kTitle = L"Гармония — Магазин музыкальных инструментов";
const wchar_t* kClassName = L"GarmoniyaWindow";

GuiApp g_app;
HWND g_focus = nullptr;
bool g_class_registered = false;

LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    GuiProc* handler = reinterpret_cast<GuiProc*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (handler != nullptr && *handler)
    {
        if (message == WM_NCDESTROY)
        {
            LRESULT result = (*handler)(window, message, wparam, lparam);
            SetWindowLongPtrW(window, GWLP_USERDATA, 0);
            delete handler;
            return result;
        }
        return (*handler)(window, message, wparam, lparam);
    }
    return DefWindowProcW(window, message, wparam, lparam);
}

void register_class(HINSTANCE instance)
{
    if (g_class_registered)
    {
        return;
    }
    WNDCLASSEXW info = {};
    info.cbSize = sizeof(info);
    info.lpfnWndProc = window_proc;
    info.hInstance = instance;
    info.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    info.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(1));
    info.hIconSm = info.hIcon;
    info.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
    info.lpszClassName = kClassName;
    RegisterClassExW(&info);
    g_class_registered = true;
}

bool extra_schema_present(Db& db)
{
    Rows rows;
    std::string error;
    if (!db.query("SELECT COUNT(*) FROM sys.tables WHERE name = 'system_info'", rows, error))
    {
        return false;
    }
    return !rows.empty() && std::stoi(rows[0][0]) > 0;
}

bool ensure_database(const Config& config)
{
    Db db;
    std::string error;
    if (db.connect(config.connection_string(config.database), error) && schema_present(db) && extra_schema_present(db))
    {
        return true;
    }

    std::wstring message = L"База данных не найдена или её структура неполная.";
    if (!error.empty())
    {
        message += L"\n";
        message += to_wide(error);
    }
    message += L"\n\nСоздать базу данных, структуру и демонстрационные данные?";
    if (MessageBoxW(nullptr, message.c_str(), kTitle, MB_YESNO | MB_ICONQUESTION) != IDYES)
    {
        return false;
    }

    std::string init_message;
    if (!init_database(config, init_message))
    {
        gui_error(nullptr, init_message);
        return false;
    }
    MessageBoxW(nullptr, to_wide(init_message).c_str(), kTitle, MB_OK | MB_ICONINFORMATION);
    return true;
}

std::wstring role_title(const std::string& role)
{
    if (role == "admin")
    {
        return L"Администратор";
    }
    if (role == "manager")
    {
        return L"Менеджер";
    }
    if (role == "client")
    {
        return L"Авторизированный клиент";
    }
    return L"Гость";
}
}

GuiApp& app()
{
    return g_app;
}

HFONT gui_font()
{
    static HFONT font = CreateFontW(-16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                    OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                    DEFAULT_PITCH | FF_DONTCARE, L"Calibri");
    return font;
}

std::wstring gui_screen_title(const wchar_t* screen)
{
    return std::wstring(L"Магазин музыкальных инструментов — ") + screen;
}

HWND gui_window(const std::wstring& title, int width, int height, GuiProc proc, HWND owner)
{
    HINSTANCE instance = g_app.instance != nullptr ? g_app.instance : GetModuleHandleW(nullptr);
    register_class(instance);

    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT rect = {0, 0, width, height};
    AdjustWindowRectEx(&rect, style, FALSE, 0);
    int total_width = rect.right - rect.left;
    int total_height = rect.bottom - rect.top;

    RECT area;
    if (owner != nullptr)
    {
        GetWindowRect(owner, &area);
    }
    else
    {
        SystemParametersInfoW(SPI_GETWORKAREA, 0, &area, 0);
    }
    int x = area.left + ((area.right - area.left) - total_width) / 2;
    int y = area.top + ((area.bottom - area.top) - total_height) / 2;
    if (x < area.left)
    {
        x = area.left;
    }
    if (y < area.top)
    {
        y = area.top;
    }

    GuiProc* holder = new GuiProc(std::move(proc));
    HWND window = CreateWindowExW(0, kClassName, title.c_str(), style, x, y, total_width, total_height, owner,
                                  nullptr, instance, nullptr);
    if (window == nullptr)
    {
        delete holder;
        return nullptr;
    }
    SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(holder));
    return window;
}

void gui_focus(HWND control)
{
    g_focus = control;
}

void gui_modal(HWND window)
{
    if (window == nullptr)
    {
        return;
    }
    HWND owner = GetWindow(window, GW_OWNER);
    if (owner != nullptr)
    {
        EnableWindow(owner, FALSE);
    }
    ShowWindow(window, SW_SHOW);
    UpdateWindow(window);
    HWND focus = g_focus;
    g_focus = nullptr;
    if (focus != nullptr && IsWindow(focus))
    {
        SetFocus(focus);
    }

    MSG message;
    while (IsWindow(window) && GetMessageW(&message, nullptr, 0, 0) > 0)
    {
        if (message.message == WM_QUIT)
        {
            PostQuitMessage(static_cast<int>(message.wParam));
            break;
        }
        if (!IsDialogMessageW(window, &message))
        {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }
    if (owner != nullptr && IsWindow(owner))
    {
        EnableWindow(owner, TRUE);
        SetActiveWindow(owner);
    }
}

HWND gui_text(HWND parent, const std::wstring& text, int x, int y, int width, int height, DWORD style)
{
    HWND control = CreateWindowExW(0, L"STATIC", text.c_str(), WS_CHILD | WS_VISIBLE | style, x, y, width, height,
                                   parent, nullptr, g_app.instance, nullptr);
    SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(gui_font()), TRUE);
    return control;
}

HWND gui_edit(HWND parent, int id, const std::wstring& text, int x, int y, int width, int height, DWORD style)
{
    HWND control = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", text.c_str(),
                                   WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_LEFT | style, x, y, width, height,
                                   parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), g_app.instance,
                                   nullptr);
    SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(gui_font()), TRUE);
    return control;
}

HWND gui_button(HWND parent, int id, const std::wstring& text, int x, int y, int width, int height,
                bool default_button)
{
    DWORD style = default_button ? BS_DEFPUSHBUTTON : BS_PUSHBUTTON;
    HWND control = CreateWindowExW(0, L"BUTTON", text.c_str(), WS_CHILD | WS_VISIBLE | WS_TABSTOP | style, x, y,
                                   width, height, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                                   g_app.instance, nullptr);
    SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(gui_font()), TRUE);
    return control;
}

HWND gui_combo(HWND parent, int id, int x, int y, int width, int height)
{
    HWND control = CreateWindowExW(0, L"COMBOBOX", L"",
                                   WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST, x, y, width,
                                   height, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                                   g_app.instance, nullptr);
    SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(gui_font()), TRUE);
    return control;
}

HWND gui_list(HWND parent, int id, int x, int y, int width, int height)
{
    HWND control = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"",
                                   WS_CHILD | WS_VISIBLE | WS_TABSTOP | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
                                   x, y, width, height, parent,
                                   reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), g_app.instance, nullptr);
    ListView_SetExtendedListViewStyle(control, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
    SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(gui_font()), TRUE);
    return control;
}

void gui_list_columns(HWND list, const std::vector<std::pair<std::wstring, int>>& columns)
{
    for (size_t index = 0; index < columns.size(); ++index)
    {
        LVCOLUMNW column = {};
        column.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
        column.pszText = const_cast<LPWSTR>(columns[index].first.c_str());
        column.cx = columns[index].second;
        column.iSubItem = static_cast<int>(index);
        ListView_InsertColumn(list, static_cast<int>(index), &column);
    }
}

void gui_list_reset(HWND list, const std::vector<std::wstring>& headers)
{
    ListView_DeleteAllItems(list);
    while (ListView_DeleteColumn(list, 0))
    {
    }
    for (size_t index = 0; index < headers.size(); ++index)
    {
        LVCOLUMNW column = {};
        column.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
        column.pszText = const_cast<LPWSTR>(headers[index].c_str());
        column.cx = index == 0 ? 70 : 150;
        column.iSubItem = static_cast<int>(index);
        ListView_InsertColumn(list, static_cast<int>(index), &column);
    }
}

void gui_list_clear(HWND list)
{
    ListView_DeleteAllItems(list);
}

void gui_list_add(HWND list, const std::vector<std::wstring>& cells, LPARAM data)
{
    LVITEMW item = {};
    item.mask = LVIF_TEXT | LVIF_PARAM;
    item.iItem = ListView_GetItemCount(list);
    item.iSubItem = 0;
    item.pszText = const_cast<LPWSTR>(cells.empty() ? L"" : cells[0].c_str());
    item.lParam = data;
    int index = ListView_InsertItem(list, &item);
    for (size_t column = 1; column < cells.size(); ++column)
    {
        ListView_SetItemText(list, index, static_cast<int>(column), const_cast<LPWSTR>(cells[column].c_str()));
    }
}

int gui_list_selected(HWND list)
{
    return ListView_GetNextItem(list, -1, LVNI_SELECTED);
}

LPARAM gui_list_selected_data(HWND list)
{
    int index = gui_list_selected(list);
    if (index < 0)
    {
        return 0;
    }
    LVITEMW item = {};
    item.mask = LVIF_PARAM;
    item.iItem = index;
    ListView_GetItem(list, &item);
    return item.lParam;
}

std::wstring gui_text_of(HWND control)
{
    int length = GetWindowTextLengthW(control);
    std::wstring text(static_cast<size_t>(length), L'\0');
    GetWindowTextW(control, &text[0], length + 1);
    text.resize(static_cast<size_t>(length));
    return text;
}

std::string gui_utf8_of(HWND control)
{
    return trim(to_utf8(gui_text_of(control)));
}

void gui_set_text(HWND control, const std::wstring& text)
{
    SetWindowTextW(control, text.c_str());
}

void gui_combo_add(HWND combo, const std::wstring& text, LPARAM data)
{
    int index = static_cast<int>(SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(text.c_str())));
    if (index >= 0)
    {
        SendMessageW(combo, CB_SETITEMDATA, index, data);
    }
}

void gui_combo_fill(HWND combo, const std::vector<RefItem>& items, const std::wstring& empty_label)
{
    SendMessageW(combo, CB_RESETCONTENT, 0, 0);
    if (!empty_label.empty())
    {
        gui_combo_add(combo, empty_label, 0);
    }
    for (const auto& item : items)
    {
        gui_combo_add(combo, to_wide(item.name), item.id);
    }
    if (SendMessageW(combo, CB_GETCOUNT, 0, 0) > 0)
    {
        SendMessageW(combo, CB_SETCURSEL, 0, 0);
    }
}

int gui_combo_data(HWND combo)
{
    int index = static_cast<int>(SendMessageW(combo, CB_GETCURSEL, 0, 0));
    if (index == CB_ERR)
    {
        return 0;
    }
    return static_cast<int>(SendMessageW(combo, CB_GETITEMDATA, index, 0));
}

void gui_combo_select(HWND combo, LPARAM data)
{
    int count = static_cast<int>(SendMessageW(combo, CB_GETCOUNT, 0, 0));
    for (int index = 0; index < count; ++index)
    {
        if (SendMessageW(combo, CB_GETITEMDATA, index, 0) == static_cast<LRESULT>(data))
        {
            SendMessageW(combo, CB_SETCURSEL, index, 0);
            return;
        }
    }
}

void gui_info(HWND owner, const std::string& text)
{
    MessageBoxW(owner, to_wide(text).c_str(), L"Информация", MB_OK | MB_ICONINFORMATION);
}

void gui_warn(HWND owner, const std::string& text)
{
    MessageBoxW(owner, to_wide(text).c_str(), L"Предупреждение", MB_OK | MB_ICONWARNING);
}

void gui_error(HWND owner, const std::string& text)
{
    MessageBoxW(owner, to_wide(text).c_str(), L"Ошибка", MB_OK | MB_ICONERROR);
}

bool gui_confirm(HWND owner, const std::string& text)
{
    return MessageBoxW(owner, to_wide(text).c_str(), L"Подтверждение", MB_YESNO | MB_ICONQUESTION) == IDYES;
}

bool gui_open_file(HWND owner, std::string& path, const wchar_t* filter)
{
    wchar_t file[MAX_PATH] = L"";
    OPENFILENAMEW dialog = {};
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = owner;
    dialog.lpstrFilter = filter;
    dialog.lpstrFile = file;
    dialog.nMaxFile = MAX_PATH;
    dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    if (!GetOpenFileNameW(&dialog))
    {
        return false;
    }
    path = to_utf8(file);
    return true;
}

bool gui_input(HWND owner, const std::wstring& title, const std::wstring& label, std::wstring& value)
{
    struct InputState
    {
        HWND window = nullptr;
        HWND edit = nullptr;
        std::wstring value;
        bool accepted = false;
    };
    auto state = std::make_shared<InputState>();
    state->value = value;

    state->window = gui_window(title, 380, 150,
                               [state](HWND window, UINT message, WPARAM wparam, LPARAM lparam) -> LRESULT
                               {
                                   if (message == WM_COMMAND)
                                   {
                                       if (LOWORD(wparam) == IDOK)
                                       {
                                           state->value = gui_text_of(state->edit);
                                           state->accepted = true;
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
                               owner);
    if (state->window == nullptr)
    {
        return false;
    }
    gui_text(state->window, label, 20, 18, 340, 20);
    state->edit = gui_edit(state->window, 101, state->value, 20, 44, 340, 26);
    gui_button(state->window, IDOK, L"ОК", 130, 90, 110, 30, true);
    gui_button(state->window, IDCANCEL, L"Отмена", 250, 90, 110, 30);
    gui_focus(state->edit);
    gui_modal(state->window);
    if (state->accepted)
    {
        value = state->value;
    }
    return state->accepted;
}

std::wstring price_text(long long cents)
{
    long long rubles = cents / 100;
    long long kopecks = cents % 100;
    std::wstring text = std::to_wstring(rubles) + L".";
    text += kopecks < 10 ? L"0" + std::to_wstring(kopecks) : std::to_wstring(kopecks);
    return text;
}

std::wstring percent_text(int hundredths)
{
    int whole = hundredths / 100;
    int fraction = hundredths % 100;
    std::wstring text = std::to_wstring(whole) + L".";
    text += fraction < 10 ? L"0" + std::to_wstring(fraction) : std::to_wstring(fraction);
    return text;
}

void gui_login()
{
    struct LoginState
    {
        HWND window = nullptr;
        HWND login = nullptr;
        HWND password = nullptr;
    };
    auto state = std::make_shared<LoginState>();

    auto try_login = [state](HWND window)
    {
        std::string login = gui_utf8_of(state->login);
        std::string password = to_utf8(gui_text_of(state->password));
        if (login.empty() || password.empty())
        {
            gui_warn(window, "Введите логин и пароль.");
            return;
        }
        User user;
        std::string error;
        if (auth_login(*app().db, login, password, user, error))
        {
            app().user = user;
            DestroyWindow(window);
            return;
        }
        gui_error(window, error);
        gui_set_text(state->password, L"");
        SetFocus(state->password);
    };

    state->window = gui_window(gui_screen_title(L"Вход"), 440, 300,
                               [state, try_login](HWND window, UINT message, WPARAM wparam, LPARAM lparam) -> LRESULT
                               {
                                   if (message == WM_COMMAND)
                                   {
                                       int id = LOWORD(wparam);
                                       if (id == 1)
                                       {
                                           try_login(window);
                                           return 0;
                                       }
                                       if (id == 2)
                                       {
                                           User guest;
                                           guest.role = "guest";
                                           guest.full_name = "Гость";
                                           app().user = guest;
                                           DestroyWindow(window);
                                           return 0;
                                       }
                                       if (id == 3)
                                       {
                                           app().quit = true;
                                           DestroyWindow(window);
                                           return 0;
                                       }
                                   }
                                   if (message == WM_CLOSE)
                                   {
                                       app().quit = true;
                                       DestroyWindow(window);
                                       return 0;
                                   }
                                   return DefWindowProcW(window, message, wparam, lparam);
                               });
    if (state->window == nullptr)
    {
        app().quit = true;
        return;
    }

    gui_text(state->window, L"Магазин музыкальных инструментов «Гармония»", 20, 18, 400, 24);
    gui_text(state->window, L"Логин:", 20, 66, 80, 20);
    state->login = gui_edit(state->window, 101, L"", 110, 62, 300, 26);
    gui_text(state->window, L"Пароль:", 20, 102, 80, 20);
    state->password = gui_edit(state->window, 102, L"", 110, 98, 300, 26, ES_PASSWORD);
    gui_button(state->window, 1, L"Войти", 110, 140, 140, 32, true);
    gui_button(state->window, 2, L"Войти как гость", 260, 140, 150, 32);
    gui_button(state->window, 3, L"Выход", 110, 182, 140, 30);
    gui_text(state->window, L"Демо-доступ: admin/admin123, manager/manager123, client/client123", 20, 232, 400, 40);
    gui_focus(state->login);
    gui_modal(state->window);
}

void gui_main_menu()
{
    struct MainState
    {
        HWND window = nullptr;
    };
    auto state = std::make_shared<MainState>();

    bool admin = app().user.role == "admin";
    bool manager = app().user.role == "manager";
    int count = 1 + (admin ? 7 : (manager ? 2 : 0)) + 2;
    int height = 110 + count * 44;

    state->window = gui_window(gui_screen_title(L"Главное меню"), 520, height,
                               [state](HWND window, UINT message, WPARAM wparam, LPARAM lparam) -> LRESULT
                               {
                                   if (message == WM_COMMAND)
                                   {
                                       int id = LOWORD(wparam);
                                       if (id == 2001)
                                       {
                                           gui_catalog();
                                       }
                                       else if (id == 2002 && app().user.role == "admin")
                                       {
                                           gui_items();
                                       }
                                       else if (id == 2003 && (app().user.role == "admin" || app().user.role == "manager"))
                                       {
                                           gui_orders();
                                       }
                                       else if (id == 2004 && app().user.role == "admin")
                                       {
                                           gui_journal();
                                       }
                                       else if (id == 2005 && (app().user.role == "admin" || app().user.role == "manager"))
                                       {
                                           gui_reports();
                                       }
                                       else if (id == 2006 && app().user.role == "admin")
                                       {
                                           gui_import();
                                       }
                                       else if (id == 2007 && app().user.role == "admin")
                                       {
                                           gui_duplicates();
                                       }
                                       else if (id == 2008 && app().user.role == "admin")
                                       {
                                           gui_system();
                                       }
                                       else if (id == 2098)
                                       {
                                           DestroyWindow(window);
                                       }
                                       else if (id == 2099)
                                       {
                                           app().quit = true;
                                           DestroyWindow(window);
                                       }
                                       return 0;
                                   }
                                   if (message == WM_CLOSE)
                                   {
                                       app().quit = true;
                                       DestroyWindow(window);
                                       return 0;
                                   }
                                   return DefWindowProcW(window, message, wparam, lparam);
                               });
    if (state->window == nullptr)
    {
        app().quit = true;
        return;
    }

    app().main_window = state->window;
    gui_text(state->window, L"Пользователь: " + to_wide(app().user.full_name), 20, 16, 480, 20, SS_RIGHT);
    gui_text(state->window, L"Роль: " + role_title(app().user.role), 20, 42, 480, 20);

    int y = 80;
    auto add = [&](const wchar_t* text, int id)
    {
        gui_button(state->window, id, text, 20, y, 480, 34);
        y += 44;
    };
    add(L"Каталог", 2001);
    if (app().user.role == "admin")
    {
        add(L"Позиции (добавить, изменить, удалить)", 2002);
        add(L"Заказы", 2003);
        add(L"Журнал и отмена операций", 2004);
        add(L"Отчёты и выгрузки", 2005);
        add(L"Импорт данных", 2006);
        add(L"Дубли клиентов", 2007);
        add(L"Система (файлы, копии, печать, процессы, звук)", 2008);
    }
    else if (app().user.role == "manager")
    {
        add(L"Заказы", 2003);
        add(L"Отчёты и выгрузки", 2005);
    }
    add(L"Сменить пользователя", 2098);
    add(L"Закрыть программу", 2099);

    gui_modal(state->window);
    app().main_window = nullptr;
}

int gui_run(HINSTANCE instance)
{
    INITCOMMONCONTROLSEX controls = {};
    controls.dwSize = sizeof(controls);
    controls.dwICC = ICC_LISTVIEW_CLASSES | ICC_TREEVIEW_CLASSES | ICC_STANDARD_CLASSES;
    InitCommonControlsEx(&controls);

    g_app.instance = instance;
    child_process_start(GetCurrentProcessId(), "garmoniya.exe");
    if (platform_single_instance())
    {
        MessageBoxW(nullptr, L"Приложение «Гармония» уже запущено. Переключение на работающее окно.", kTitle,
                    MB_OK | MB_ICONWARNING);
        platform_bring_to_front(to_utf8(gui_screen_title(L"Главное меню")));
        return 1;
    }

    g_app.config.load("config.ini");
    log_init(g_app.config);
    log_write("Запуск приложения");

    std::string error;
    if (!ensure_working_dirs(g_app.config, error))
    {
        log_write("Рабочие каталоги созданы не полностью: " + error);
    }
    if (!ensure_database(g_app.config))
    {
        log_write("Не удалось подготовить базу данных");
        return 1;
    }

    Db db;
    if (!db.connect(g_app.config.connection_string(g_app.config.database), error))
    {
        gui_error(nullptr, "Не удалось подключиться к базе данных: " + error);
        log_write("Ошибка подключения: " + error);
        return 1;
    }
    g_app.db = &db;

    SystemStatus status;
    if (collect_system(db, g_app.config, status, error))
    {
        log_write("Опрос компьютера выполнен: " + status.info.computer);
        std::string reason;
        if (!space_allows(g_app.config, reason))
        {
            gui_warn(nullptr, reason);
        }
    }
    else
    {
        log_write("Опрос компьютера не удался: " + error);
    }

    BackupScheduler scheduler(g_app.config);
    scheduler.start();
    g_app.scheduler = &scheduler;

    while (!g_app.quit)
    {
        g_app.user = User();
        gui_login();
        if (g_app.quit || g_app.user.role.empty())
        {
            break;
        }
        History history(g_app.config.undo_depth);
        g_app.history = &history;
        gui_main_menu();
        if (g_app.user.id > 0)
        {
            journal_add(db, g_app.user.id, "Выход", "Пользователь", g_app.user.login, std::string());
        }
        g_app.history = nullptr;
    }

    scheduler.stop();
    log_write("Завершение приложения");
    db.disconnect();
    g_app.db = nullptr;
    return 0;
}
