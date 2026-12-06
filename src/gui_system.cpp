#include "gui.h"

#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <mutex>
#include <thread>

namespace
{
enum
{
    ID_SYS_INFO = 10001,
    ID_SYS_FILES,
    ID_SYS_IMAGES,
    ID_SYS_BACKUPS,
    ID_SYS_PRINT,
    ID_SYS_PROCESSES,
    ID_SYS_SOUND,
    ID_SYS_CLOSE
};

void system_info_window(HWND owner)
{
    SystemStatus status;
    std::string error;
    if (!collect_system(*app().db, app().config, status, error))
    {
        gui_error(owner, "Не удалось опросить компьютер: " + error);
        return;
    }

    std::wstring text;
    text += L"Компьютер: " + to_wide(status.info.computer) + L"\r\n";
    text += L"Система: " + to_wide(status.info.os) + L"\r\n";
    text += L"Процессор: " + to_wide(status.info.cpu) + L" (" + std::to_wstring(status.info.cores) + L" ядер)\r\n\r\n";
    text += L"Диски:\r\n";
    for (const auto& disk : status.disks)
    {
        text += L"  " + to_wide(disk.name) + L" " + to_wide(disk.fs) + L" — всего " + to_wide(format_gb(disk.total_bytes)) +
                L", свободно " + to_wide(format_gb(disk.free_bytes)) + L"\r\n";
    }
    text += L"\r\nПринтеры:\r\n";
    if (status.printers.empty())
    {
        text += L"  не найдены\r\n";
    }
    for (const auto& printer : status.printers)
    {
        text += L"  " + to_wide(printer.name) + (printer.is_default ? L" (по умолчанию)" : L"") + L"\r\n";
    }
    text += L"\r\nСвободно на диске приложения: " + to_wide(format_gb(status.app_free_bytes)) + L"\r\n";
    std::string reason;
    if (!space_allows(app().config, reason))
    {
        text += L"\r\n" + to_wide(reason) + L"\r\n";
    }

    journal_add(*app().db, app().user.id, "Просмотр", "Система", status.info.computer, "Сведения о компьютере");

    auto window = gui_window(gui_screen_title(L"Сведения о компьютере"), 760, 520,
                             [](HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) -> LRESULT
                             {
                                 if (message == WM_COMMAND && LOWORD(wparam) == IDCANCEL)
                                 {
                                     DestroyWindow(hwnd);
                                     return 0;
                                 }
                                 if (message == WM_CLOSE)
                                 {
                                     DestroyWindow(hwnd);
                                     return 0;
                                 }
                                 return DefWindowProcW(hwnd, message, wparam, lparam);
                             },
                             owner);
    if (window == nullptr)
    {
        return;
    }
    gui_edit(window, 10101, text, 20, 20, 720, 420, ES_MULTILINE | ES_READONLY | WS_VSCROLL | ES_AUTOVSCROLL);
    gui_button(window, IDCANCEL, L"Закрыть", 620, 460, 120, 32, true);
    gui_modal(window);
}

enum
{
    ID_FILES_MASK = 11001,
    ID_FILES_SHOW,
    ID_FILES_TREE,
    ID_FILES_LIST,
    ID_FILES_INFO,
    ID_FILES_CLOSE
};

struct FilesState
{
    HWND window = nullptr;
    HWND mask = nullptr;
    HWND tree = nullptr;
    HWND list = nullptr;
    HWND info = nullptr;
    std::string current;
    std::vector<FileEntry> files;
    std::map<HTREEITEM, std::string> paths;
    int sort_column = 0;
    bool sort_asc = true;
};

int CALLBACK files_compare(LPARAM first, LPARAM second, LPARAM data)
{
    FilesState* state = reinterpret_cast<FilesState*>(data);
    const FileEntry& left = state->files[static_cast<size_t>(first)];
    const FileEntry& right = state->files[static_cast<size_t>(second)];
    int result = 0;
    switch (state->sort_column)
    {
    case 1:
        result = left.size < right.size ? -1 : (left.size > right.size ? 1 : 0);
        break;
    case 2:
        result = left.modified.compare(right.modified);
        break;
    case 3:
        result = left.attributes < right.attributes ? -1 : (left.attributes > right.attributes ? 1 : 0);
        break;
    default:
        result = lower_ascii(left.name).compare(lower_ascii(right.name));
        break;
    }
    if (result == 0)
    {
        result = lower_ascii(left.full_path).compare(lower_ascii(right.full_path));
    }
    return state->sort_asc ? result : -result;
}

void files_sort(FilesState& state)
{
    ListView_SortItems(state.list, files_compare, reinterpret_cast<LPARAM>(&state));
}

HTREEITEM files_node(FilesState& state, HTREEITEM parent, const std::string& path, int depth, int& count)
{
    std::vector<FileEntry> entries = platform_scan(path);
    long long total = 0;
    for (const auto& entry : entries)
    {
        if (!entry.is_dir)
        {
            total += entry.size;
        }
    }
    std::filesystem::path folder = std::filesystem::u8path(path);
    std::wstring label = folder.filename().wstring();
    if (label.empty())
    {
        label = folder.wstring();
    }
    label += L" (" + to_wide(format_size(total)) + L")";
    TVINSERTSTRUCTW item = {};
    item.hParent = parent;
    item.hInsertAfter = TVI_LAST;
    item.item.mask = TVIF_TEXT;
    item.item.pszText = const_cast<wchar_t*>(label.c_str());
    HTREEITEM node = TreeView_InsertItem(state.tree, &item);
    state.paths[node] = path;
    ++count;
    if (depth < 4 && count < 200)
    {
        for (const auto& entry : entries)
        {
            if (entry.is_dir && count < 200)
            {
                files_node(state, node, entry.full_path, depth + 1, count);
            }
        }
    }
    return node;
}

void files_tree(FilesState& state)
{
    TreeView_DeleteAllItems(state.tree);
    state.paths.clear();
    TVINSERTSTRUCTW item = {};
    item.hInsertAfter = TVI_LAST;
    item.item.mask = TVIF_TEXT;
    item.item.pszText = const_cast<wchar_t*>(L"Рабочие каталоги");
    HTREEITEM root = TreeView_InsertItem(state.tree, &item);
    state.paths[root] = std::string();
    int count = 0;
    for (const auto& dir_name : working_dirs(app().config))
    {
        std::string path = app().config.path(dir_name);
        if (platform_path_exists(path))
        {
            files_node(state, root, path, 0, count);
        }
    }
    TreeView_Expand(state.tree, root, TVE_EXPAND);
    TreeView_SelectItem(state.tree, root);
}

void files_refresh(FilesState& state)
{
    std::string mask = trim(to_utf8(gui_text_of(state.mask)));
    if (mask.empty())
    {
        mask = "*";
    }
    state.files.clear();
    gui_list_clear(state.list);
    std::vector<std::string> roots;
    if (state.current.empty())
    {
        for (const auto& dir_name : working_dirs(app().config))
        {
            std::string path = app().config.path(dir_name);
            if (platform_path_exists(path))
            {
                roots.push_back(path);
            }
        }
    }
    else
    {
        roots.push_back(state.current);
    }

    long long total_size = 0;
    int total_files = 0;
    for (const auto& root : roots)
    {
        for (const auto& entry : platform_scan(root))
        {
            if (entry.is_dir)
            {
                continue;
            }
            total_size += entry.size;
            ++total_files;
            if (state.files.size() < 500 && wildcard_match(entry.name, mask))
            {
                state.files.push_back(entry);
            }
        }
    }
    for (size_t index = 0; index < state.files.size(); ++index)
    {
        const FileEntry& entry = state.files[index];
        gui_list_add(state.list,
                     {to_wide(entry.name), to_wide(format_size(entry.size)), to_wide(entry.modified),
                      to_wide(attributes_text(entry.attributes))},
                     static_cast<LPARAM>(index));
    }
    files_sort(state);

    std::wstring place = state.current.empty() ? L"все рабочие каталоги" : to_wide(state.current);
    std::wstring info = L"Каталог: " + place + L"; файлов: " + std::to_wstring(total_files) + L", размер: " +
                        to_wide(format_size(total_size)) + L", показано: " + std::to_wstring(state.files.size());
    gui_set_text(state.info, info);
}

void files_window(HWND owner)
{
    auto state = std::make_shared<FilesState>();
    state->window = gui_window(gui_screen_title(L"Файлы рабочих каталогов"), 980, 620,
                               [state](HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) -> LRESULT
                               {
                                   if (message == WM_COMMAND)
                                   {
                                       int id = LOWORD(wparam);
                                       if (id == ID_FILES_SHOW)
                                       {
                                           files_refresh(*state);
                                           return 0;
                                       }
                                       if (id == ID_FILES_CLOSE)
                                       {
                                           DestroyWindow(hwnd);
                                           return 0;
                                       }
                                   }
                                   if (message == WM_NOTIFY)
                                   {
                                       NMHDR* header = reinterpret_cast<NMHDR*>(lparam);
                                       if (header->idFrom == ID_FILES_TREE && header->code == TVN_SELCHANGEDW)
                                       {
                                           NMTREEVIEWW* info = reinterpret_cast<NMTREEVIEWW*>(lparam);
                                           auto found = state->paths.find(info->itemNew.hItem);
                                           state->current =
                                               found == state->paths.end() ? std::string() : found->second;
                                           files_refresh(*state);
                                           return 0;
                                       }
                                       if (header->idFrom == ID_FILES_LIST && header->code == LVN_COLUMNCLICK)
                                       {
                                           NMLISTVIEW* click = reinterpret_cast<NMLISTVIEW*>(lparam);
                                           if (click->iSubItem == state->sort_column)
                                           {
                                               state->sort_asc = !state->sort_asc;
                                           }
                                           else
                                           {
                                               state->sort_column = click->iSubItem;
                                               state->sort_asc = true;
                                           }
                                           files_sort(*state);
                                           return 0;
                                       }
                                   }
                                   if (message == WM_CLOSE)
                                   {
                                       DestroyWindow(hwnd);
                                       return 0;
                                   }
                                   return DefWindowProcW(hwnd, message, wparam, lparam);
                               },
                               owner);
    if (state->window == nullptr)
    {
        return;
    }
    gui_text(state->window, L"Маска имени:", 20, 24, 90, 20);
    state->mask = gui_edit(state->window, ID_FILES_MASK, L"*", 115, 20, 180, 26);
    gui_button(state->window, ID_FILES_SHOW, L"Показать", 305, 18, 110, 30);
    gui_button(state->window, ID_FILES_CLOSE, L"◀ Назад", 840, 18, 120, 30);
    state->info = gui_text(state->window, L"", 20, 60, 800, 20);
    state->tree = CreateWindowExW(WS_EX_CLIENTEDGE, WC_TREEVIEWW, L"",
                                  WS_CHILD | WS_VISIBLE | WS_TABSTOP | TVS_HASLINES | TVS_HASBUTTONS |
                                      TVS_LINESATROOT,
                                  20, 90, 300, 490, state->window,
                                  reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_FILES_TREE)), app().instance,
                                  nullptr);
    SendMessageW(state->tree, WM_SETFONT, reinterpret_cast<WPARAM>(gui_font()), TRUE);
    state->list = gui_list(state->window, ID_FILES_LIST, 330, 90, 630, 490);
    gui_list_columns(state->list, {{L"Имя", 260}, {L"Размер", 100}, {L"Изменён", 150}, {L"Атрибуты", 110}});
    files_tree(*state);
    files_refresh(*state);
    gui_modal(state->window);
}

