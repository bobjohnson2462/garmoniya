// Назначение: экраны файлов рабочих каталогов и контроля изображений (СМ-13, СМ-14).
// Автор: студент, 30.11.2026.

#include "screens.h"

#include "applog.h"
#include "fs_helpers.h"
#include "image_tools.h"
#include "journal.h"
#include "platform.h"
#include "text.h"
#include "ui.h"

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
