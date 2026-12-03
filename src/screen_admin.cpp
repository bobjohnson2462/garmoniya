// Назначение: экраны журнала, отчётов, копий и дублей.
// Автор: студент, 30.11.2026.

#include "app.h"

#include <windows.h>
#include <algorithm>
#include <iostream>
#include <string>
#include <vector>




#include <iostream>
#include <vector>

namespace
{
const char* kActions[] = {"Вход", "Неудачный вход", "Добавление", "Редактирование", "Удаление", "Отмена", "Повтор"};
const int kActionCount = sizeof(kActions) / sizeof(kActions[0]);

std::string filter_title(const JournalFilter& filter)
{
    std::string user = filter.user_id > 0 ? std::to_string(filter.user_id) : "все";
    std::string action = filter.action.empty() ? "все" : filter.action;
    std::string period = "весь период";
    if (!filter.date_from.empty() || !filter.date_to.empty())
    {
        period = (filter.date_from.empty() ? "..." : iso_to_display(filter.date_from)) + " — " +
                 (filter.date_to.empty() ? "..." : iso_to_display(filter.date_to));
    }
    return "пользователь " + user + " | тип: " + action + " | " + period;
}

void journal_view(Db& db)
{
    JournalFilter filter;
    std::vector<RefItem> users;
    std::string error;
    load_refs(db, "SELECT id_user, full_name FROM app_user ORDER BY full_name", users, error);

    for (;;)
    {
        std::vector<JournalEntry> entries;
        if (!journal_load(db, filter, 30, entries, error))
        {
            print_error(error);
            pause_screen();
            return;
        }
        clear_screen();
        print_app_header("Журнал действий", "");
        std::cout << "  Фильтр: " << filter_title(filter) << "\n\n";
        if (entries.empty())
        {
            print_warn("Записей нет.");
        }
        for (const auto& entry : entries)
        {
            std::cout << "  " << entry.created_at << " | " << entry.user_name << " | " << entry.action << " | "
                      << entry.entity << " " << entry.entity_id << " | " << entry.details << "\n";
        }
        std::cout << "\n  1 — пользователь, 2 — тип операции, 3 — период, 0 — назад\n";
        std::string command = read_text("  Команда: ");
        if (command.empty() || command == "0")
        {
            return;
        }
        if (command == "1")
        {
            print_refs(users, "Пользователи:");
            std::cout << "    0) все\n";
            int choice = read_int("  Номер: ", 0, static_cast<int>(users.size()));
            filter.user_id = choice > 0 ? users[static_cast<size_t>(choice - 1)].id : 0;
        }
        else if (command == "2")
        {
            for (int index = 0; index < kActionCount; ++index)
            {
                std::cout << "    " << (index + 1) << ") " << kActions[index] << "\n";
            }
            std::cout << "    0) все\n";
            int choice = read_int("  Номер: ", 0, kActionCount);
            filter.action = choice > 0 ? kActions[choice - 1] : "";
        }
        else if (command == "3")
        {
            std::string text = read_text("  Дата с (дд.мм.гггг, пусто — сбросить): ");
            std::string iso;
            filter.date_from = parse_date_ddmmyyyy(text, iso) ? iso : "";
            text = read_text("  Дата по (дд.мм.гггг, пусто — сбросить): ");
            filter.date_to = parse_date_ddmmyyyy(text, iso) ? iso : "";
        }
    }
}

void print_stack(const std::vector<std::string>& titles, const char* empty_text)
{
    if (titles.empty())
    {
        std::cout << "    " << empty_text << "\n";
        return;
    }
    int number = 1;
    for (const auto& title : titles)
    {
        std::cout << "    " << number++ << ") " << title << "\n";
    }
}
} // namespace

void journal_screen(Db& db, const User& user, History& history)
{
    for (;;)
    {
        clear_screen();
        print_app_header("Журнал и отмена операций", user.full_name);
        std::cout << "  Доступно к отмене (не более " << 6 << "):\n";
        print_stack(history.undo_titles(), "нет операций");
        std::cout << "  Доступно к повтору:\n";
        print_stack(history.redo_titles(), "нет операций");
        std::cout << "\n  1 — журнал действий, 2 — отменить последнюю, 3 — повторить, 0 — назад\n";

        std::string command = read_text("  Команда: ");
        if (command.empty() || command == "0")
        {
            return;
        }
        if (command == "1")
        {
            journal_view(db);
            continue;
        }
        if (command == "2" || command == "3")
        {
            std::string info;
            bool ok = command == "2" ? history.undo(db, user.id, info) : history.redo(db, user.id, info);
            if (ok)
            {
                print_ok(info);
            }
            else
            {
                print_warn(info);
            }
            pause_screen();
            continue;
        }
        print_warn("Неизвестная команда.");
        pause_screen();
    }
}




#include <iostream>