void images_cleanup(HWND owner)
{
    std::string error;
    Rows rows;
    if (!app().db->query("SELECT id_item, article, image_path FROM item WHERE image_path IS NOT NULL AND image_path <> ''",
                         rows, error))
    {
        gui_error(owner, error);
        return;
    }

    std::vector<std::string> lower_paths;
    std::vector<int> ids;
    std::vector<std::string> articles;
    std::vector<std::string> paths;
    for (const auto& row : rows)
    {
        ids.push_back(std::stoi(row[0]));
        articles.push_back(row[1]);
        paths.push_back(row[2]);
        lower_paths.push_back(lower_ascii(row[2]));
    }

    std::vector<std::string> files;
    std::string images_dir = app().config.path(app().config.image_dir);
    if (platform_path_exists(images_dir))
    {
        for (const auto& entry : platform_scan(images_dir))
        {
            if (entry.is_dir)
            {
                continue;
            }
            std::filesystem::path parent = std::filesystem::u8path(entry.full_path).parent_path();
            if (parent != std::filesystem::u8path(images_dir))
            {
                continue;
            }
            if (iequals(entry.name, "picture.png"))
            {
                continue;
            }
            files.push_back(entry.name);
        }
    }

    std::vector<std::string> orphans;
    for (const auto& file : files)
    {
        std::string lower = lower_ascii(file);
        bool used = false;
        for (const auto& known : lower_paths)
        {
            if (known == lower)
            {
                used = true;
                break;
            }
        }
        if (!used)
        {
            orphans.push_back(file);
        }
    }

    std::vector<size_t> lost;
    for (size_t index = 0; index < paths.size(); ++index)
    {
        if (!platform_path_exists(image_full_path(app().config, paths[index])))
        {
            lost.push_back(index);
        }
    }

    std::wstring text = L"Осиротевшие файлы (есть в каталоге, нет в БД): " + std::to_wstring(orphans.size()) + L"\r\n";
    for (size_t index = 0; index < orphans.size() && index < 20; ++index)
    {
        text += L"  " + to_wide(orphans[index]) + L"\r\n";
    }
    text += L"\r\nПотерянные ссылки (есть в БД, файла нет): " + std::to_wstring(lost.size()) + L"\r\n";
    for (size_t index = 0; index < lost.size() && index < 20; ++index)
    {
        text += L"  " + to_wide(articles[lost[index]]) + L" -> " + to_wide(paths[lost[index]]) + L"\r\n";
    }
    MessageBoxW(owner, text.c_str(), L"Изображения", MB_OK | MB_ICONINFORMATION);

    if (!orphans.empty() &&
        gui_confirm(owner, "Удалить осиротевшие файлы (" + std::to_string(orphans.size()) + ")?"))
    {
        int removed = 0;
        for (const auto& file : orphans)
        {
            std::string full = images_dir + "\\" + file;
            platform_set_readonly(full, false);
            if (platform_delete_file(full))
            {
                ++removed;
            }
        }
        journal_add(*app().db, app().user.id, "Очистка", "Изображения", "осиротевшие файлы",
                    "Удалено: " + std::to_string(removed));
        log_write("Удалены осиротевшие изображения: " + std::to_string(removed));
        gui_info(owner, "Удалено файлов: " + std::to_string(removed));
    }

    if (!lost.empty() && gui_confirm(owner, "Очистить потерянные ссылки в БД (" + std::to_string(lost.size()) + ")?"))
    {
        int cleared = 0;
        for (size_t index : lost)
        {
            Params params{std::to_string(ids[index])};
            std::string update_error;
            if (app().db->exec_params("UPDATE item SET image_path = NULL, row_version = row_version + 1 "
                                      "WHERE id_item = ?",
                                      params, update_error))
            {
                ++cleared;
            }
        }
        journal_add(*app().db, app().user.id, "Очистка", "Изображения", "потерянные ссылки",
                    "Очищено: " + std::to_string(cleared));
        log_write("Очищены потерянные ссылки на изображения: " + std::to_string(cleared));
        gui_info(owner, "Очищено ссылок: " + std::to_string(cleared));
    }
}

