// Назначение: экран загрузки данных заказчика.
// Автор: студент, 30.11.2026.

#include "app.h"

#include <windows.h>
#include <conio.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>




#include <windows.h>
#include <conio.h>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace
{
std::wstring importer_path()
{
    wchar_t buffer[MAX_PATH] = {0};
    DWORD size = GetModuleFileNameW(NULL, buffer, MAX_PATH);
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

void show_report(const std::string& path)
{
    std::ifstream file(path.c_str());
    if (!file.good())
    {
        print_warn("Файл отчёта не найден: " + path);
        return;
    }
    std::cout << "\n";
    std::string line;
    int shown = 0;
    while (std::getline(file, line) && shown < 30)
    {
        std::cout << "  " << line << "\n";
        ++shown;
    }
    if (std::getline(file, line))
    {
        std::cout << "  ...\n";
    }
}

void cleanup_temp(const Config& config)
{
    std::error_code code;
    fs::path temp_dir = fs::u8path(config.path(config.temp_dir));
    if (!fs::exists(temp_dir, code))
    {
        return;
    }
    for (const auto& entry : fs::directory_iterator(temp_dir, code))
    {
        std::string name = entry.path().filename().u8string();
        if (name.rfind("garmoniya_import_", 0) == 0)
        {
            fs::remove_all(entry.path(), code);
        }
    }
}

std::vector<std::string> import_files(const Config& config)
{
    std::vector<std::string> files;
    std::error_code code;
    fs::path dir = fs::u8path(config.path(config.import_dir));
    if (!fs::exists(dir, code))
    {
        return files;
    }
    for (const auto& entry : fs::directory_iterator(dir, code))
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

std::string pick_type()
{
    std::cout << "\n  Тип данных:\n";
    std::cout << "  1 — позиции каталога\n";
    std::cout << "  2 — пользователи\n";
    std::cout << "  3 — пункты выдачи\n";
    std::cout << "  4 — журнал устройства\n";
    std::cout << "  5 — заказы\n";
    std::cout << "  0 — отмена\n";
    int choice = read_int("  Выбор: ", 0, 5);
    const char* types[] = {"", "items", "users", "pickup", "devices", "orders"};
    return choice == 0 ? std::string() : std::string(types[choice]);
}

bool run_importer(Db& db, const Config& config, const User& user, const std::string& type, const std::string& file)
{
    std::wstring exe = importer_path();
    if (GetFileAttributesW(exe.c_str()) == INVALID_FILE_ATTRIBUTES)
    {
        print_error("Утилита garmoniya_import.exe не найдена. Соберите её: build_import.bat");
        return false;
    }

    std::string stamp = timestamp_for_file();
    std::string report = config.export_dir + "\\import_" + type + "_" + stamp + ".txt";
    std::string rejects = config.export_dir + "\\rejected_" + type + "_" + stamp + ".csv";
    std::string progress = config.temp_dir + "\\import_progress_" + stamp + ".txt";
    std::string progress_full = config.path(progress);

    std::wstring command = L"\"" + exe + L"\" --type " + to_wide(type) + L" --file \"" + to_wide(file) +
                           L"\" --config \"" + to_wide(config.path("config.ini")) + L"\" --report \"" +
                           to_wide(config.path(report)) +
                           L"\" --rejects \"" + to_wide(config.path(rejects)) + L"\" --progress \"" +
                           to_wide(progress_full) + L"\"";

    STARTUPINFOW startup = {};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESHOWWINDOW;
    startup.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION process = {};

    FlushConsoleInputBuffer(GetStdHandle(STD_INPUT_HANDLE));
    std::vector<wchar_t> buffer(command.begin(), command.end());
    buffer.push_back(L'\0');
    if (!CreateProcessW(NULL, buffer.data(), NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &startup, &process))
    {
        print_error("Не удалось запустить импорт, код ошибки " + std::to_string(GetLastError()) + ".");
        return false;
    }

    std::cout << "\n  Загрузка выполняется. q — отменить, ожидание до " << config.import_timeout_sec << " с.\n";
    bool cancelled = false;
    bool timed_out = false;
    ULONGLONG started = GetTickCount64();
    for (;;)
    {
        DWORD wait = WaitForSingleObject(process.hProcess, 200);
        if (wait == WAIT_OBJECT_0)
        {
            break;
        }
        if (_kbhit())
        {
            int key = _getch();
            if (key == 'q' || key == 'Q' || key == 27)
            {
                cancelled = true;
                TerminateProcess(process.hProcess, 1);
                WaitForSingleObject(process.hProcess, 2000);
                break;
            }
        }
        if (GetTickCount64() - started > static_cast<ULONGLONG>(config.import_timeout_sec) * 1000)
        {
            timed_out = true;
            TerminateProcess(process.hProcess, 1);
            WaitForSingleObject(process.hProcess, 2000);
            break;
        }
        std::string line = last_line(progress_full);
        if (!line.empty())
        {
            std::cout << "\r  " << line << "                    " << std::flush;
        }
    }
    std::cout << "\r                                                      \r";

    DWORD exit_code = 1;
    GetExitCodeProcess(process.hProcess, &exit_code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);

    if (cancelled || timed_out)
    {
        std::string error;
        db.exec("UPDATE import_run SET status = N'отменён', finished_at = SYSDATETIME() "
                "WHERE status = N'выполняется'", error);
        cleanup_temp(config);
        DeleteFileW(to_wide(progress_full).c_str());
        if (timed_out)
        {
            print_warn("Импорт остановлен по таймауту " + std::to_string(config.import_timeout_sec) + " с.");
        }
        else
        {
            print_warn("Импорт отменён пользователем.");
        }
        journal_add(db, user.id, "Импорт", "Данные", type, file + " — отменён");
        log_write("Импорт " + type + " отменён: " + file);
        return false;
    }

    cleanup_temp(config);
    DeleteFileW(to_wide(progress_full).c_str());

    if (exit_code == 0 || exit_code == 2)
    {
        if (exit_code == 2)
        {
            print_warn("Загрузка завершена с отклонёнными записями.");
        }
        else
        {
            print_ok("Загрузка завершена успешно.");
        }
    }
    else
    {
        print_error("Загрузка завершилась с ошибкой (код " + std::to_string(exit_code) + ").");
    }
    show_report(config.path(report));
    std::cout << "\n  Отчёт: " << report << "\n";
    if (exit_code == 2)
    {
        std::cout << "  Отклонённые записи: " << rejects << "\n";
    }

    journal_add(db, user.id, "Импорт", "Данные", type, file + " — код " + std::to_string(exit_code));
    log_write("Импорт " + type + " из " + file + ": код " + std::to_string(exit_code));
    return exit_code == 0 || exit_code == 2;
}
} // namespace

void import_screen(Db& db, const User& user, const Config& config)
{
    for (;;)
    {
        clear_screen();
        print_app_header("Импорт данных", user.full_name);
        std::cout << "  Каталог импорта: " << config.import_dir << "\n";
        std::vector<std::string> files = import_files(config);
        if (files.empty())
        {
            print_warn("В каталоге импорта нет файлов xlsx.");
        }
        for (size_t index = 0; index < files.size(); ++index)
        {
            std::cout << "  " << (index + 1) << ". " << files[index] << "\n";
        }
        std::cout << "  " << (files.size() + 1) << " — ввести путь вручную\n";
        std::cout << "  0 — назад\n";

        int choice = read_int("  Файл: ", 0, static_cast<int>(files.size()) + 1);
        if (choice == 0)
        {
            return;
        }
        std::string file;
        if (choice == static_cast<int>(files.size()) + 1)
        {
            file = read_text("  Путь к xlsx: ");
            if (file.empty())
            {
                continue;
            }
        }
        else
        {
            file = files[static_cast<size_t>(choice - 1)];
        }

        std::string type = pick_type();
        if (type.empty())
        {
            continue;
        }
        run_importer(db, config, user, type, file);
        pause_screen();
    }
}