namespace
{
void show_preview(const ReportData& report, size_t limit)
{
    std::cout << "  " << report.name << " (строк: " << report.rows.size() << ")\n";
    std::string header_line;
    for (size_t index = 0; index < report.headers.size(); ++index)
    {
        if (index > 0)
        {
            header_line += " | ";
        }
        header_line += report.headers[index];
    }
    set_color(ui::kBrown);
    std::cout << "  " << header_line << "\n";
    reset_color();
    size_t printed = 0;
    for (const auto& row : report.rows)
    {
        if (printed >= limit)
        {
            std::cout << "  ...\n";
            break;
        }
        std::string line;
        for (size_t index = 0; index < row.size(); ++index)
        {
            if (index > 0)
            {
                line += " | ";
            }
            line += row[index];
        }
        std::cout << "  " << line << "\n";
        ++printed;
    }
}

bool export_and_print(const Config& config, const ReportData& report, const std::string& file_base)
{
    std::string reason;
    if (!space_allows(config, reason))
    {
        print_warn(reason);
        return false;
    }
    std::string csv_path;
    std::string xml_path;
    std::string error;
    if (!export_report(config, report, file_base, csv_path, xml_path, error))
    {
        print_error(error);
        return false;
    }
    print_ok("CSV: " + csv_path);
    print_ok("XML: " + xml_path);
    return true;
}

void stock_report(Db& db, const Config& config)
{
    ReportData report;
    std::string error;
    if (!build_stock_report(db, report, error))
    {
        print_error(error);
        return;
    }
    show_preview(report, 15);
    export_and_print(config, report, "report_stock");
}

void orders_report(Db& db, const Config& config)
{
    std::string from_iso;
    std::string to_iso;
    std::string text = read_text("  Дата с (дд.мм.гггг, пусто — без ограничения): ");
    if (!text.empty())
    {
        if (!parse_date_ddmmyyyy(text, from_iso))
        {
            print_warn("Неверная дата, ограничение не применено.");
            from_iso.clear();
        }
    }
    text = read_text("  Дата по (дд.мм.гггг, пусто — без ограничения): ");
    if (!text.empty())
    {
        if (!parse_date_ddmmyyyy(text, to_iso))
        {
            print_warn("Неверная дата, ограничение не применено.");
            to_iso.clear();
        }
    }

    ReportData report;
    std::string error;
    if (!build_orders_report(db, from_iso, to_iso, report, error))
    {
        print_error(error);
        return;
    }
    show_preview(report, 15);
    export_and_print(config, report, "report_orders");
}

void users_report(Db& db, const Config& config)
{
    ReportData report;
    std::string error;
    if (!build_users_report(db, report, error))
    {
        print_error(error);
        return;
    }
    show_preview(report, 15);
    export_and_print(config, report, "report_users");
}

void pickup_report(Db& db, const Config& config)
{
    ReportData report;
    std::string error;
    if (!build_pickup_report(db, report, error))
    {
        print_error(error);
        return;
    }
    show_preview(report, 15);
    export_and_print(config, report, "report_pickup_points");
}
} // namespace

void reports_screen(Db& db, const User& user, const Config& config)
{
    for (;;)
    {
        clear_screen();
        print_app_header("Отчёты и выгрузки", user.full_name);
        std::cout << "  1 — остатки и позиции\n";
        std::cout << "  2 — заказы за период\n";
        std::cout << "  3 — пользователи\n";
        std::cout << "  4 — пункты выдачи\n";
        std::cout << "  0 — назад\n";
        std::cout << "  Каталог экспорта: " << config.path(config.export_dir) << "\n";

        int choice = read_int("  Выбор: ", 0, 4);
        if (choice <= 0)
        {
            return;
        }
        if (choice == 1)
        {
            stock_report(db, config);
        }
        else if (choice == 2)
        {
            orders_report(db, config);
        }
        else if (choice == 3)
        {
            users_report(db, config);
        }
        else
        {
            pickup_report(db, config);
        }
        pause_screen();
    }
}




#include <iostream>
#include <string>
#include <vector>

