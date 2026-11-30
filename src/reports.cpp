// Назначение: отчёты и выгрузка в CSV и XML.
// Автор: студент, 30.11.2026.

#include "reports.h"

#include "dates.h"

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
