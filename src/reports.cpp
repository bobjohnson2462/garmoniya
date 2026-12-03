// Назначение: отчёты, выгрузка и резервное копирование.
// Автор: студент, 30.11.2026.

#include "app.h"

#include <windows.h>
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <vector>




#include <filesystem>
#include <fstream>

namespace
{
const unsigned long long kMinFreeBytes = 5ULL * 1024 * 1024 * 1024;

std::string csv_escape(const std::string& text)
{
    std::string result = "\"";
    for (char ch : text)
    {
        if (ch == '"')
        {
            result += '"';
        }
        result += ch;
    }
    result += "\"";
    return result;
}

std::string xml_escape(const std::string& text)
{
    std::string result;
    for (char ch : text)
    {
        switch (ch)
        {
        case '&':
            result += "&amp;";
            break;
        case '<':
            result += "&lt;";
            break;
        case '>':
            result += "&gt;";
            break;
        case '"':
            result += "&quot;";
            break;
        case '\'':
            result += "&apos;";
            break;
        default:
            result += ch;
            break;
        }
    }
    return result;
}

bool write_csv(const std::string& path, const ReportData& report, std::string& error)
{
    std::ofstream file(path.c_str(), std::ios::binary);
    if (!file.good())
    {
        error = "Не удалось создать файл " + path;
        return false;
    }
    file << "\xEF\xBB\xBF";
    for (size_t index = 0; index < report.headers.size(); ++index)
    {
        if (index > 0)
        {
            file << ';';
        }
        file << csv_escape(report.headers[index]);
    }
    file << "\r\n";
    for (const auto& row : report.rows)
    {
        for (size_t index = 0; index < row.size(); ++index)
        {
            if (index > 0)
            {
                file << ';';
            }
            file << csv_escape(row[index]);
        }
        file << "\r\n";
    }
    return file.good();
}

bool write_xml(const std::string& path, const ReportData& report, std::string& error)
{
    std::ofstream file(path.c_str(), std::ios::binary);
    if (!file.good())
    {
        error = "Не удалось создать файл " + path;
        return false;
    }
    file << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
    file << "<report name=\"" << xml_escape(report.name) << "\" generated=\"" << timestamp_for_file() << "\">\n";
    for (const auto& row : report.rows)
    {
        file << "  <row>\n";
        for (size_t index = 0; index < row.size(); ++index)
        {
            std::string header = index < report.headers.size() ? report.headers[index] : "field";
            file << "    <cell name=\"" << xml_escape(header) << "\">" << xml_escape(row[index]) << "</cell>\n";
        }
        file << "  </row>\n";
    }
    file << "</report>\n";
    return file.good();
}
} // namespace

bool build_stock_report(Db& db, ReportData& report, std::string& error)
{
    report.name = "Остатки и позиции";
    report.headers = {"Артикул", "Категория", "Наименование", "Поставщик", "Ед.", "Цена", "Остаток", "Скидка, %"};
    const char* sql = "SELECT i.article, c.name, i.name, s.name, u.name, i.price, i.stock_qty, "
                      "CONVERT(varchar(20), CAST(i.discount_percent AS float)) "
                      "FROM item i JOIN category c ON c.id_category = i.id_category "
                      "JOIN supplier s ON s.id_supplier = i.id_supplier "
                      "JOIN unit u ON u.id_unit = i.id_unit ORDER BY i.article";
    return db.query(sql, report.rows, error);
}

bool build_orders_report(Db& db, const std::string& date_from, const std::string& date_to, ReportData& report,
                         std::string& error)
{
    report.name = "Заказы за период";
    report.headers = {"Номер", "Дата заказа", "Статус", "Клиент", "Пункт выдачи", "Сумма", "Дата доставки"};
    std::string sql = "SELECT o.order_number, CONVERT(NVARCHAR(10), o.order_date, 104), s.name, cu.full_name, "
                      "       p.address, o.total_amount, "
                      "       ISNULL(CONVERT(NVARCHAR(10), o.delivery_date, 104), N'') "
                      "FROM shop_order o JOIN order_status s ON s.id_order_status = o.id_order_status "
                      "JOIN pickup_point p ON p.id_pickup_point = o.id_pickup_point "
                      "JOIN app_user cu ON cu.id_user = o.id_customer WHERE 1 = 1";
    Params params;
    if (!date_from.empty())
    {
        sql += " AND o.order_date >= ?";
        params.push_back(date_from);
    }
    if (!date_to.empty())
    {
        sql += " AND o.order_date <= ?";
        params.push_back(date_to);
    }
    sql += " ORDER BY o.order_date, o.order_number";
    return db.query_params(sql, params, report.rows, error);
}

bool build_users_report(Db& db, ReportData& report, std::string& error)
{
    report.name = "Пользователи";
    report.headers = {"Логин", "Роль", "ФИО", "Телефон", "Email", "Дата рождения"};
    const char* sql = "SELECT u.login, r.name, u.full_name, ISNULL(u.phone, N''), ISNULL(u.email, N''), "
                      "ISNULL(CONVERT(NVARCHAR(10), u.birth_date, 104), N'') "
                      "FROM app_user u JOIN role r ON r.id_role = u.id_role ORDER BY u.login";
    return db.query(sql, report.rows, error);
}