enum
{
    ID_BACKUP_LIST = 12001,
    ID_BACKUP_CREATE,
    ID_BACKUP_DELETE,
    ID_BACKUP_REFRESH,
    ID_BACKUP_CLOSE,
    ID_BACKUP_STATUS
};

struct BackupsState
{
    HWND window = nullptr;
    HWND list = nullptr;
    HWND status = nullptr;
    std::vector<BackupInfo> backups;
};

void backups_refresh(BackupsState& state)
{
    state.backups = list_backups(app().config);
    gui_list_clear(state.list);
    for (size_t index = 0; index < state.backups.size(); ++index)
    {
        const BackupInfo& info = state.backups[index];
        gui_list_add(state.list,
                     {to_wide(info.name), to_wide(format_size(info.size_bytes)), info.db_ok ? L"да" : L"нет",
                      info.images_ok ? L"да" : L"нет"},
                     static_cast<LPARAM>(index + 1));
    }
    std::wstring text = L"Резервных копий: " + std::to_wstring(state.backups.size());
    if (app().scheduler != nullptr)
    {
        text += L" | по расписанию: ";
        text += app().scheduler->is_running() ? L"включено" : L"выключено";
        std::string message = app().scheduler->last_message();
        if (!message.empty())
        {
            text += L" (" + to_wide(message) + L")";
        }
    }
    gui_set_text(state.status, text);
}

