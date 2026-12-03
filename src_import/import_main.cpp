// Назначение: точка входа утилиты импорта и запись отчёта.
// Автор: студент, 30.11.2026.

#include "import.h"



#include <windows.h>
#include <shellapi.h>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace
{
struct Options
{
    std::string type;
    std::string file;
    std::string config_path = "config.ini";
    std::string report;
    std::string rejects;
    std::string progress;
};

std::vector<std::string> command_line_args()
{
    std::vector<std::string> args;
    int count = 0;
    LPWSTR* wide = CommandLineToArgvW(GetCommandLineW(), &count);
    if (wide == nullptr)
    {
        return args;
    }
    for (int index = 0; index < count; ++index)
    {
        args.push_back(to_utf8(wide[index]));
    }
    LocalFree(wide);
    return args;
}

void print_usage()
{
    std::cout << "Утилита загрузки данных Гармония.\n";
    std::cout << "Использование: garmoniya_import --type items|users|pickup|devices|orders --file <xlsx>\n";
    std::cout << "  [--config config.ini] [--report <txt>] [--rejects <csv>] [--progress <txt>]\n";
}

bool parse_options(const std::vector<std::string>& args, Options& options, std::string& error)
{
    for (size_t index = 1; index < args.size(); ++index)
    {
        const std::string& key = args[index];
        if (index + 1 >= args.size())
        {
            error = "Не указано значение параметра " + key;
            return false;
        }
        const std::string& value = args[++index];
        if (key == "--type")
        {
            options.type = value;
        }
        else if (key == "--file")
        {
            options.file = value;
        }
        else if (key == "--config")
        {
            options.config_path = value;
        }
        else if (key == "--report")
        {
            options.report = value;
        }
        else if (key == "--rejects")
        {
            options.rejects = value;
        }
        else if (key == "--progress")
        {
            options.progress = value;
        }
        else
        {
            error = "Неизвестный параметр " + key;
            return false;
        }
    }
    if (options.type.empty() || options.file.empty())
    {
        error = "Обязательны параметры --type и --file.";
        return false;
    }
    if (options.type != "items" && options.type != "users" && options.type != "pickup" &&
        options.type != "devices" && options.type != "orders")
    {
        error = "Неизвестный тип данных: " + options.type;
        return false;
    }
    return true;
}

void write_progress(const std::string& path, const std::string& text)
{
    if (path.empty())
    {
        return;
    }
    std::ofstream file(path.c_str(), std::ios::trunc);
    if (file.good())
    {
        file << text << "\n";
    }
}

std::string kind_title(const std::string& type)
{
    if (type == "items")
    {
        return "позиции каталога";
    }
    if (type == "users")
    {
        return "пользователи";
    }
    if (type == "pickup")
    {
        return "пункты выдачи";
    }
    if (type == "devices")
    {
        return "журнал устройства";
    }
    return "заказы";
}

bool make_directories(const std::string& path)
{
    std::error_code ec;
    fs::path parent = fs::u8path(path).parent_path();
    if (parent.empty())
    {
        return true;
    }
    fs::create_directories(parent, ec);
    return !ec;
}
} // namespace