bool build_pickup_report(Db& db, ReportData& report, std::string& error)
{
    report.name = "Пункты выдачи";
    report.headers = {"Адрес", "Режим работы", "Телефон", "Заказов"};
    const char* sql = "SELECT p.address, p.work_hours, p.phone, COUNT(o.id_order) "
                      "FROM pickup_point p LEFT JOIN shop_order o ON o.id_pickup_point = p.id_pickup_point "
                      "GROUP BY p.address, p.work_hours, p.phone ORDER BY p.address";
    return db.query(sql, report.rows, error);
}

bool export_report(const Config& config, const ReportData& report, const std::string& file_base, std::string& csv_path,
                   std::string& xml_path, std::string& error)
{
    std::filesystem::path directory(config.path(config.export_dir));
    std::error_code code;
    std::filesystem::create_directories(directory, code);
    if (code)
    {
        error = "Не удалось создать каталог экспорта: " + code.message();
        return false;
    }
    std::filesystem::space_info space = std::filesystem::space(directory, code);
    if (!code && space.available < kMinFreeBytes)
    {
        error = "На диске меньше 5 ГБ свободного места — экспорт заблокирован.";
        return false;
    }

    std::string stamp = timestamp_for_file();
    csv_path = (directory / (file_base + "_" + stamp + ".csv")).string();
    xml_path = (directory / (file_base + "_" + stamp + ".xml")).string();
    if (!write_csv(csv_path, report, error))
    {
        return false;
    }
    if (!write_xml(xml_path, report, error))
    {
        return false;
    }
    return true;
}




#include <windows.h>

#include <algorithm>
#include <mutex>
#include <vector>

namespace
{
std::mutex g_backup_mutex;

std::string escape_sql(const std::string& text)
{
    std::string result;
    for (char ch : text)
    {
        result += ch;
        if (ch == '\'')
        {
            result += '\'';
        }
    }
    return result;
}

void clear_readonly_recursive(const std::string& root)
{
    for (const auto& entry : platform_scan(root))
    {
        platform_set_readonly(entry.full_path, false);
    }
}

bool run_icacls(const std::string& directory, const std::string& account)
{
    std::wstring command = L"icacls \"" + to_wide(directory) + L"\" /grant \"" + to_wide(account) +
                           L":(OI)(CI)F\"";
    std::vector<wchar_t> buffer(command.begin(), command.end());
    buffer.push_back(L'\0');

    STARTUPINFOW startup = {};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESHOWWINDOW;
    startup.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION process = {};
    if (!CreateProcessW(NULL, buffer.data(), NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &startup,
                        &process))
    {
        return false;
    }
    WaitForSingleObject(process.hProcess, 10000);
    DWORD code = 1;
    GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return code == 0;
}

// Служба SQL Server работает под отдельной учётной записью и должна иметь право
// записи в каталог резервных копий (иначе BACKUP DATABASE завершается с ошибкой 5).
void grant_service_rights(Db& db, const std::string& directory)
{
    std::vector<std::string> accounts;
    Rows rows;
    std::string query_error;
    if (db.query("SELECT service_account FROM sys.dm_server_services WHERE servicename LIKE N'SQL Server (%'",
                 rows, query_error))
    {
        for (const auto& row : rows)
        {
            accounts.push_back(row[0]);
        }
    }
    if (accounts.empty())
    {
        accounts.push_back("NT SERVICE\\MSSQLSERVER");
        accounts.push_back("NT SERVICE\\MSSQL$SQLEXPRESS");
    }
    for (const auto& account : accounts)
    {
        if (run_icacls(directory, account))
        {
            log_write("Выданы права на резервное копирование учётной записи " + account);
        }
    }
}
} // namespace