void backups_window(HWND owner)
{
    auto state = std::make_shared<BackupsState>();
    state->window = gui_window(gui_screen_title(L"Резервные копии"), 900, 540,
                               [state](HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) -> LRESULT
                               {
                                   if (message == WM_COMMAND)
                                   {
                                       int id = LOWORD(wparam);
                                       if (id == ID_BACKUP_CREATE)
                                       {
                                           std::string reason;
                                           if (!space_allows(app().config, reason))
                                           {
                                               gui_warn(hwnd, reason);
                                               return 0;
                                           }
                                           BackupInfo info;
                                           std::string error;
                                           if (create_backup(*app().db, app().config, info, error))
                                           {
                                               journal_add(*app().db, app().user.id, "Резервное копирование",
                                                           "База данных", info.name,
                                                           "Размер: " + format_size(info.size_bytes));
                                               gui_info(hwnd, "Создана копия " + info.name + " (" +
                                                                  format_size(info.size_bytes) + ")");
                                               backups_refresh(*state);
                                           }
                                           else
                                           {
                                               gui_error(hwnd, "Не удалось создать копию: " + error);
                                           }
                                           return 0;
                                       }
                                       if (id == ID_BACKUP_DELETE)
                                       {
                                           int number = static_cast<int>(gui_list_selected_data(state->list));
                                           if (number <= 0 || number > static_cast<int>(state->backups.size()))
                                           {
                                               gui_warn(hwnd, "Выберите копию в списке.");
                                               return 0;
                                           }
                                           const BackupInfo& info = state->backups[static_cast<size_t>(number - 1)];
                                           if (!gui_confirm(hwnd, "Удалить копию " + info.name + "?"))
                                           {
                                               return 0;
                                           }
                                           for (const auto& entry : platform_scan(info.path))
                                           {
                                               if (!entry.is_dir)
                                               {
                                                   platform_set_readonly(entry.full_path, false);
                                               }
                                           }
                                           if (platform_delete_tree(info.path))
                                           {
                                               journal_add(*app().db, app().user.id, "Удаление", "Резервная копия",
                                                           info.name, std::string());
                                               log_write("Удалена резервная копия " + info.name);
                                               backups_refresh(*state);
                                           }
                                           else
                                           {
                                               gui_error(hwnd, "Не удалось удалить копию (файл занят или нет прав).");
                                           }
                                           return 0;
                                       }
                                       if (id == ID_BACKUP_REFRESH)
                                       {
                                           backups_refresh(*state);
                                           return 0;
                                       }
                                       if (id == ID_BACKUP_CLOSE)
                                       {
                                           DestroyWindow(hwnd);
                                           return 0;
                                       }
                                   }
                                   if (message == WM_CLOSE)
                                   {
                                       DestroyWindow(hwnd);
                                       return 0;
                                   }
                                   return DefWindowProcW(hwnd, message, wparam, lparam);
                               },
                               owner);
    if (state->window == nullptr)
    {
        return;
    }
    state->status = gui_text(state->window, L"", 20, 20, 860, 20);
    state->list = gui_list(state->window, ID_BACKUP_LIST, 20, 50, 860, 420);
    gui_list_columns(state->list, {{L"Имя", 400}, {L"Размер", 140}, {L"БД", 100}, {L"Изображения", 140}});
    gui_button(state->window, ID_BACKUP_CREATE, L"Создать копию", 20, 485, 160, 32);
    gui_button(state->window, ID_BACKUP_DELETE, L"Удалить копию", 190, 485, 160, 32);
    gui_button(state->window, ID_BACKUP_REFRESH, L"Обновить", 360, 485, 130, 32);
    gui_button(state->window, ID_BACKUP_CLOSE, L"◀ Назад", 760, 485, 120, 32);
    backups_refresh(*state);
    gui_modal(state->window);
}