int main()
{
    SetConsoleOutputCP(CP_UTF8);
    std::vector<std::string> args = command_line_args();
    Options options;
    std::string error;
    if (!parse_options(args, options, error))
    {
        print_usage();
        std::cout << "ОШИБКА: " << error << "\n";
        return 1;
    }

    Config config;
    config.load(options.config_path);
    std::string stamp = timestamp_for_file();
    if (options.report.empty())
    {
        options.report = config.path(config.export_dir) + "\\import_" + options.type + "_" + stamp + ".txt";
    }
    if (options.rejects.empty())
    {
        options.rejects = config.path(config.export_dir) + "\\rejected_" + options.type + "_" + stamp + ".csv";
    }
    make_directories(options.report);
    make_directories(options.rejects);

    std::cout << "Загрузка: " << kind_title(options.type) << " из " << options.file << "\n";
    write_progress(options.progress, "распаковка файла");

    XlsxSheet sheet;
    if (!read_xlsx(options.file, sheet, error))
    {
        std::cout << "ОШИБКА: " << error << "\n";
        write_progress(options.progress, "ошибка");
        return 1;
    }

    Db db;
    if (!db.connect(config.connection_string(config.database), error))
    {
        std::cout << "ОШИБКА: нет подключения к БД: " << error << "\n";
        write_progress(options.progress, "ошибка");
        return 1;
    }

    Params run_params;
    run_params.push_back(fs::u8path(options.file).filename().u8string());
    run_params.push_back(options.type);
    Rows run_rows;
    if (!db.query_params("INSERT INTO import_run (file_name, kind, started_at, status) OUTPUT INSERTED.id_import_run "
                         "VALUES (?, ?, SYSDATETIME(), N'выполняется')",
                         run_params, run_rows, error))
    {
        std::cout << "ОШИБКА: не удалось создать запись о загрузке: " << error << "\n";
        return 1;
    }
    std::string run_id = run_rows.empty() ? std::string("0") : run_rows[0][0];

    ImportContext context(db, config);
    context.file_name = fs::u8path(options.file).filename().u8string();
    context.progress = [&options](int done, int total) {
        write_progress(options.progress, "строк " + std::to_string(done) + " из " + std::to_string(total));
    };

    bool ok = false;
    if (options.type == "items")
    {
        ok = import_items(context, sheet, error);
    }
    else if (options.type == "users")
    {
        ok = import_users(context, sheet, error);
    }
    else if (options.type == "pickup")
    {
        ok = import_pickup_points(context, sheet, error);
    }
    else if (options.type == "devices")
    {
        ok = import_devices(context, sheet, error);
    }
    else
    {
        ok = import_orders(context, sheet, error);
    }

    if (!ok)
    {
        context.notes.push_back("Загрузка прервана: " + error);
    }
    write_progress(options.progress, "формирование отчёта");
    std::string finished = stamp;
    if (!write_import_report(context, kind_title(options.type), stamp, finished, options.report, options.rejects))
    {
        std::cout << "ПРЕДУПРЕЖДЕНИЕ: не удалось записать файл отчёта.\n";
    }

    Params update;
    update.push_back(std::to_string(context.stats.total));
    update.push_back(std::to_string(context.stats.accepted));
    update.push_back(std::to_string(context.stats.fixed));
    update.push_back(std::to_string(context.stats.rejected));
    update.push_back(ok ? (context.stats.rejected > 0 ? "с отклонениями" : "успешно") : "ошибка");
    update.push_back(options.report);
    update.push_back(run_id);
    db.exec_params("UPDATE import_run SET finished_at = SYSDATETIME(), total_rows = ?, accepted = ?, fixed_rows = ?, "
                   "rejected = ?, status = ?, report_path = ? WHERE id_import_run = ?",
                   update, error);

    std::cout << "Всего: " << context.stats.total << ", принято: " << context.stats.accepted
              << ", исправлено: " << context.stats.fixed << ", отклонено: " << context.stats.rejected << "\n";
    std::cout << "Отчёт: " << options.report << "\n";
    std::cout << "Отклонённые: " << options.rejects << "\n";
    if (!ok)
    {
        std::cout << "ОШИБКА: " << error << "\n";
        write_progress(options.progress, "ошибка");
        return 1;
    }
    write_progress(options.progress, "готово");
    return context.stats.rejected > 0 ? 2 : 0;
}




#include <fstream>

namespace
{
std::string csv_escape(const std::string& text)
{
    bool need_quotes = text.find(';') != std::string::npos || text.find('"') != std::string::npos ||
                       text.find('\n') != std::string::npos || text.find('\r') != std::string::npos;
    if (!need_quotes)
    {
        return text;
    }
    std::string result = "\"";
    for (char ch : text)
    {
        if (ch == '"')
        {
            result += "\"\"";
        }
        else if (ch != '\r')
        {
            result += ch;
        }
    }
    result += "\"";
    return result;
}
} // namespace

void ImportContext::accept(bool changed)
{
    stats.accepted += 1;
    if (changed)
    {
        stats.fixed += 1;
    }
}

void ImportContext::reject(int row, const std::string& column, const std::string& reason, const std::string& raw)
{
    RejectRow item;
    item.file = file_name;
    item.row = row;
    item.column = column;
    item.reason = reason;
    item.raw = raw;
    rejects.push_back(item);
    stats.rejected += 1;
}

