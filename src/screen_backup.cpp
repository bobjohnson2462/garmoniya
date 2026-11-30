// Назначение: экран резервных копий и фонового расписания (СМ-15, СМ-21).
// Автор: студент, 30.11.2026.

#include "screens.h"

#include "applog.h"
#include "backup.h"
#include "backup_scheduler.h"
#include "fs_helpers.h"
#include "journal.h"
#include "platform.h"
#include "system_checks.h"
#include "text.h"
#include "ui.h"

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