std::vector<std::string> receipt_lines(const Order& order)
{
    std::vector<std::string> lines;
    lines.push_back("Магазин музыкальных инструментов «Гармония»");
    lines.push_back("ТАЛОН ПОЛУЧЕНИЯ ЗАКАЗА");
    lines.push_back("--------------------------------------------------");
    lines.push_back("Заказ: " + order.number + "    Дата заказа: " + iso_to_display(order.order_date));
    lines.push_back("Дата доставки: " + iso_to_display(order.delivery_date));
    lines.push_back("Пункт выдачи: " + order.pickup_address);
    lines.push_back("Клиент: " + order.customer_name);
    lines.push_back("");
    lines.push_back("Состав заказа:");
    for (const auto& line : order.lines)
    {
        long long line_total = final_price(line.unit_price_cents, line.discount_hundredths) * line.quantity;
        lines.push_back("  " + line.article + " " + line.name);
        lines.push_back("     " + std::to_string(line.quantity) + " x " + format_money(line.unit_price_cents) + " - " +
                        format_percent(line.discount_hundredths) + " = " + format_money(line_total));
    }
    lines.push_back("");
    lines.push_back("Итог: " + format_money(order_total(order.lines)));
    lines.push_back("Код получения: " + order.pickup_code);
    lines.push_back("");
    lines.push_back("Спасибо за покупку!");
    return lines;
}

enum
{
    ID_PRINT_NUMBER = 13001,
    ID_PRINT_FIND,
    ID_PRINT_PREVIEW,
    ID_PRINT_PRINTER,
    ID_PRINT_RUN,
    ID_PRINT_RESULT,
    ID_PRINT_CLOSE
};

const UINT kPrintDone = WM_APP + 21;

struct PrintState
{
    HWND window = nullptr;
    HWND number = nullptr;
    HWND preview = nullptr;
    HWND printer = nullptr;
    HWND result = nullptr;
    HWND run_button = nullptr;
    Order order;
    std::vector<std::string> lines;
    bool loaded = false;
    bool busy = false;
    bool ok = false;
    bool pdf = false;
    std::string target;
    std::string order_number;
    std::string error;
    std::mutex guard;
};

void print_find(PrintState& state)
{
    std::string number = trim(to_utf8(gui_text_of(state.number)));
    if (number.empty())
    {
        gui_warn(state.window, "Введите номер заказа.");
        return;
    }
    Order order;
    std::string error;
    if (!order_load_by_number(*app().db, number, order, error))
    {
        gui_error(state.window, error);
        return;
    }
    state.order = order;
    state.lines = receipt_lines(order);
    state.loaded = true;
    std::wstring text;
    for (const auto& line : state.lines)
    {
        text += to_wide(line) + L"\r\n";
    }
    gui_set_text(state.preview, text);

    SendMessageW(state.printer, CB_RESETCONTENT, 0, 0);
    std::vector<PrinterEntry> printers = platform_printers();
    for (size_t index = 0; index < printers.size(); ++index)
    {
        gui_combo_add(state.printer, to_wide(printers[index].name) + (printers[index].is_default ? L" (по умолчанию)" : L""),
                      static_cast<LPARAM>(index));
    }
    gui_combo_add(state.printer, L"Сохранить в PDF (каталог экспорта)", -1);
    if (SendMessageW(state.printer, CB_GETCOUNT, 0, 0) > 0)
    {
        SendMessageW(state.printer, CB_SETCURSEL, 0, 0);
    }
    gui_set_text(state.result, L"Заказ " + to_wide(order.number) + L" готов к печати.");
}

void print_run(const std::shared_ptr<PrintState>& state)
{
    if (!state->loaded)
    {
        gui_warn(state->window, "Сначала найдите заказ.");
        return;
    }
    if (state->busy)
    {
        return;
    }
    std::string reason;
    if (!space_allows(app().config, reason))
    {
        gui_warn(state->window, reason);
        return;
    }
    int index = gui_combo_data(state->printer);
    std::string document = "Талон заказа " + state->order.number;
    bool pdf = index < 0;
    std::string target;
    if (pdf)
    {
        target = app().config.export_dir + "\\receipt_" + state->order.number + "_" + timestamp_for_file() + ".pdf";
    }
    else
    {
        std::vector<PrinterEntry> printers = platform_printers();
        if (index >= static_cast<int>(printers.size()))
        {
            gui_error(state->window, "Принтер не найден.");
            return;
        }
        target = printers[static_cast<size_t>(index)].name;
    }

    state->busy = true;
    state->ok = false;
    state->pdf = pdf;
    state->target = target;
    state->order_number = state->order.number;
    state->error.clear();
    if (state->run_button)
    {
        EnableWindow(state->run_button, FALSE);
    }
    gui_set_text(state->result, pdf ? L"Сохраняется PDF..." : L"Отправка на печать...");

    std::vector<std::string> lines = state->lines;
    std::string path = app().config.path(target);
    std::thread([state, pdf, target, document, lines, path]()
                {
                    std::string error;
                    bool ok = pdf ? platform_print_pdf(document, path, lines, error)
                                  : platform_print(target, document, lines, error);
                    {
                        std::lock_guard<std::mutex> lock(state->guard);
                        state->ok = ok;
                        state->error = error;
                    }
                    PostMessageW(state->window, kPrintDone, 0, 0);
                })
        .detach();
}

