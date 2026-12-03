// Назначение: экраны системного модуля, файлов и печати.
// Автор: студент, 30.11.2026.

#include "app.h"

#include <windows.h>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>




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




#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

void files_screen(Db& db, const User& user, const Config& config)
{
    for (;;)
    {
        clear_screen();
        print_app_header("Файлы рабочих каталогов", user.full_name);
        std::string mask = read_text("  Маска имени (* — все, 0 — назад): ");
        if (mask.empty() || mask == "0")
        {
            return;
        }

        long long total_size = 0;
        int total_files = 0;
        std::cout << "\n";
        for (const auto& dir_name : working_dirs(config))
        {
            std::string root = config.path(dir_name);
            if (!platform_path_exists(root))
            {
                std::cout << "  " << dir_name << ": каталог ещё не создан\n";
                continue;
            }
            std::vector<FileEntry> entries = platform_scan(root);
            long long dir_size = 0;
            int dir_files = 0;
            for (const auto& entry : entries)
            {
                if (!entry.is_dir)
                {
                    dir_size += entry.size;
                    ++dir_files;
                }
            }
            total_size += dir_size;
            total_files += dir_files;
            std::cout << "  " << dir_name << ": файлов " << dir_files << ", размер " << format_size(dir_size)
                      << "\n";
        }
        std::cout << "  Итого: файлов " << total_files << ", размер " << format_size(total_size) << "\n\n";

        int shown = 0;
        for (const auto& dir_name : working_dirs(config))
        {
            std::string root = config.path(dir_name);
            if (!platform_path_exists(root))
            {
                continue;
            }
            for (const auto& entry : platform_scan(root))
            {
                if (entry.is_dir || !wildcard_match(entry.name, mask))
                {
                    continue;
                }
                if (shown >= 200)
                {
                    break;
                }
                std::cout << "  " << entry.modified << "  " << std::string(attributes_text(entry.attributes))
                          << "  " << format_size(entry.size) << "\t"
                          << relative_to_base(config.base_dir, entry.full_path) << "\n";
                ++shown;
            }
        }
        if (shown == 0)
        {
            print_warn("Файлы по маске не найдены.");
        }
        else if (shown >= 200)
        {
            std::cout << "  ... показаны первые 200 файлов\n";
        }
        if (mask == "*" || mask.empty())
        {
            journal_add(db, user.id, "Просмотр", "Файлы", "рабочие каталоги", "Обход файлов");
        }
        pause_screen();
    }
}

void orphan_images_screen(Db& db, const User& user, const Config& config)
{
    clear_screen();
    print_app_header("Изображения: осиротевшие и потерянные", user.full_name);

    std::string error;
    Rows rows;
    if (!db.query("SELECT id_item, article, image_path FROM item WHERE image_path IS NOT NULL AND image_path <> ''",
                  rows, error))
    {
        print_error(error);
        pause_screen();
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
    std::string images_dir = config.path(config.image_dir);
    if (platform_path_exists(images_dir))
    {
        for (const auto& entry : platform_scan(images_dir))
        {
            if (entry.is_dir)
            {
                continue;
            }
            fs::path parent = fs::u8path(entry.full_path).parent_path();
            if (parent != fs::u8path(images_dir))
            {
                continue;
            }
            // Заглушка picture.png не является изображением позиции.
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
        if (!platform_path_exists(image_full_path(config, paths[index])))
        {
            lost.push_back(index);
        }
    }

    std::cout << "  Осиротевшие файлы (есть в каталоге, нет в БД): " << orphans.size() << "\n";
    for (const auto& file : orphans)
    {
        std::cout << "    " << file << "\n";
    }
    std::cout << "\n  Потерянные ссылки (есть в БД, файла нет): " << lost.size() << "\n";
    for (size_t index : lost)
    {
        std::cout << "    " << articles[index] << " -> " << paths[index] << "\n";
    }

    if (!orphans.empty() && ask_yes_no("Удалить осиротевшие файлы?"))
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
        print_ok("Удалено файлов: " + std::to_string(removed));
        journal_add(db, user.id, "Очистка", "Изображения", "осиротевшие файлы", "Удалено: " +
                    std::to_string(removed));
        log_write("Удалены осиротевшие изображения: " + std::to_string(removed));
    }

    if (!lost.empty() && ask_yes_no("Очистить потерянные ссылки в БД?"))
    {
        int cleared = 0;
        for (size_t index : lost)
        {
            Params params{std::to_string(ids[index])};
            std::string update_error;
            if (db.exec_params("UPDATE item SET image_path = NULL, row_version = row_version + 1 "
                               "WHERE id_item = ?", params, update_error))
            {
                ++cleared;
            }
        }
        print_ok("Очищено ссылок: " + std::to_string(cleared));
        journal_add(db, user.id, "Очистка", "Изображения", "потерянные ссылки", "Очищено: " +
                    std::to_string(cleared));
        log_write("Очищены потерянные ссылки на изображения: " + std::to_string(cleared));
    }
    pause_screen();
}




#include <iostream>
#include <string>
#include <vector>

namespace
{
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
        lines.push_back("     " + std::to_string(line.quantity) + " x " + format_money(line.unit_price_cents) +
                        " - " + format_percent(line.discount_hundredths) + " = " + format_money(line_total));
    }
    lines.push_back("");
    lines.push_back("Итог: " + format_money(order_total(order.lines)));
    lines.push_back("Код получения: " + order.pickup_code);
    lines.push_back("");
    lines.push_back("Спасибо за покупку!");
    return lines;
}
} // namespace

