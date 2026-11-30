// Назначение: экран журнала действий и отмены операций администратора.
// Автор: студент, 30.11.2026.

#include "screens.h"

#include "dates.h"
#include "journal.h"
#include "refs.h"
#include "text.h"
#include "ui.h"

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