void print_done(const std::shared_ptr<PrintState>& state)
{
    bool ok = false;
    bool pdf = false;
    std::string target;
    std::string order_number;
    std::string error;
    {
        std::lock_guard<std::mutex> lock(state->guard);
        ok = state->ok;
        pdf = state->pdf;
        target = state->target;
        order_number = state->order_number;
        error = state->error;
        state->busy = false;
    }
    if (state->run_button)
    {
        EnableWindow(state->run_button, TRUE);
    }
    if (!ok)
    {
        gui_set_text(state->result, L"");
        gui_error(state->window, (pdf ? "Не удалось сохранить PDF: " : "Ошибка печати: ") + error);
        return;
    }
    if (pdf)
    {
        journal_add(*app().db, app().user.id, "Печать", "Заказ", order_number, "PDF: " + target);
        log_write("Талон заказа " + order_number + " сохранён в PDF: " + target);
        gui_set_text(state->result, L"PDF сохранён: " + to_wide(target));
    }
    else
    {
        journal_add(*app().db, app().user.id, "Печать", "Заказ", order_number, "Принтер: " + target);
        log_write("Талон заказа " + order_number + " отправлен на принтер " + target);
        gui_set_text(state->result, L"Документ отправлен на печать: " + to_wide(target));
    }
}

void print_window(HWND owner)
{
    auto state = std::make_shared<PrintState>();
    state->window = gui_window(gui_screen_title(L"Печать талона получения"), 780, 600,
                               [state](HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) -> LRESULT
                               {
                                   if (message == kPrintDone)
                                   {
                                       print_done(state);
                                       return 0;
                                   }
                                   if (message == WM_COMMAND)
                                   {
                                       int id = LOWORD(wparam);
                                       if (id == ID_PRINT_FIND)
                                       {
                                           print_find(*state);
                                           return 0;
                                       }
                                       if (id == ID_PRINT_RUN)
                                       {
                                           print_run(state);
                                           return 0;
                                       }
                                       if (id == ID_PRINT_CLOSE)
                                       {
                                           if (state->busy)
                                           {
                                               gui_warn(hwnd, "Дождитесь завершения печати.");
                                               return 0;
                                           }
                                           DestroyWindow(hwnd);
                                           return 0;
                                       }
                                   }
                                   if (message == WM_CLOSE)
                                   {
                                       if (state->busy)
                                       {
                                           gui_warn(hwnd, "Дождитесь завершения печати.");
                                           return 0;
                                       }
                                       DestroyWindow(hwnd);
                                       return 0;
                                   }
                                   return DefWindowProcW(hwnd, message, wparam, lparam);
                               },
                               owner);
    if (state->window == nullptr)
    {
        return;
    }
    gui_text(state->window, L"Номер заказа:", 20, 24, 100, 20);
    state->number = gui_edit(state->window, ID_PRINT_NUMBER, L"", 125, 20, 160, 26);
    gui_button(state->window, ID_PRINT_FIND, L"Найти", 300, 18, 110, 30);
    gui_button(state->window, ID_PRINT_CLOSE, L"◀ Назад", 640, 18, 120, 30);
    state->preview = gui_edit(state->window, ID_PRINT_PREVIEW, L"", 20, 60, 740, 340,
                              ES_MULTILINE | ES_READONLY | WS_VSCROLL | ES_AUTOVSCROLL);
    gui_text(state->window, L"Устройство:", 20, 424, 100, 20);
    state->printer = gui_combo(state->window, ID_PRINT_PRINTER, 125, 420, 470, 300);
    state->run_button = gui_button(state->window, ID_PRINT_RUN, L"Печать", 610, 418, 150, 32);
    state->result = gui_text(state->window, L"", 20, 470, 740, 20);
    gui_modal(state->window);
}

enum
{
    ID_PROC_FILTER = 14001,
    ID_PROC_REFRESH,
    ID_PROC_LIST,
    ID_PROC_KILL,
    ID_PROC_INFO,
    ID_PROC_CLOSE
};

struct ProcessState
{
    HWND window = nullptr;
    HWND filter = nullptr;
    HWND list = nullptr;
    HWND info = nullptr;
};

void processes_refresh(ProcessState& state)
{
    std::string filter = lower_ascii(trim(to_utf8(gui_text_of(state.filter))));
    if (filter.empty())
    {
        filter = "*";
        gui_set_text(state.filter, L"*");
    }
    std::vector<ChildProcessEntry> processes = child_process_list();
    gui_list_clear(state.list);
    int shown = 0;
    for (const auto& process : processes)
    {
        if (filter != "*" && lower_ascii(process.name).find(filter) == std::string::npos)
        {
            continue;
        }
        gui_list_add(state.list,
                     {std::to_wstring(process.pid), to_wide(process.name), to_wide(process.started),
                      to_wide(process.state), to_wide(format_size(static_cast<long long>(process.memory_bytes))),
                      std::to_wstring(process.cpu_ms / 1000) + L" с"},
                     static_cast<LPARAM>(process.pid));
        ++shown;
    }
    gui_set_text(state.info, L"Процессов, запущенных системой: " + std::to_wstring(shown) + L" из " +
                                 std::to_wstring(processes.size()));
}