void print_screen(Db& db, const User& user, const Config& config)
{
    clear_screen();
    print_app_header("Печать талона получения", user.full_name);
    std::string number = read_text("  Номер заказа (0 — назад): ");
    if (number.empty() || number == "0")
    {
        return;
    }
    Order order;
    std::string error;
    if (!order_load_by_number(db, number, order, error))
    {
        print_error(error);
        pause_screen();
        return;
    }
    std::vector<std::string> lines = receipt_lines(order);
    std::cout << "\n  Предпросмотр:\n";
    for (const auto& line : lines)
    {
        std::cout << "    " << line << "\n";
    }

    std::vector<PrinterEntry> printers = platform_printers();
    std::cout << "\n  Принтеры:\n";
    for (size_t index = 0; index < printers.size(); ++index)
    {
        std::cout << "    " << (index + 1) << ". " << printers[index].name
                  << (printers[index].is_default ? " (по умолчанию)" : "") << "\n";
    }
    std::cout << "    " << (printers.size() + 1) << ". Сохранить в PDF (каталог экспорта)\n";

    int choice = read_int("  Выбор (0 — отмена): ", 0, static_cast<int>(printers.size()) + 1);
    if (choice == 0)
    {
        return;
    }
    std::string reason;
    if (!space_allows(config, reason))
    {
        print_warn(reason);
        pause_screen();
        return;
    }

    std::string document = "Талон заказа " + order.number;
    if (choice == static_cast<int>(printers.size()) + 1)
    {
        std::string path = config.export_dir + "\\receipt_" + order.number + "_" + timestamp_for_file() + ".pdf";
        std::cout << "  Печать в PDF...\n";
        if (platform_print_pdf(document, config.path(path), lines, error))
        {
            print_ok("PDF сохранён: " + path);
            journal_add(db, user.id, "Печать", "Заказ", order.number, "PDF: " + path);
            log_write("Талон заказа " + order.number + " сохранён в PDF: " + path);
        }
        else
        {
            print_error("Не удалось напечатать PDF: " + error);
        }
    }
    else
    {
        const std::string& printer = printers[static_cast<size_t>(choice - 1)].name;
        std::cout << "  Печать на '" << printer << "'...\n";
        if (platform_print(printer, document, lines, error))
        {
            print_ok("Документ отправлен на печать.");
            journal_add(db, user.id, "Печать", "Заказ", order.number, "Принтер: " + printer);
            log_write("Талон заказа " + order.number + " отправлен на принтер " + printer);
        }
        else
        {
            print_error("Ошибка печати: " + error);
        }
    }
    pause_screen();
}