void ImportContext::fix(int row, const std::string& column, const std::string& note)
{
    FixNote item;
    item.row = row;
    item.column = column;
    item.note = note;
    fixes.push_back(item);
}

std::string cell(const std::vector<std::string>& row, size_t index)
{
    return index < row.size() ? row[index] : std::string();
}

std::string join_row(const std::vector<std::string>& row)
{
    std::string result;
    for (size_t i = 0; i < row.size(); ++i)
    {
        std::string value = trim(row[i]);
        if (value.empty())
        {
            continue;
        }
        if (!result.empty())
        {
            result += " | ";
        }
        result += value;
    }
    return result;
}

std::string column_letter(size_t index)
{
    std::string letters;
    size_t value = index + 1;
    while (value > 0)
    {
        size_t rem = (value - 1) % 26;
        letters = static_cast<char>('A' + rem) + letters;
        value = (value - 1) / 26;
    }
    return letters;
}

bool write_import_report(const ImportContext& context, const std::string& kind, const std::string& started_at,
                         const std::string& finished_at, const std::string& report_path,
                         const std::string& rejects_path)
{
    std::ofstream report(report_path.c_str(), std::ios::binary);
    if (!report.good())
    {
        return false;
    }
    report << "\xEF\xBB\xBF";
    report << "ОТЧЁТ О ЗАГРУЗКЕ ДАННЫХ\n";
    report << "Файл: " << context.file_name << "\n";
    report << "Тип данных: " << kind << "\n";
    report << "Начало: " << started_at << "\n";
    report << "Окончание: " << finished_at << "\n\n";
    report << "Всего записей: " << context.stats.total << "\n";
    report << "Принято без изменений: " << (context.stats.accepted - context.stats.fixed) << "\n";
    report << "Принято после исправления: " << context.stats.fixed << "\n";
    report << "Отклонено: " << context.stats.rejected << "\n\n";

    report << "ИСПРАВЛЕНИЯ (" << context.fixes.size() << "):\n";
    for (const auto& note : context.fixes)
    {
        report << "  строка " << note.row << ", столбец " << note.column << ": " << note.note << "\n";
    }
    report << "\n";

    report << "ПРИЧИНЫ ОТКЛОНЕНИЯ (" << context.rejects.size() << "):\n";
    for (const auto& item : context.rejects)
    {
        report << "  строка " << item.row << ", столбец " << item.column << ": " << item.reason;
        if (!item.raw.empty())
        {
            report << " [данные: " << item.raw << "]";
        }
        report << "\n";
    }
    report << "\n";

    report << "ПРИМЕЧАНИЯ:\n";
    for (const auto& note : context.notes)
    {
        report << "  " << note << "\n";
    }
    report.close();
    if (!report.good())
    {
        return false;
    }

    std::ofstream rejected(rejects_path.c_str(), std::ios::binary);
    if (!rejected.good())
    {
        return false;
    }
    rejected << "\xEF\xBB\xBF";
    rejected << "Файл;Строка;Столбец;Причина;Исходные данные\n";
    for (const auto& item : context.rejects)
    {
        rejected << csv_escape(item.file) << ";" << item.row << ";" << csv_escape(item.column) << ";"
                 << csv_escape(item.reason) << ";" << csv_escape(item.raw) << "\n";
    }
    rejected.close();
    return rejected.good();
}

bool ensure_lookup_id(Db& db, const std::string& table, const std::string& id_column, const std::string& name_column,
                      const std::string& name, int& id, std::string& error)
{
    Params params;
    params.push_back(name);
    Rows rows;
    std::string select = "SELECT " + id_column + " FROM " + table + " WHERE " + name_column + " = ?";
    if (!db.query_params(select, params, rows, error))
    {
        return false;
    }
    if (!rows.empty())
    {
        id = std::atoi(rows[0][0].c_str());
        return true;
    }
    std::string insert = "INSERT INTO " + table + " (" + name_column + ") OUTPUT INSERTED." + id_column + " VALUES (?)";
    if (!db.query_params(insert, params, rows, error))
    {
        return false;
    }
    if (rows.empty())
    {
        error = "СУБД не вернула идентификатор новой записи справочника " + table + ".";
        return false;
    }
    id = std::atoi(rows[0][0].c_str());
    return true;
}