void processes_window(HWND owner)
{
    auto state = std::make_shared<ProcessState>();
    state->window = gui_window(gui_screen_title(L"Процессы"), 900, 600,
                               [state](HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) -> LRESULT
                               {
                                   if (message == WM_COMMAND)
                                   {
                                       int id = LOWORD(wparam);
                                       if (id == ID_PROC_REFRESH)
                                       {
                                           processes_refresh(*state);
                                           return 0;
                                       }
                                       if (id == ID_PROC_KILL)
                                       {
                                           unsigned long pid =
                                               static_cast<unsigned long>(gui_list_selected_data(state->list));
                                           if (pid == 0)
                                           {
                                               gui_warn(hwnd, "Выберите процесс.");
                                               return 0;
                                           }
                                           if (pid == GetCurrentProcessId())
                                           {
                                               gui_warn(hwnd,
                                                        "Это процесс самого приложения. Завершите его через главное "
                                                        "меню.");
                                               return 0;
                                           }
                                           std::string name;
                                           unsigned long long memory = 0;
                                           unsigned long long cpu = 0;
                                           bool alive = false;
                                           if (!platform_process_info(pid, name, memory, cpu, alive) || !alive)
                                           {
                                               gui_warn(hwnd, "Процесс с таким PID не найден.");
                                               return 0;
                                           }
                                           if (!gui_confirm(hwnd, "Завершить процесс " + name + " (PID " +
                                                                      std::to_string(pid) + ")?"))
                                           {
                                               return 0;
                                           }
                                           if (platform_terminate(pid))
                                           {
                                               child_process_finish(pid, false);
                                               journal_add(*app().db, app().user.id, "Завершение", "Процесс",
                                                           std::to_string(pid), name);
                                               log_write("Завершён процесс " + name + " (PID " +
                                                         std::to_string(pid) + ")");
                                               processes_refresh(*state);
                                           }
                                           else
                                           {
                                               gui_error(hwnd,
                                                         "Не удалось завершить процесс (нет прав или он уже завершён).");
                                           }
                                           return 0;
                                       }
                                       if (id == ID_PROC_CLOSE)
                                       {
                                           DestroyWindow(hwnd);
                                           return 0;
                                       }
                                   }
                                   if (message == WM_CLOSE)
                                   {
                                       DestroyWindow(hwnd);
                                       return 0;
                                   }
                                   return DefWindowProcW(hwnd, message, wparam, lparam);
                               },
                               owner);
    if (state->window == nullptr)
    {
        return;
    }
    gui_text(state->window, L"Фильтр по имени:", 20, 24, 110, 20);
    state->filter = gui_edit(state->window, ID_PROC_FILTER, L"*", 135, 20, 200, 26);
    gui_button(state->window, ID_PROC_REFRESH, L"Обновить", 350, 18, 120, 30);
    gui_button(state->window, ID_PROC_CLOSE, L"◀ Назад", 760, 18, 120, 30);
    state->info = gui_text(state->window, L"", 20, 58, 600, 20);
    state->list = gui_list(state->window, ID_PROC_LIST, 20, 85, 860, 440);
    gui_list_columns(state->list, {{L"PID", 80},
                                   {L"Имя", 190},
                                   {L"Запуск", 170},
                                   {L"Состояние", 140},
                                   {L"Память", 130},
                                   {L"ЦП", 120}});
    gui_button(state->window, ID_PROC_KILL, L"Завершить процесс", 20, 540, 180, 32);
    processes_refresh(*state);
    gui_modal(state->window);
}

enum
{
    ID_SOUND_INFO = 15001,
    ID_SOUND_WARN,
    ID_SOUND_ERROR,
    ID_SOUND_VOLUME,
    ID_SOUND_SAVE,
    ID_SOUND_CLOSE,
    ID_SOUND_LABEL
};

struct SoundState
{
    HWND window = nullptr;
    HWND label = nullptr;
    HWND volume = nullptr;
};

void sound_check(SoundState& state, Signal signal)
{
    std::string title = signal_title(signal);
    notify_event(*app().db, app().config, app().user.id, signal, "Проверка сигнала", "Проверка сигнала " + title);
    gui_set_text(state.label, L"Сигнал «" + to_wide(title) + L"» выполнен.");
}

void sound_save(SoundState& state)
{
    std::string text = trim(to_utf8(gui_text_of(state.volume)));
    if (text.empty() || text.size() > 3)
    {
        gui_warn(state.window, "Укажите громкость от 0 до 100.");
        return;
    }
    for (char ch : text)
    {
        if (ch < '0' || ch > '9')
        {
            gui_warn(state.window, "Громкость — целое число от 0 до 100.");
            return;
        }
    }
    int volume = std::stoi(text);
    if (volume < 0 || volume > 100)
    {
        gui_warn(state.window, "Громкость должна быть от 0 до 100.");
        return;
    }
    int old_volume = app().config.tone_volume;
    app().config.tone_volume = volume;
    notify_volume_change(*app().db, app().config, app().user.id, old_volume, volume);
    app().config.save(app().config.path("config.ini"));
    gui_set_text(state.label, L"Громкость сохранена в config.ini.");
}