bool create_backup(Db& db, const Config& config, BackupInfo& info, std::string& error)
{
    std::lock_guard<std::mutex> lock(g_backup_mutex);
    std::string reason;
    if (!space_allows(config, reason))
    {
        error = reason;
        return false;
    }
    info = BackupInfo();
    info.name = "backup_" + timestamp_for_file();
    std::string root = config.path(config.backup_dir);
    if (!platform_make_dir(root))
    {
        error = "Не удалось создать каталог резервных копий.";
        return false;
    }
    info.path = root + "\\" + info.name;
    if (!platform_make_dir(info.path))
    {
        error = "Не удалось создать каталог копии " + info.name;
        return false;
    }

    std::string database_file = info.path + "\\database.bak";
    std::string sql = "BACKUP DATABASE [" + config.database + "] TO DISK = N'" + escape_sql(database_file) +
                      "' WITH INIT, FORMAT, NAME = N'Резервная копия Гармония'";
    if (!db.exec(sql, error))
    {
        // Первый запуск на новом рабочем месте: у службы SQL Server может не быть прав
        // на каталог приложения. Пробуем выдать права и повторить один раз.
        grant_service_rights(db, info.path);
        std::string retry_error;
        if (!db.exec(sql, retry_error))
        {
            error = "Резервная копия БД не создана: " + retry_error +
                    ". Выдайте службе SQL Server права на каталог " + info.path +
                    " (см. sql\\grant_backup_rights.bat).";
            platform_delete_tree(info.path);
            return false;
        }
    }
    info.db_ok = true;
    platform_set_readonly(database_file, true);
    info.size_bytes += platform_file_size(database_file);

    std::string images_source = config.path(config.image_dir);
    std::string images_target = info.path + "\\images";
    platform_make_dir(images_target);
    info.images_ok = true;
    for (const auto& entry : platform_scan(images_source))
    {
        if (entry.is_dir)
        {
            continue;
        }
        std::string target = images_target + "\\" + entry.name;
        if (!platform_copy_file(entry.full_path, target))
        {
            info.images_ok = false;
            log_write("Не удалось скопировать изображение " + entry.name);
            continue;
        }
        platform_set_readonly(target, true);
        info.size_bytes += platform_file_size(target);
    }

    std::string cleanup_error;
    cleanup_backups(config, config.backup_keep, cleanup_error);
    log_write("Создана резервная копия " + info.name + " (" + format_gb(info.size_bytes) + ")");
    return true;
}

std::vector<BackupInfo> list_backups(const Config& config)
{
    std::vector<BackupInfo> backups;
    std::string root = config.path(config.backup_dir);
    for (const auto& entry : platform_scan(root))
    {
        if (!entry.is_dir)
        {
            continue;
        }
        if (entry.name.rfind("backup_", 0) != 0)
        {
            continue;
        }
        BackupInfo info;
        info.name = entry.name;
        info.path = entry.full_path;
        for (const auto& file : platform_scan(entry.full_path))
        {
            if (!file.is_dir)
            {
                info.size_bytes += file.size;
                if (file.name == "database.bak")
                {
                    info.db_ok = true;
                }
            }
        }
        backups.push_back(info);
    }
    std::sort(backups.begin(), backups.end(),
              [](const BackupInfo& left, const BackupInfo& right) { return left.name > right.name; });
    return backups;
}

bool cleanup_backups(const Config& config, int keep, std::string& error)
{
    if (keep < 1)
    {
        keep = 1;
    }
    std::vector<BackupInfo> backups = list_backups(config);
    for (size_t index = static_cast<size_t>(keep); index < backups.size(); ++index)
    {
        clear_readonly_recursive(backups[index].path);
        if (!platform_delete_tree(backups[index].path))
        {
            error = "Не удалось удалить устаревшую копию " + backups[index].name;
            return false;
        }
        log_write("Удалена устаревшая резервная копия " + backups[index].name);
    }
    return true;
}




#include <chrono>

BackupScheduler::BackupScheduler(const Config& config)
    : config_(config), stop_requested_(false), running_(false)
{
}

BackupScheduler::~BackupScheduler()
{
    stop();
}

bool BackupScheduler::start()
{
    if (config_.backup_interval_min <= 0)
    {
        std::lock_guard<std::mutex> lock(message_mutex_);
        last_message_ = "Расписание отключено (backup_interval_min = 0).";
        return false;
    }
    if (running_)
    {
        return true;
    }
    stop_requested_ = false;
    thread_ = std::thread(&BackupScheduler::loop, this);
    running_ = true;
    log_write("Запущено резервное копирование по расписанию: каждые " +
              std::to_string(config_.backup_interval_min) + " мин.");
    return true;
}

void BackupScheduler::stop()
{
    stop_requested_ = true;
    if (thread_.joinable())
    {
        thread_.join();
    }
    running_ = false;
}

bool BackupScheduler::is_running() const
{
    return running_;
}

std::string BackupScheduler::last_message() const
{
    std::lock_guard<std::mutex> lock(message_mutex_);
    return last_message_;
}

void BackupScheduler::loop()
{
    const int step_seconds = 5;
    int elapsed_seconds = 0;
    int interval_seconds = config_.backup_interval_min * 60;

    while (!stop_requested_)
    {
        for (int tick = 0; tick < step_seconds && !stop_requested_; ++tick)
        {
            std::this_thread::sleep_for(std::chrono::seconds(1));
        }
        if (stop_requested_)
        {
            break;
        }
        elapsed_seconds += step_seconds;
        if (elapsed_seconds < interval_seconds)
        {
            continue;
        }
        elapsed_seconds = 0;

        Db db;
        std::string error;
        if (!db.connect(config_.connection_string(config_.database), error))
        {
            std::lock_guard<std::mutex> lock(message_mutex_);
            last_message_ = "Резервная копия не создана: " + error;
            log_write(last_message_);
            continue;
        }

        BackupInfo info;
        bool ok = create_backup(db, config_, info, error);
        db.disconnect();

        std::lock_guard<std::mutex> lock(message_mutex_);
        last_message_ = ok ? "Создана резервная копия " + info.name : "Ошибка резервного копирования: " + error;
        log_write(last_message_);
    }
    running_ = false;
}
