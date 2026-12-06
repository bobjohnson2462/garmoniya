#include "gui.h"

#include <filesystem>
#include <fstream>
#include <memory>

namespace
{
const char* kActions[] = {"Вход",       "Неудачный вход", "Выход",        "Добавление", "Редактирование",
                          "Удаление",   "Отмена",         "Повтор",       "Импорт",     "Уведомление",
                          "Изменение громкости",           "Завершение",   "Сбой"};
const int kActionCount = static_cast<int>(sizeof(kActions) / sizeof(kActions[0]));

enum
{
    ID_USERS = 6001,
    ID_ACTIONS,
    ID_DATE_FROM,
    ID_DATE_TO,
    ID_SHOW,
    ID_RESET,
    ID_JOURNAL_LIST,
    ID_UNDO,
    ID_REDO,
    ID_JOURNAL_CLOSE
};

struct JournalState
{
    HWND window = nullptr;
    HWND users = nullptr;
    HWND actions = nullptr;
    HWND date_from = nullptr;
    HWND date_to = nullptr;
    HWND list = nullptr;
    HWND undo_view = nullptr;
    HWND redo_view = nullptr;
    std::vector<RefItem> user_list;
};

std::wstring stack_text(const std::vector<std::string>& titles)
{
    if (titles.empty())
    {
        return L"нет операций";
    }
    std::wstring text;
    for (size_t index = 0; index < titles.size(); ++index)
    {
        text += std::to_wstring(index + 1) + L") " + to_wide(titles[index]) + L"\r\n";
    }
    return text;
}

void journal_stacks(JournalState& state)
{
    gui_set_text(state.undo_view, stack_text(app().history->undo_titles()));
    gui_set_text(state.redo_view, stack_text(app().history->redo_titles()));
}

void journal_refresh(JournalState& state)
{
    JournalFilter filter;
    filter.user_id = gui_combo_data(state.users);
    int action = gui_combo_data(state.actions);
    if (action > 0 && action <= kActionCount)
    {
        filter.action = kActions[action - 1];
    }
    std::string iso;
    std::string text = trim(to_utf8(gui_text_of(state.date_from)));
    if (!text.empty())
    {
        if (!parse_date_ddmmyyyy(text, iso))
        {
            gui_warn(state.window, "Дата «с» должна быть в формате дд.мм.гггг.");
            return;
        }
        filter.date_from = iso;
    }
    text = trim(to_utf8(gui_text_of(state.date_to)));
    if (!text.empty())
    {
        if (!parse_date_ddmmyyyy(text, iso))
        {
            gui_warn(state.window, "Дата «по» должна быть в формате дд.мм.гггг.");
            return;
        }
        filter.date_to = iso;
    }

    std::vector<JournalEntry> entries;
    std::string error;
    if (!journal_load(*app().db, filter, 100, entries, error))
    {
        gui_error(state.window, error);
        return;
    }
    gui_list_clear(state.list);
    for (const auto& entry : entries)
    {
        gui_list_add(state.list,
                     {to_wide(entry.created_at), to_wide(entry.user_name), to_wide(entry.action), to_wide(entry.entity),
                      to_wide(entry.entity_id), to_wide(entry.details)});
    }
    journal_stacks(state);
}

enum
{
    ID_REPORT_STOCK = 7001,
    ID_REPORT_ORDERS,
    ID_REPORT_USERS,
    ID_REPORT_PICKUP,
    ID_REPORT_LIST,
    ID_REPORT_PATHS,
    ID_REPORT_CLOSE
};

struct ReportsState
{
    HWND window = nullptr;
    HWND date_from = nullptr;
    HWND date_to = nullptr;
    HWND list = nullptr;
    HWND paths = nullptr;
};

void reports_build(ReportsState& state, int kind)
{
    ReportData report;
    std::string error;
    bool ok = false;
    if (kind == 1)
    {
        ok = build_stock_report(*app().db, report, error);
    }
    else if (kind == 2)
    {
        std::string from_iso;
        std::string to_iso;
        std::string iso;
        std::string text = trim(to_utf8(gui_text_of(state.date_from)));
        if (!text.empty())
        {
            if (!parse_date_ddmmyyyy(text, iso))
            {
                gui_warn(state.window, "Дата «с» должна быть в формате дд.мм.гггг.");
                return;
            }
            from_iso = iso;
        }
        text = trim(to_utf8(gui_text_of(state.date_to)));
        if (!text.empty())
        {
            if (!parse_date_ddmmyyyy(text, iso))
            {
                gui_warn(state.window, "Дата «по» должна быть в формате дд.мм.гггг.");
                return;
            }
            to_iso = iso;
        }
        ok = build_orders_report(*app().db, from_iso, to_iso, report, error);
    }
    else if (kind == 3)
    {
        ok = build_users_report(*app().db, report, error);
    }
    else
    {
        ok = build_pickup_report(*app().db, report, error);
    }
    if (!ok)
    {
        gui_error(state.window, error);
        return;
    }

    std::vector<std::wstring> headers;
    for (const auto& header : report.headers)
    {
        headers.push_back(to_wide(header));
    }
    gui_list_reset(state.list, headers);
    size_t limit = report.rows.size() < 200 ? report.rows.size() : 200;
    for (size_t index = 0; index < limit; ++index)
    {
        std::vector<std::wstring> cells;
        for (const auto& value : report.rows[index])
        {
            cells.push_back(to_wide(value));
        }
        gui_list_add(state.list, cells);
    }

    std::string reason;
    if (!space_allows(app().config, reason))
    {
        gui_set_text(state.paths, to_wide(reason));
        return;
    }
    const char* base = kind == 1 ? "report_stock"
                                 : (kind == 2 ? "report_orders" : (kind == 3 ? "report_users" : "report_pickup_points"));
    std::string csv;
    std::string xml;
    if (!export_report(app().config, report, base, csv, xml, error))
    {
        gui_set_text(state.paths, to_wide(error));
        return;
    }
    gui_set_text(state.paths, L"CSV: " + to_wide(csv) + L"\r\nXML: " + to_wide(xml));
}

bool load_client_records(Db& db, std::vector<ClientRecord>& clients, std::string& error)
{
    Rows rows;
    const char* sql = "SELECT id_user, full_name, ISNULL(phone_norm, N''), ISNULL(email_norm, N''), "
                      "CONVERT(NVARCHAR(10), birth_date, 23) FROM app_user ORDER BY id_user";
    if (!db.query(sql, rows, error))
    {
        return false;
    }
    clients.clear();
    for (const auto& row : rows)
    {
        ClientRecord client;
        client.id = std::stoi(row[0]);
        client.full_name = row[1];
        client.phone_norm = row[2];
        client.email_norm = row[3];
        client.birth_date = row[4];
        clients.push_back(client);
    }
    return true;
}

const ClientRecord* find_client(const std::vector<ClientRecord>& clients, int id)
{
    for (const auto& client : clients)
    {
        if (client.id == id)
        {
            return &client;
        }
    }
    return nullptr;
}

bool merge_group(Db& db, const User& user, const DuplicateGroup& group, int main_id, std::string& error)
{
    if (!db.begin(error))
    {
        return false;
    }
    for (int id : group.member_ids)
    {
        if (id == main_id)
        {
            continue;
        }
        Params move;
        move.push_back(std::to_string(main_id));
        move.push_back(std::to_string(id));
        if (!db.exec_params("UPDATE shop_order SET id_customer = ? WHERE id_customer = ?", move, error) ||
            !db.exec_params("UPDATE action_log SET id_user = ? WHERE id_user = ?", move, error))
        {
            std::string rollback_error;
            db.rollback(rollback_error);
            return false;
        }
        Params remove;
        remove.push_back(std::to_string(id));
        if (!db.exec_params("DELETE FROM app_user WHERE id_user = ?", remove, error))
        {
            std::string rollback_error;
            db.rollback(rollback_error);
            return false;
        }
    }
    if (!db.commit(error))
    {
        std::string rollback_error;
        db.rollback(rollback_error);
        return false;
    }
    journal_add(db, user.id, "Объединение", "Клиент", std::to_string(main_id),
                "объединена группа из " + std::to_string(group.member_ids.size()) + " записей");
    return true;
}

enum
{
    ID_DUP_FIND = 8001,
    ID_DUP_MERGE,
    ID_DUP_LIST,
    ID_DUP_INFO,
    ID_DUP_CLOSE
};

struct DuplicatesState
{
    HWND window = nullptr;
    HWND list = nullptr;
    HWND info = nullptr;
    std::vector<ClientRecord> clients;
    std::vector<DuplicateGroup> groups;
};

void duplicates_refresh(DuplicatesState& state, bool notify)
{
    std::string error;
    if (!load_client_records(*app().db, state.clients, error))
    {
        gui_error(state.window, error);
        return;
    }
    state.groups = find_duplicates(state.clients);
    gui_list_clear(state.list);
    for (size_t index = 0; index < state.groups.size(); ++index)
    {
        const DuplicateGroup& group = state.groups[index];
        std::wstring members;
        for (size_t member = 0; member < group.member_ids.size(); ++member)
        {
            if (member > 0)
            {
                members += L"; ";
            }
            const ClientRecord* client = find_client(state.clients, group.member_ids[member]);
            members += L"#" + std::to_wstring(group.member_ids[member]);
            if (client != nullptr)
            {
                members += L" " + to_wide(client->full_name);
            }
        }
        std::wstring reasons;
        for (size_t reason = 0; reason < group.reasons.size(); ++reason)
        {
            if (reason > 0)
            {
                reasons += L"; ";
            }
            reasons += to_wide(group.reasons[reason]);
        }
        gui_list_add(state.list,
                     {L"Группа " + std::to_wstring(index + 1), std::to_wstring(group.member_ids.size()), members,
                      reasons},
                     static_cast<LPARAM>(index));
    }
    gui_set_text(state.info, L"Записей клиентов: " + std::to_wstring(state.clients.size()) +
                                 L", групп дублей: " + std::to_wstring(state.groups.size()));
    if (notify)
    {
        gui_info(state.window, state.groups.empty() ? "Дубли не обнаружены."
                                                    : "Групп дублей найдено: " +
                                                          std::to_string(state.groups.size()) + ".");
    }
}

void duplicates_merge(DuplicatesState& state)
{
    int selected = gui_list_selected(state.list);
    int index = selected < 0 ? -1 : static_cast<int>(gui_list_selected_data(state.list));
    if (selected < 0 || index < 0 || index >= static_cast<int>(state.groups.size()))
    {
        gui_warn(state.window, "Выберите группу дублей.");
        return;
    }
    const DuplicateGroup group = state.groups[static_cast<size_t>(index)];

    struct MergeState
    {
        HWND window = nullptr;
        HWND combo = nullptr;
        int main_id = 0;
        bool accepted = false;
    };
    auto merge = std::make_shared<MergeState>();
    merge->window = gui_window(gui_screen_title(L"Объединение дублей"), 560, 230,
                               [merge](HWND window, UINT message, WPARAM wparam, LPARAM lparam) -> LRESULT
                               {
                                   if (message == WM_COMMAND)
                                   {
                                       if (LOWORD(wparam) == IDOK)
                                       {
                                           merge->main_id = gui_combo_data(merge->combo);
                                           merge->accepted = merge->main_id > 0;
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
    if (merge->window == nullptr)
    {
        return;
    }
    gui_text(merge->window, L"Основная запись (в неё вольются остальные):", 20, 20, 520, 20);
    merge->combo = gui_combo(merge->window, 8002, 20, 50, 520, 300);
    for (int id : group.member_ids)
    {
        const ClientRecord* client = find_client(state.clients, id);
        std::wstring text = L"#" + std::to_wstring(id);
        if (client != nullptr)
        {
            text += L" " + to_wide(client->full_name) + L" | " + to_wide(client->phone_norm) + L" | " +
                    to_wide(client->email_norm);
        }
        gui_combo_add(merge->combo, text, id);
    }
    SendMessageW(merge->combo, CB_SETCURSEL, 0, 0);
    gui_button(merge->window, IDOK, L"Объединить", 200, 150, 140, 30, true);
    gui_button(merge->window, IDCANCEL, L"Отмена", 360, 150, 140, 30);
    gui_modal(merge->window);
    if (!merge->accepted)
    {
        return;
    }

    std::string error;
    if (merge_group(*app().db, app().user, group, merge->main_id, error))
    {
        gui_info(state.window, "Записи объединены, заказы и журнал перенесены в #" + std::to_string(merge->main_id) +
                                   ".");
        duplicates_refresh(state, false);
    }
    else
    {
        gui_error(state.window, "Объединение не выполнено: " + error);
    }
}

std::wstring importer_path()
{
    wchar_t buffer[MAX_PATH] = {0};
    DWORD size = GetModuleFileNameW(nullptr, buffer, MAX_PATH);
    std::wstring path(buffer, size);
    size_t slash = path.find_last_of(L"\\/");
    if (slash == std::wstring::npos)
    {
        return L"garmoniya_import.exe";
    }
    return path.substr(0, slash + 1) + L"garmoniya_import.exe";
}

std::string last_line(const std::string& path)
{
    std::ifstream file(path.c_str());
    if (!file.good())
    {
        return std::string();
    }
    std::string result;
    std::string line;
    while (std::getline(file, line))
    {
        if (!line.empty())
        {
            result = line;
        }
    }
    return result;
}

void cleanup_temp(const Config& config)
{
    std::error_code code;
    std::filesystem::path temp_dir = std::filesystem::u8path(config.path(config.temp_dir));
    if (!std::filesystem::exists(temp_dir, code))
    {
        return;
    }
    for (const auto& entry : std::filesystem::directory_iterator(temp_dir, code))
    {
        std::string name = entry.path().filename().u8string();
        if (name.rfind("garmoniya_import_", 0) == 0)
        {
            std::filesystem::remove_all(entry.path(), code);
        }
    }
}

std::vector<std::string> import_files(const Config& config)
{
    std::vector<std::string> files;
    std::error_code code;
    std::filesystem::path dir = std::filesystem::u8path(config.path(config.import_dir));
    if (!std::filesystem::exists(dir, code))
    {
        return files;
    }
    for (const auto& entry : std::filesystem::directory_iterator(dir, code))
    {
        if (!entry.is_regular_file(code))
        {
            continue;
        }
        std::string name = entry.path().filename().u8string();
        std::string lower = lower_ascii(name);
        if (lower.size() > 5 && lower.substr(lower.size() - 5) == ".xlsx")
        {
            files.push_back(entry.path().u8string());
        }
    }
    return files;
}

enum
{
    ID_IMPORT_FILE = 9001,
    ID_IMPORT_BROWSE,
    ID_IMPORT_REFRESH,
    ID_IMPORT_TYPE,
    ID_IMPORT_PROGRESS,
    ID_IMPORT_START,
    ID_IMPORT_CANCEL,
    ID_IMPORT_CLOSE
};

struct ImportState
{
    HWND window = nullptr;
    HWND files = nullptr;
    HWND file_path = nullptr;
    HWND type = nullptr;
    HWND progress = nullptr;
    HWND start = nullptr;
    HWND cancel = nullptr;
    HWND close = nullptr;
    std::vector<std::string> list;
    bool running = false;
    bool cancel_requested = false;
};

void import_refresh_files(ImportState& state)
{
    state.list = import_files(app().config);
    SendMessageW(state.files, CB_RESETCONTENT, 0, 0);
    for (size_t index = 0; index < state.list.size(); ++index)
    {
        std::filesystem::path path = std::filesystem::u8path(state.list[index]);
        gui_combo_add(state.files, path.filename().wstring(), static_cast<LPARAM>(index + 1));
    }
    if (!state.list.empty())
    {
        SendMessageW(state.files, CB_SETCURSEL, 0, 0);
        gui_set_text(state.file_path, to_wide(state.list[0]));
    }
}

void import_run(ImportState& state)
{
    std::string type_name;
    int type_index = gui_combo_data(state.type);
    const char* types[] = {"items", "users", "pickup", "devices", "orders"};
    if (type_index >= 0 && type_index < 5)
    {
        type_name = types[type_index];
    }
    std::string file = trim(to_utf8(gui_text_of(state.file_path)));
    if (file.empty() || type_name.empty())
    {
        gui_warn(state.window, "Выберите файл xlsx и тип данных.");
        return;
    }

    std::wstring exe = importer_path();
    if (GetFileAttributesW(exe.c_str()) == INVALID_FILE_ATTRIBUTES)
    {
        gui_error(state.window, "Утилита garmoniya_import.exe не найдена. Соберите её: build_import.bat");
        return;
    }

    std::string stamp = timestamp_for_file();
    std::string report = app().config.export_dir + "\\import_" + type_name + "_" + stamp + ".txt";
    std::string rejects = app().config.export_dir + "\\rejected_" + type_name + "_" + stamp + ".csv";
    std::string progress = app().config.temp_dir + "\\import_progress_" + stamp + ".txt";
    std::string progress_full = app().config.path(progress);

    std::wstring command = L"\"" + exe + L"\" --type " + to_wide(type_name) + L" --file \"" + to_wide(file) +
                           L"\" --config \"" + to_wide(app().config.path("config.ini")) + L"\" --report \"" +
                           to_wide(app().config.path(report)) + L"\" --rejects \"" +
                           to_wide(app().config.path(rejects)) + L"\" --progress \"" + to_wide(progress_full) + L"\"";

    STARTUPINFOW startup = {};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESHOWWINDOW;
    startup.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION process = {};
    std::vector<wchar_t> buffer(command.begin(), command.end());
    buffer.push_back(L'\0');
    if (!CreateProcessW(nullptr, buffer.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &startup,
                        &process))
    {
        gui_error(state.window, "Не удалось запустить импорт, код ошибки " + std::to_string(GetLastError()) + ".");
        return;
    }

    state.running = true;
    state.cancel_requested = false;
    child_process_start(process.dwProcessId, "garmoniya_import.exe");
    EnableWindow(state.start, FALSE);
    EnableWindow(state.close, FALSE);
    EnableWindow(state.cancel, TRUE);
    gui_set_text(state.progress, L"Загрузка выполняется. Ожидание до " +
                                     std::to_wstring(app().config.import_timeout_sec) + L" с.");

    bool cancelled = false;
    bool timed_out = false;
    ULONGLONG started = GetTickCount64();
    for (;;)
    {
        DWORD wait = WaitForSingleObject(process.hProcess, 100);
        if (wait == WAIT_OBJECT_0)
        {
            break;
        }
        MSG message;
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE))
        {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        if (!IsWindow(state.window))
        {
            TerminateProcess(process.hProcess, 1);
            WaitForSingleObject(process.hProcess, 2000);
            cancelled = true;
            break;
        }
        if (state.cancel_requested)
        {
            cancelled = true;
            TerminateProcess(process.hProcess, 1);
            WaitForSingleObject(process.hProcess, 2000);
            break;
        }
        if (GetTickCount64() - started > static_cast<ULONGLONG>(app().config.import_timeout_sec) * 1000)
        {
            timed_out = true;
            TerminateProcess(process.hProcess, 1);
            WaitForSingleObject(process.hProcess, 2000);
            break;
        }
        std::string line = last_line(progress_full);
        if (!line.empty())
        {
            gui_set_text(state.progress, to_wide(line));
        }
    }

    DWORD exit_code = 1;
    GetExitCodeProcess(process.hProcess, &exit_code);
    bool unexpected = !cancelled && !timed_out && exit_code != 0 && exit_code != 2;
    child_process_finish(process.dwProcessId, unexpected);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);

    cleanup_temp(app().config);
    DeleteFileW(to_wide(progress_full).c_str());
    EnableWindow(state.start, TRUE);
    EnableWindow(state.cancel, FALSE);
    EnableWindow(state.close, TRUE);
    state.running = false;

    std::string error;
    if (cancelled || timed_out)
    {
        app().db->exec("UPDATE import_run SET status = N'отменён', finished_at = SYSDATETIME() "
                       "WHERE status = N'выполняется'",
                       error);
        journal_add(*app().db, app().user.id, "Импорт", "Данные", type_name, file + " — отменён");
        log_write("Импорт " + type_name + " отменён: " + file);
        std::string text = timed_out ? "Импорт остановлен по таймауту." : "Импорт отменён пользователем.";
        gui_set_text(state.progress, to_wide(text));
        gui_warn(state.window, text);
        return;
    }

    std::string result;
    if (exit_code == 0)
    {
        result = "Загрузка завершена успешно.";
    }
    else if (exit_code == 2)
    {
        result = "Загрузка завершена с отклонёнными записями.";
    }
    else
    {
        result = "Загрузка завершилась с ошибкой (код " + std::to_string(exit_code) + ").";
    }

    std::ifstream report_file(app().config.path(report).c_str());
    std::string report_text;
    std::string line;
    int shown = 0;
    while (std::getline(report_file, line) && shown < 30)
    {
        report_text += line + "\r\n";
        ++shown;
    }
    journal_add(*app().db, app().user.id, "Импорт", "Данные", type_name,
                file + " — код " + std::to_string(exit_code));
    log_write("Импорт " + type_name + " из " + file + ": код " + std::to_string(exit_code));
    if (unexpected)
    {
        journal_add(*app().db, app().user.id, "Сбой", "Процесс", "garmoniya_import.exe",
                    "неожиданное завершение, код " + std::to_string(exit_code));
        log_write("Неожиданное завершение дочернего процесса garmoniya_import.exe, код " +
                  std::to_string(exit_code));
    }

    std::wstring text = to_wide(result) + L"\r\nОтчёт: " + to_wide(report) + L"\r\n";
    if (exit_code == 2)
    {
        text += L"Отклонённые записи: " + to_wide(rejects) + L"\r\n";
    }
    text += L"\r\n" + to_wide(report_text);
    gui_set_text(state.progress, text);
    if (exit_code == 0)
    {
        gui_info(state.window, result);
    }
    else
    {
        gui_warn(state.window, result);
    }
}
}

void gui_journal()
{
    auto state = std::make_shared<JournalState>();
    std::string error;
    if (!journal_users(*app().db, state->user_list, error))
    {
        gui_error(nullptr, error);
        return;
    }

    state->window = gui_window(gui_screen_title(L"Журнал и отмена операций"), 1120, 660,
                               [state](HWND window, UINT message, WPARAM wparam, LPARAM lparam) -> LRESULT
                               {
                                   if (message == WM_COMMAND)
                                   {
                                       int id = LOWORD(wparam);
                                       if (id == ID_SHOW)
                                       {
                                           journal_refresh(*state);
                                           return 0;
                                       }
                                       if (id == ID_RESET)
                                       {
                                           gui_set_text(state->date_from, L"");
                                           gui_set_text(state->date_to, L"");
                                           SendMessageW(state->users, CB_SETCURSEL, 0, 0);
                                           SendMessageW(state->actions, CB_SETCURSEL, 0, 0);
                                           journal_refresh(*state);
                                           return 0;
                                       }
                                       if (id == ID_UNDO || id == ID_REDO)
                                       {
                                           std::string info;
                                           bool ok = id == ID_UNDO ? app().history->undo(*app().db, app().user.id, info)
                                                                   : app().history->redo(*app().db, app().user.id, info);
                                           if (ok)
                                           {
                                               gui_info(window, info);
                                           }
                                           else
                                           {
                                               gui_warn(window, info);
                                           }
                                           journal_stacks(*state);
                                           std::vector<JournalEntry> entries;
                                           std::string load_error;
                                           journal_load(*app().db, JournalFilter(), 100, entries, load_error);
                                           if (load_error.empty())
                                           {
                                               gui_list_clear(state->list);
                                               for (const auto& entry : entries)
                                               {
                                                   gui_list_add(state->list,
                                                                {to_wide(entry.created_at), to_wide(entry.user_name),
                                                                 to_wide(entry.action), to_wide(entry.entity),
                                                                 to_wide(entry.entity_id), to_wide(entry.details)});
                                               }
                                           }
                                           return 0;
                                       }
                                       if (id == ID_JOURNAL_CLOSE)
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

    gui_text(state->window, L"Доступно к отмене:", 20, 20, 360, 20);
    state->undo_view = gui_edit(state->window, 6101, L"", 20, 44, 360, 120,
                                ES_MULTILINE | ES_READONLY | WS_VSCROLL | ES_AUTOVSCROLL);
    gui_text(state->window, L"Доступно к повтору:", 20, 178, 360, 20);
    state->redo_view = gui_edit(state->window, 6102, L"", 20, 202, 360, 120,
                                ES_MULTILINE | ES_READONLY | WS_VSCROLL | ES_AUTOVSCROLL);
    gui_button(state->window, ID_UNDO, L"Отменить последнюю", 20, 340, 360, 32);
    gui_button(state->window, ID_REDO, L"Повторить", 20, 380, 360, 32);
    gui_button(state->window, ID_JOURNAL_CLOSE, L"◀ Назад", 20, 580, 360, 32);

    gui_text(state->window, L"Пользователь:", 410, 24, 90, 20);
    state->users = gui_combo(state->window, ID_USERS, 500, 20, 170, 300);
    gui_combo_fill(state->users, state->user_list, L"Все пользователи");
    gui_text(state->window, L"Тип:", 690, 24, 30, 20);
    state->actions = gui_combo(state->window, ID_ACTIONS, 725, 20, 180, 300);
    gui_combo_add(state->actions, L"Все операции", 0);
    for (int index = 0; index < kActionCount; ++index)
    {
        gui_combo_add(state->actions, to_wide(kActions[index]), index + 1);
    }
    SendMessageW(state->actions, CB_SETCURSEL, 0, 0);
    gui_text(state->window, L"С даты:", 920, 24, 55, 20);
    state->date_from = gui_edit(state->window, ID_DATE_FROM, L"", 980, 20, 100, 26);

    gui_text(state->window, L"По:", 410, 60, 30, 20);
    state->date_to = gui_edit(state->window, ID_DATE_TO, L"", 445, 56, 100, 26);
    gui_button(state->window, ID_SHOW, L"Показать", 570, 54, 110, 30);
    gui_button(state->window, ID_RESET, L"Сбросить", 690, 54, 110, 30);

    state->list = gui_list(state->window, ID_JOURNAL_LIST, 410, 100, 680, 540);
    gui_list_columns(state->list,
                     {{L"Дата", 130},
                      {L"Пользователь", 160},
                      {L"Действие", 120},
                      {L"Объект", 100},
                      {L"Номер", 70},
                      {L"Подробности", 300}});

    journal_refresh(*state);
    gui_modal(state->window);
}

void gui_reports()
{
    auto state = std::make_shared<ReportsState>();
    state->window = gui_window(gui_screen_title(L"Отчёты и выгрузки"), 1000, 620,
                               [state](HWND window, UINT message, WPARAM wparam, LPARAM lparam) -> LRESULT
                               {
                                   if (message == WM_COMMAND)
                                   {
                                       int id = LOWORD(wparam);
                                       if (id == ID_REPORT_STOCK)
                                       {
                                           reports_build(*state, 1);
                                           return 0;
                                       }
                                       if (id == ID_REPORT_ORDERS)
                                       {
                                           reports_build(*state, 2);
                                           return 0;
                                       }
                                       if (id == ID_REPORT_USERS)
                                       {
                                           reports_build(*state, 3);
                                           return 0;
                                       }
                                       if (id == ID_REPORT_PICKUP)
                                       {
                                           reports_build(*state, 4);
                                           return 0;
                                       }
                                       if (id == ID_REPORT_CLOSE)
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

    gui_button(state->window, ID_REPORT_STOCK, L"Остатки и позиции", 20, 20, 190, 32);
    gui_button(state->window, ID_REPORT_ORDERS, L"Заказы за период", 220, 20, 190, 32);
    gui_button(state->window, ID_REPORT_USERS, L"Пользователи", 420, 20, 170, 32);
    gui_button(state->window, ID_REPORT_PICKUP, L"Пункты выдачи", 600, 20, 170, 32);
    gui_button(state->window, ID_REPORT_CLOSE, L"◀ Назад", 870, 20, 110, 32);

    gui_text(state->window, L"С даты:", 20, 68, 55, 20);
    state->date_from = gui_edit(state->window, 7101, L"", 80, 64, 110, 26);
    gui_text(state->window, L"По дату:", 210, 68, 65, 20);
    state->date_to = gui_edit(state->window, 7102, L"", 280, 64, 110, 26);
    gui_text(state->window, L"Каталог экспорта: " + to_wide(app().config.path(app().config.export_dir)), 420, 68, 560,
             20);

    state->list = gui_list(state->window, ID_REPORT_LIST, 20, 100, 960, 430);
    gui_list_reset(state->list, {L"Отчёт"});
    state->paths = gui_edit(state->window, ID_REPORT_PATHS, L"", 20, 545, 960, 50,
                            ES_MULTILINE | ES_READONLY | WS_VSCROLL);
    gui_modal(state->window);
}

void gui_duplicates()
{
    auto state = std::make_shared<DuplicatesState>();
    state->window = gui_window(gui_screen_title(L"Дубли клиентов"), 1000, 640,
                               [state](HWND window, UINT message, WPARAM wparam, LPARAM lparam) -> LRESULT
                               {
                                   if (message == WM_COMMAND)
                                   {
                                       int id = LOWORD(wparam);
                                       if (id == ID_DUP_FIND)
                                       {
                                           duplicates_refresh(*state, true);
                                           return 0;
                                       }
                                       if (id == ID_DUP_MERGE)
                                       {
                                           duplicates_merge(*state);
                                           return 0;
                                       }
                                       if (id == ID_DUP_CLOSE)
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

    state->info = gui_text(state->window, L"", 20, 20, 960, 20);
    state->list = gui_list(state->window, ID_DUP_LIST, 20, 50, 960, 500);
    gui_list_columns(state->list,
                     {{L"Группа", 90}, {L"Записей", 70}, {L"Клиенты", 500}, {L"Причины", 300}});
    gui_button(state->window, ID_DUP_FIND, L"Найти дубли", 20, 565, 150, 32);
    gui_button(state->window, ID_DUP_MERGE, L"Объединить", 190, 565, 150, 32);
    gui_button(state->window, ID_DUP_CLOSE, L"◀ Назад", 850, 565, 130, 32);

    duplicates_refresh(*state, false);
    gui_modal(state->window);
}

void gui_import()
{
    auto state = std::make_shared<ImportState>();
    state->window = gui_window(gui_screen_title(L"Импорт данных"), 760, 360,
                               [state](HWND window, UINT message, WPARAM wparam, LPARAM lparam) -> LRESULT
                               {
                                   if (message == WM_COMMAND)
                                   {
                                       int id = LOWORD(wparam);
                                       if (id == ID_IMPORT_FILE && HIWORD(wparam) == CBN_SELCHANGE)
                                       {
                                           int index = static_cast<int>(gui_combo_data(state->files)) - 1;
                                           if (index >= 0 && index < static_cast<int>(state->list.size()))
                                           {
                                               gui_set_text(state->file_path,
                                                            to_wide(state->list[static_cast<size_t>(index)]));
                                           }
                                           return 0;
                                       }
                                       if (id == ID_IMPORT_BROWSE)
                                       {
                                           std::string path;
                                           if (gui_open_file(window, path, L"Книги Excel\0*.xlsx\0Все файлы\0*.*\0\0"))
                                           {
                                               gui_set_text(state->file_path, to_wide(path));
                                           }
                                           return 0;
                                       }
                                       if (id == ID_IMPORT_REFRESH)
                                       {
                                           import_refresh_files(*state);
                                           return 0;
                                       }
                                       if (id == ID_IMPORT_START)
                                       {
                                           import_run(*state);
                                           return 0;
                                       }
                                       if (id == ID_IMPORT_CANCEL)
                                       {
                                           state->cancel_requested = true;
                                           return 0;
                                       }
                                       if (id == ID_IMPORT_CLOSE)
                                       {
                                           if (state->running)
                                           {
                                               return 0;
                                           }
                                           DestroyWindow(window);
                                           return 0;
                                       }
                                   }
                                   if (message == WM_CLOSE)
                                   {
                                       if (state->running)
                                       {
                                           return 0;
                                       }
                                       DestroyWindow(window);
                                       return 0;
                                   }
                                   return DefWindowProcW(window, message, wparam, lparam);
                               });
    if (state->window == nullptr)
    {
        return;
    }

    gui_text(state->window, L"Файл xlsx:", 20, 24, 85, 20);
    state->files = gui_combo(state->window, ID_IMPORT_FILE, 110, 20, 220, 300);
    state->file_path = gui_edit(state->window, 9101, L"", 340, 20, 260, 26, ES_AUTOHSCROLL | ES_READONLY);
    gui_button(state->window, ID_IMPORT_BROWSE, L"Обзор...", 610, 19, 80, 28);
    gui_button(state->window, ID_IMPORT_REFRESH, L"Список", 695, 19, 65, 28);

    gui_text(state->window, L"Тип данных:", 20, 64, 85, 20);
    state->type = gui_combo(state->window, ID_IMPORT_TYPE, 110, 60, 300, 300);
    gui_combo_add(state->type, L"Позиции каталога", 0);
    gui_combo_add(state->type, L"Пользователи", 1);
    gui_combo_add(state->type, L"Пункты выдачи", 2);
    gui_combo_add(state->type, L"Журнал устройства", 3);
    gui_combo_add(state->type, L"Заказы", 4);
    SendMessageW(state->type, CB_SETCURSEL, 0, 0);

    state->progress = gui_edit(state->window, ID_IMPORT_PROGRESS, L"", 20, 100, 720, 150,
                               ES_MULTILINE | ES_READONLY | WS_VSCROLL | ES_AUTOVSCROLL);
    state->start = gui_button(state->window, ID_IMPORT_START, L"Загрузить", 110, 270, 140, 32, true);
    state->cancel = gui_button(state->window, ID_IMPORT_CANCEL, L"Отменить", 260, 270, 120, 32);
    state->close = gui_button(state->window, ID_IMPORT_CLOSE, L"◀ Назад", 600, 270, 120, 32);
    EnableWindow(state->cancel, FALSE);

    import_refresh_files(*state);
    gui_modal(state->window);
}