void sound_window(HWND owner)
{
    auto state = std::make_shared<SoundState>();
    state->window = gui_window(gui_screen_title(L"Аудиоустройство вывода"), 560, 380,
                               [state](HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) -> LRESULT
                               {
                                   if (message == WM_COMMAND)
                                   {
                                       int id = LOWORD(wparam);
                                       if (id == ID_SOUND_INFO)
                                       {
                                           sound_check(*state, Signal::Info);
                                           return 0;
                                       }
                                       if (id == ID_SOUND_WARN)
                                       {
                                           sound_check(*state, Signal::Warning);
                                           return 0;
                                       }
                                       if (id == ID_SOUND_ERROR)
                                       {
                                           sound_check(*state, Signal::Error);
                                           return 0;
                                       }
                                       if (id == ID_SOUND_SAVE)
                                       {
                                           sound_save(*state);
                                           return 0;
                                       }
                                       if (id == ID_SOUND_CLOSE)
                                       {
                                           DestroyWindow(hwnd);
                                           return 0;
                                       }
                                   }
                                   if (message == WM_CLOSE)
                                   {
                                       DestroyWindow(hwnd);
                                       return 0;
                                   }
                                   return DefWindowProcW(hwnd, message, wparam, lparam);
                               },
                               owner);
    if (state->window == nullptr)
    {
        return;
    }
    HWND window = state->window;
    bool available = platform_audio_available();
    std::wstring text = L"Устройство вывода звука: ";
    text += available ? L"доступно" : L"не найдено";
    gui_text(window, text, 20, 20, 500, 20);
    gui_text(window, L"Информация: " + std::to_wstring(app().config.tone_info_hz) + L" Гц", 20, 50, 300, 20);
    gui_text(window, L"Предупреждение: " + std::to_wstring(app().config.tone_warn_hz) + L" Гц", 20, 76, 300, 20);
    gui_text(window, L"Ошибка: " + std::to_wstring(app().config.tone_error_hz) + L" Гц", 20, 102, 300, 20);
    gui_text(window, L"Длительность: " + std::to_wstring(app().config.tone_duration_ms) + L" мс", 20, 128, 300, 20);

    gui_button(window, ID_SOUND_INFO, L"Проверить информацию", 20, 165, 200, 32);
    gui_button(window, ID_SOUND_WARN, L"Проверить предупреждение", 230, 165, 210, 32);
    gui_button(window, ID_SOUND_ERROR, L"Проверить ошибку", 450, 165, 90, 32);

    gui_text(window, L"Громкость, %:", 20, 222, 90, 20);
    state->volume = gui_edit(window, ID_SOUND_VOLUME, std::to_wstring(app().config.tone_volume), 115, 218, 100, 26);
    gui_button(window, ID_SOUND_SAVE, L"Сохранить", 230, 216, 120, 30);
    state->label = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE, 20, 262, 520, 20, window,
                                   reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_SOUND_LABEL)), app().instance,
                                   nullptr);
    SendMessageW(state->label, WM_SETFONT, reinterpret_cast<WPARAM>(gui_font()), TRUE);
    gui_button(window, ID_SOUND_CLOSE, L"◀ Назад", 400, 300, 130, 32);
    gui_modal(window);
}
}

void gui_system()
{
    auto state = std::make_shared<HWND>(nullptr);
    *state = gui_window(gui_screen_title(L"Система"), 540, 440,
                        [state](HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) -> LRESULT
                        {
                            if (message == WM_COMMAND)
                            {
                                int id = LOWORD(wparam);
                                if (id == ID_SYS_INFO)
                                {
                                    system_info_window(hwnd);
                                    return 0;
                                }
                                if (id == ID_SYS_FILES)
                                {
                                    files_window(hwnd);
                                    return 0;
                                }
                                if (id == ID_SYS_IMAGES)
                                {
                                    images_cleanup(hwnd);
                                    return 0;
                                }
                                if (id == ID_SYS_BACKUPS)
                                {
                                    backups_window(hwnd);
                                    return 0;
                                }
                                if (id == ID_SYS_PRINT)
                                {
                                    print_window(hwnd);
                                    return 0;
                                }
                                if (id == ID_SYS_PROCESSES)
                                {
                                    processes_window(hwnd);
                                    return 0;
                                }
                                if (id == ID_SYS_SOUND)
                                {
                                    sound_window(hwnd);
                                    return 0;
                                }
                                if (id == ID_SYS_CLOSE)
                                {
                                    DestroyWindow(hwnd);
                                    return 0;
                                }
                            }
                            if (message == WM_CLOSE)
                            {
                                DestroyWindow(hwnd);
                                return 0;
                            }
                            return DefWindowProcW(hwnd, message, wparam, lparam);
                        });
    if (*state == nullptr)
    {
        return;
    }
    HWND window = *state;
    gui_text(window, L"Системные функции", 20, 16, 480, 20);
    gui_button(window, ID_SYS_INFO, L"Сведения о компьютере", 20, 50, 480, 34);
    gui_button(window, ID_SYS_FILES, L"Файлы рабочих каталогов", 20, 92, 480, 34);
    gui_button(window, ID_SYS_IMAGES, L"Изображения: осиротевшие и потерянные", 20, 134, 480, 34);
    gui_button(window, ID_SYS_BACKUPS, L"Резервные копии", 20, 176, 480, 34);
    gui_button(window, ID_SYS_PRINT, L"Печать талона получения", 20, 218, 480, 34);
    gui_button(window, ID_SYS_PROCESSES, L"Процессы", 20, 260, 480, 34);
    gui_button(window, ID_SYS_SOUND, L"Звуковые сигналы", 20, 302, 480, 34);
    gui_button(window, ID_SYS_CLOSE, L"◀ Назад", 20, 360, 480, 34);
    gui_modal(window);
}
