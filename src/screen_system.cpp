// Назначение: экран «Система»: сведения о компьютере, процессы и звуковые сигналы (СМ-01, СМ-20).
// Автор: студент, 30.11.2026.

#include "screens.h"

#include "applog.h"
#include "dates.h"
#include "fs_helpers.h"
#include "journal.h"
#include "notify.h"
#include "platform.h"
#include "system_checks.h"
#include "text.h"
#include "ui.h"

#include <iostream>
#include <string>
#include <vector>

namespace
{
void system_info_screen(Db& db, const User& user, const Config& config)
{
    clear_screen();
    print_app_header("Сведения о компьютере", user.full_name);
    SystemStatus status;
    std::string error;
    if (!collect_system(db, config, status, error))
    {
        print_error("Не удалось опросить компьютер: " + error);
        pause_screen();
        return;
    }

    std::cout << "  Компьютер: " << status.info.computer << "\n";
    std::cout << "  Система:   " << status.info.os << "\n";
    std::cout << "  Процессор: " << status.info.cpu << " (" << status.info.cores << " ядер)\n\n";
    std::cout << "  Диски:\n";
    for (const auto& disk : status.disks)
    {
        std::cout << "    " << disk.name << " " << disk.fs << " — всего " << format_gb(disk.total_bytes)
                  << ", свободно " << format_gb(disk.free_bytes) << "\n";
    }
    std::cout << "\n  Принтеры:\n";
    if (status.printers.empty())
    {
        std::cout << "    не найдены\n";
    }
    for (const auto& printer : status.printers)
    {
        std::cout << "    " << printer.name << (printer.is_default ? " (по умолчанию)" : "") << "\n";
    }
    std::cout << "\n  Свободно на диске приложения: " << format_gb(status.app_free_bytes) << "\n";
    std::string reason;
    if (!space_allows(config, reason))
    {
        print_warn(reason);
    }
    journal_add(db, user.id, "Просмотр", "Система", status.info.computer, "Сведения о компьютере");
    pause_screen();
}

void processes_screen(Db& db, const User& user)
{
    for (;;)
    {
        clear_screen();
        print_app_header("Процессы", user.full_name);
        std::string filter = read_text("  Фильтр по имени [garmoniya]: ");
        if (filter == "0")
        {
            return;
        }
        if (filter.empty())
        {
            filter = "garmoniya";
        }
        std::string lower_filter = lower_ascii(filter);

        std::vector<ProcessEntry> processes = platform_process_list();
        std::cout << "\n  PID     Память      Процессор   Имя\n";
        int shown = 0;
        for (const auto& process : processes)
        {
            if (lower_filter != "*" && lower_ascii(process.name).find(lower_filter) == std::string::npos)
            {
                continue;
            }
            if (shown >= 60)
            {
                break;
            }
            std::cout << "  " << process.pid << "\t" << format_size(static_cast<long long>(process.memory_bytes))
                      << "\t" << (process.cpu_ms / 1000) << " с\t" << process.name << "\n";
            ++shown;
        }
        if (shown == 0)
        {
            print_warn("Процессы не найдены.");
        }

        std::cout << "\n  Введите PID для завершения (0 — назад): ";
        int pid = read_int("", 0, 2000000);
        if (pid <= 0)
        {
            return;
        }
        std::string name;
        unsigned long long memory_bytes = 0;
        unsigned long long cpu_ms = 0;
        bool alive = false;
        if (!platform_process_info(static_cast<unsigned long>(pid), name, memory_bytes, cpu_ms, alive) || !alive)
        {
            print_warn("Процесс с таким PID не найден.");
            pause_screen();
            continue;
        }
        if (!ask_yes_no("Завершить процесс " + name + " (PID " + std::to_string(pid) + ")?"))
        {
            continue;
        }
        if (platform_terminate(static_cast<unsigned long>(pid)))
        {
            print_ok("Процесс завершён.");
            journal_add(db, user.id, "Завершение", "Процесс", std::to_string(pid), name);
            log_write("Завершён процесс " + name + " (PID " + std::to_string(pid) + ")");
        }
        else
        {
            print_error("Не удалось завершить процесс (нет прав или он уже завершён).");
        }
        pause_screen();
    }
}

void sound_screen(Db& db, const User& user, Config& config)
{
    for (;;)
    {
        clear_screen();
        print_app_header("Аудиоустройство вывода", user.full_name);
        bool available = platform_audio_available();
        std::cout << "  Устройство вывода звука: " << (available ? "доступно" : "не найдено") << "\n";
        std::cout << "  Сигнал информации: " << config.tone_info_hz << " Гц\n";
        std::cout << "  Сигнал предупреждения: " << config.tone_warn_hz << " Гц\n";
        std::cout << "  Сигнал ошибки: " << config.tone_error_hz << " Гц\n";
        std::cout << "  Длительность: " << config.tone_duration_ms << " мс, громкость: " << config.tone_volume
                  << "%\n\n";
        std::cout << "  1 — проверить сигнал информации\n";
        std::cout << "  2 — проверить сигнал предупреждения\n";
        std::cout << "  3 — проверить сигнал ошибки\n";
        std::cout << "  4 — изменить громкость\n";
        std::cout << "  0 — назад\n";

        int choice = read_int("  Выбор: ", 0, 4);
        if (choice == 0)
        {
            return;
        }
        if (choice == 1 || choice == 2 || choice == 3)
        {
            Signal signal = choice == 1 ? Signal::Info : (choice == 2 ? Signal::Warning : Signal::Error);
            notify_event(db, config, user.id, signal, "Проверка сигнала", "Проверка сигнала " + signal_title(signal));
            pause_screen();
        }
        else if (choice == 4)
        {
            int volume = read_int("  Новая громкость 0..100: ", 0, 100);
            int old_volume = config.tone_volume;
            config.tone_volume = volume;
            notify_volume_change(db, config, user.id, old_volume, volume);
            config.save(config.path("config.ini"));
            print_ok("Громкость сохранена в config.ini.");
            pause_screen();
        }
    }
}
} // namespace

void system_screen(Db& db, const User& user, Config& config, BackupScheduler* scheduler)
{
    for (;;)
    {
        clear_screen();
        print_app_header("Система", user.full_name);
        std::cout << "  1 — сведения о компьютере\n";
        std::cout << "  2 — файлы рабочих каталогов\n";
        std::cout << "  3 — изображения: осиротевшие и потерянные\n";
        std::cout << "  4 — резервные копии\n";
        std::cout << "  5 — печать талона получения (и PDF)\n";
        std::cout << "  6 — процессы\n";
        std::cout << "  7 — звуковые сигналы\n";
        std::cout << "  0 — назад\n";

        int choice = read_int("  Выбор: ", 0, 7);
        switch (choice)
        {
        case 0:
            return;
        case 1:
            system_info_screen(db, user, config);
            break;
        case 2:
            files_screen(db, user, config);
            break;
        case 3:
            orphan_images_screen(db, user, config);
            break;
        case 4:
            backups_screen(db, user, config, scheduler);
            break;
        case 5:
            print_screen(db, user, config);
            break;
        case 6:
            processes_screen(db, user);
            break;
        case 7:
            sound_screen(db, user, config);
            break;
        default:
            break;
        }
    }
}