void backups_screen(Db& db, const User& user, const Config& config, BackupScheduler* scheduler)
{
    for (;;)
    {
        clear_screen();
        print_app_header("Резервные копии", user.full_name);
        if (scheduler != nullptr)
        {
            std::string message = scheduler->last_message();
            std::cout << "  По расписанию: "
                      << (scheduler->is_running() ? "включено" : "выключено");
            if (!message.empty())
            {
                std::cout << " (" << message << ")";
            }
            std::cout << "\n\n";
        }

        std::vector<BackupInfo> backups = list_backups(config);
        if (backups.empty())
        {
            print_warn("Резервных копий пока нет.");
        }
        for (size_t index = 0; index < backups.size(); ++index)
        {
            const BackupInfo& info = backups[index];
            std::cout << "  " << (index + 1) << ". " << info.name << " — " << format_size(info.size_bytes)
                      << (info.db_ok ? " | БД" : "") << (info.images_ok ? " | изображения" : "") << "\n";
        }
        std::cout << "\n  c — создать копию, d — удалить копию, 0 — назад\n";

        std::string command = read_text("  Команда: ");
        if (command.empty() || command == "0")
        {
            return;
        }
        if (iequals(command, "c"))
        {
            std::string reason;
            if (!space_allows(config, reason))
            {
                print_warn(reason);
                pause_screen();
                continue;
            }
            std::cout << "  Создание копии...\n";
            BackupInfo info;
            std::string error;
            if (create_backup(db, config, info, error))
            {
                print_ok("Создана копия " + info.name + " (" + format_size(info.size_bytes) + ")");
                journal_add(db, user.id, "Резервное копирование", "База данных", info.name,
                            "Размер: " + format_size(info.size_bytes));
            }
            else
            {
                print_error("Не удалось создать копию: " + error);
            }
            pause_screen();
        }
        else if (iequals(command, "d"))
        {
            int number = read_int("  Номер копии (0 — отмена): ", 0, static_cast<int>(backups.size()));
            if (number <= 0)
            {
                continue;
            }
            const BackupInfo& info = backups[static_cast<size_t>(number - 1)];
            if (!ask_yes_no("Удалить копию " + info.name + "?"))
            {
                continue;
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
                print_ok("Копия удалена.");
                journal_add(db, user.id, "Удаление", "Резервная копия", info.name, std::string());
                log_write("Удалена резервная копия " + info.name);
            }
            else
            {
                print_error("Не удалось удалить копию (файл занят или нет прав).");
            }
            pause_screen();
        }
    }
}




#include <algorithm>
#include <iostream>
#include <string>
#include <vector>

namespace
{
const size_t kShownGroups = 20;

bool load_clients(Db& db, std::vector<ClientRecord>& clients, std::string& error)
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

void print_members(const DuplicateGroup& group, const std::vector<ClientRecord>& clients, bool numbered)
{
    int number = 0;
    for (int id : group.member_ids)
    {
        const ClientRecord* client = find_client(clients, id);
        ++number;
        if (numbered)
        {
            std::cout << "    " << number << ") ";
        }
        else
        {
            std::cout << "      ";
        }
        std::cout << "#" << id;
        if (client != nullptr)
        {
            std::cout << " " << client->full_name << " | " << client->phone_norm << " | " << client->email_norm
                      << " | " << client->birth_date;
        }
        std::cout << "\n";
    }
}

void print_group(size_t number, const DuplicateGroup& group, const std::vector<ClientRecord>& clients)
{
    set_color(ui::kCyan);
    std::cout << "  Группа " << number << " (записей: " << group.member_ids.size() << ")\n";
    reset_color();
    print_members(group, clients, false);
    std::cout << "      Причины: ";
    for (size_t index = 0; index < group.reasons.size(); ++index)
    {
        if (index > 0)
        {
            std::cout << "; ";
        }
        std::cout << group.reasons[index];
    }
    std::cout << "\n\n";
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
} // namespace

void duplicates_screen(Db& db, const User& user)
{
    for (;;)
    {
        clear_screen();
        print_app_header("Дубли клиентов", user.full_name);

        std::vector<ClientRecord> clients;
        std::string error;
        if (!load_clients(db, clients, error))
        {
            print_error(error);
            pause_screen();
            return;
        }
        std::vector<DuplicateGroup> groups = find_duplicates(clients);
        std::cout << "  Записей клиентов: " << clients.size() << "\n";
        if (groups.empty())
        {
            print_ok("Дубли не обнаружены.");
            pause_screen();
            return;
        }
        std::cout << "  Групп дублей: " << groups.size() << "\n\n";

        size_t shown = std::min(groups.size(), kShownGroups);
        for (size_t index = 0; index < shown; ++index)
        {
            print_group(index + 1, groups[index], clients);
        }
        if (shown < groups.size())
        {
            print_warn("Показаны первые " + std::to_string(shown) + " групп. Объедините их и обновите список.");
        }

        std::cout << "  1 — объединить группу, 2 — обновить, 0 — назад\n";
        std::string command = read_text("  Команда: ");
        if (command.empty() || command == "0")
        {
            return;
        }
        if (command != "1")
        {
            print_warn("Неизвестная команда.");
            pause_screen();
            continue;
        }

        int number = read_int("  Номер группы: ", 1, static_cast<int>(shown));
        const DuplicateGroup& group = groups[static_cast<size_t>(number - 1)];
        std::cout << "  Выберите основную запись, в неё вольются остальные:\n";
        print_members(group, clients, true);
        int choice = read_int("  Номер основной записи: ", 1, static_cast<int>(group.member_ids.size()));
        int main_id = group.member_ids[static_cast<size_t>(choice - 1)];
        if (!ask_yes_no("Объединить группу в запись #" + std::to_string(main_id) + "?"))
        {
            continue;
        }
        if (merge_group(db, user, group, main_id, error))
        {
            print_ok("Записи объединены, заказы и журнал перенесены в #" + std::to_string(main_id) + ".");
        }
        else
        {
            print_error("Объединение не выполнено: " + error);
        }
        pause_screen();
    }
}
