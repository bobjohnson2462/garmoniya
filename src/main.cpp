// Назначение: точка входа, подключение к БД, главное меню по ролям.
// Автор: студент, 30.11.2026.

#include "applog.h"
#include "backup_scheduler.h"
#include "config.h"
#include "db.h"
#include "db_init.h"
#include "history.h"
#include "journal.h"
#include "platform.h"
#include "screens.h"
#include "system_checks.h"
#include "text.h"
#include "ui.h"

#include <windows.h>

#include <iostream>
#include <optional>

namespace
{
std::string role_title(const std::string& role)
{
    if (role == "admin")
    {
        return "Администратор";
    }
    if (role == "manager")
    {
        return "Менеджер";
    }
    if (role == "client")
    {
        return "Авторизированный клиент";
    }
    return "Гость";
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

    clear_screen();
    if (!error.empty())
    {
        print_warn("Подключиться к базе данных не удалось:");
        std::cout << "  " << error << "\n\n";
    }
    else
    {
        print_warn("Структура базы данных неполная или отсутствует.");
    }
    if (!ask_yes_no("Создать базу данных, структуру и демонстрационные данные?"))
    {
        return false;
    }

    std::string message;
    if (!init_database(config, message))
    {
        print_error(message);
        pause_screen();
        return false;
    }
    std::cout << "\n" << message << "\n";
    if (!db.connect(config.connection_string(config.database), error))
    {
        print_error("Повторное подключение не удалось: " + error);
        pause_screen();
        return false;
    }
    pause_screen();
    return true;
}

void print_main_menu(const User& user)
{
    if (user.role == "admin")
    {
        std::cout << "  1 — каталог\n";
        std::cout << "  2 — позиции (добавить, изменить, удалить)\n";
        std::cout << "  3 — заказы\n";
        std::cout << "  4 — журнал и отмена операций\n";
        std::cout << "  5 — отчёты и выгрузки\n";
        std::cout << "  6 — импорт данных\n";
        std::cout << "  7 — дубли клиентов\n";
        std::cout << "  8 — система (файлы, копии, печать, процессы, звук)\n";
        std::cout << "  0 — выйти в окно входа\n";
    }
    else if (user.role == "manager")
    {
        std::cout << "  1 — каталог\n";
        std::cout << "  2 — заказы\n";
        std::cout << "  3 — отчёты и выгрузки\n";
        std::cout << "  0 — выйти в окно входа\n";
    }
    else
    {
        std::cout << "  1 — каталог\n";
        std::cout << "  0 — выйти в окно входа\n";
    }
}

bool main_menu(Db& db, Config& config, const User& user, History& history, BackupScheduler* scheduler)
{
    for (;;)
    {
        clear_screen();
        print_app_header("Главное меню", user.full_name);
        std::cout << "  Роль: " << role_title(user.role) << "\n\n";
        print_main_menu(user);

        int choice = read_int("  Выбор: ", 0, 8);
        if (choice <= 0)
        {
            return true;
        }
        if (choice == 1)
        {
            catalog_screen(db, user);
            continue;
        }
        if (user.role == "admin")
        {
            if (choice == 2)
            {
                items_screen(db, user, history, config);
            }
            else if (choice == 3)
            {
                orders_screen(db, user, history);
            }
            else if (choice == 4)
            {
                journal_screen(db, user, history);
            }
            else if (choice == 5)
            {
                reports_screen(db, user, config);
            }
            else if (choice == 6)
            {
                import_screen(db, user, config);
            }
            else if (choice == 7)
            {
                duplicates_screen(db, user);
            }
            else if (choice == 8)
            {
                system_screen(db, user, config, scheduler);
            }
            else
            {
                print_warn("Неизвестный пункт меню.");
                pause_screen();
            }
            continue;
        }
        if (user.role == "manager")
        {
            if (choice == 2)
            {
                orders_screen(db, user, history);
            }
            else if (choice == 3)
            {
                reports_screen(db, user, config);
            }
            else
            {
                print_warn("Неизвестный пункт меню.");
                pause_screen();
            }
            continue;
        }
        print_warn("Для этой роли доступен только каталог.");
        pause_screen();
    }
}
} // namespace

int main()
{
    console_setup();
    const std::string title = "Гармония — ИС магазина музыкальных инструментов";
    SetConsoleTitleW(to_wide(title).c_str());

    if (platform_single_instance())
    {
        clear_screen();
        print_warn("Приложение «Гармония» уже запущено. Переключение на работающее окно.");
        platform_bring_to_front(title);
        pause_screen();
        return 1;
    }

    Config config;
    config.load("config.ini");
    log_init(config);
    log_write("Запуск приложения");

    std::string error;
    if (!ensure_working_dirs(config, error))
    {
        print_warn("Рабочие каталоги созданы не полностью: " + error);
    }

    if (!ensure_database(config))
    {
        log_write("Не удалось подготовить базу данных");
        return 1;
    }

    Db db;
    if (!db.connect(config.connection_string(config.database), error))
    {
        clear_screen();
        print_error("Не удалось подключиться к базе данных: " + error);
        log_write("Ошибка подключения: " + error);
        pause_screen();
        return 1;
    }

    SystemStatus status;
    if (collect_system(db, config, status, error))
    {
        log_write("Опрос компьютера выполнен: " + status.info.computer);
        std::string reason;
        if (!space_allows(config, reason))
        {
            print_warn(reason);
            pause_screen();
        }
    }
    else
    {
        log_write("Опрос компьютера не удался: " + error);
    }

    BackupScheduler scheduler(config);
    scheduler.start();

    for (;;)
    {
        std::optional<User> user = login_screen(db);
        if (!user.has_value())
        {
            break;
        }
        History history(config.undo_depth);
        bool exit_to_login = main_menu(db, config, *user, history, &scheduler);
        if (user->id > 0)
        {
            journal_add(db, user->id, "Выход", "Пользователь", user->login, std::string());
        }
        if (!exit_to_login)
        {
            break;
        }
    }

    scheduler.stop();
    log_write("Завершение приложения");
    db.disconnect();
    clear_screen();
    std::cout << "  Работа завершена.\n";
    return 0;
}
