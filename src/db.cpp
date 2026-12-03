// Назначение: обёртка ODBC, создание базы и демо-данные.
// Автор: студент, 30.11.2026.

#include "app.h"

#include <windows.h>
#include <cwchar>
#include <fstream>
#include <sql.h>
#include <sqlext.h>
#include <sstream>
#include <string>
#include <vector>




#include <windows.h>
#include <sql.h>
#include <sqlext.h>

#include <cwchar>

namespace
{
std::string diag_message(SQLSMALLINT handle_type, SQLHANDLE handle)
{
    std::string result;
    SQLWCHAR state[6] = {0};
    SQLWCHAR text[1024] = {0};
    SQLINTEGER native = 0;
    SQLSMALLINT length = 0;
    for (SQLSMALLINT index = 1;; ++index)
    {
        SQLRETURN rc = SQLGetDiagRecW(handle_type, handle, index, state, &native, text, 1024, &length);
        if (!SQL_SUCCEEDED(rc))
        {
            break;
        }
        if (!result.empty())
        {
            result += " ";
        }
        result += to_utf8(state) + ": " + to_utf8(text);
    }
    return result;
}

std::string fetch_column(SQLHSTMT stmt, SQLUSMALLINT column)
{
    std::wstring value;
    SQLWCHAR buffer[2048] = {0};
    SQLLEN indicator = 0;
    for (;;)
    {
        SQLRETURN rc = SQLGetData(stmt, column, SQL_C_WCHAR, buffer, sizeof(buffer), &indicator);
        if (rc == SQL_NO_DATA || !SQL_SUCCEEDED(rc))
        {
            break;
        }
        if (indicator == SQL_NULL_DATA)
        {
            return std::string();
        }
        value.append(buffer, wcslen(buffer));
        if (rc == SQL_SUCCESS)
        {
            break;
        }
    }
    return to_utf8(value);
}
} // namespace

Db::Db() = default;

Db::~Db()
{
    disconnect();
}

bool Db::connect(const std::string& connection_string, std::string& error)
{
    disconnect();
    SQLHENV env = SQL_NULL_HENV;
    if (!SQL_SUCCEEDED(SQLAllocHandle(SQL_HANDLE_ENV, SQL_NULL_HANDLE, &env)))
    {
        error = "Не удалось создать ODBC-среду.";
        return false;
    }
    SQLSetEnvAttr(env, SQL_ATTR_ODBC_VERSION, reinterpret_cast<SQLPOINTER>(SQL_OV_ODBC3), 0);

    SQLHDBC dbc = SQL_NULL_HDBC;
    if (!SQL_SUCCEEDED(SQLAllocHandle(SQL_HANDLE_DBC, env, &dbc)))
    {
        SQLFreeHandle(SQL_HANDLE_ENV, env);
        error = "Не удалось создать ODBC-соединение.";
        return false;
    }
    SQLSetConnectAttr(dbc, SQL_LOGIN_TIMEOUT, reinterpret_cast<SQLPOINTER>(static_cast<SQLULEN>(5)), 0);

    std::wstring wide = to_wide(connection_string);
    SQLWCHAR out[1024] = {0};
    SQLSMALLINT out_length = 0;
    SQLRETURN rc = SQLDriverConnectW(dbc, nullptr, const_cast<SQLWCHAR*>(wide.c_str()), SQL_NTS, out, 1024,
                                     &out_length, SQL_DRIVER_NOPROMPT);
    if (!SQL_SUCCEEDED(rc))
    {
        error = diag_message(SQL_HANDLE_DBC, dbc);
        SQLFreeHandle(SQL_HANDLE_DBC, dbc);
        SQLFreeHandle(SQL_HANDLE_ENV, env);
        return false;
    }

    env_ = env;
    dbc_ = dbc;
    error.clear();
    return true;
}

void Db::disconnect()
{
    if (dbc_ != nullptr)
    {
        SQLDisconnect(static_cast<SQLHDBC>(dbc_));
        SQLFreeHandle(SQL_HANDLE_DBC, static_cast<SQLHDBC>(dbc_));
        dbc_ = nullptr;
    }
    if (env_ != nullptr)
    {
        SQLFreeHandle(SQL_HANDLE_ENV, static_cast<SQLHENV>(env_));
        env_ = nullptr;
    }
}

bool Db::is_connected() const
{
    return dbc_ != nullptr;
}

bool Db::exec(const std::string& sql, std::string& error)
{
    return run(sql, nullptr, nullptr, error);
}

bool Db::query(const std::string& sql, Rows& rows, std::string& error)
{
    return run(sql, nullptr, &rows, error);
}

bool Db::exec_params(const std::string& sql, const Params& params, std::string& error)
{
    return run(sql, &params, nullptr, error);
}

bool Db::query_params(const std::string& sql, const Params& params, Rows& rows, std::string& error)
{
    return run(sql, &params, &rows, error);
}

long long Db::affected_rows() const
{
    return affected_;
}

bool Db::run(const std::string& sql, const Params* params, Rows* rows, std::string& error)
{
    error.clear();
    affected_ = 0;
    if (dbc_ == nullptr)
    {
        error = "Нет соединения с базой данных.";
        return false;
    }

    SQLHDBC dbc = static_cast<SQLHDBC>(dbc_);
    SQLHSTMT stmt = SQL_NULL_HSTMT;
    if (!SQL_SUCCEEDED(SQLAllocHandle(SQL_HANDLE_STMT, dbc, &stmt)))
    {
        error = "Не удалось создать ODBC-запрос.";
        return false;
    }

    std::wstring wide = to_wide(sql);
    bool ok = true;
    SQLRETURN last_rc = SQL_SUCCESS;
    if (params != nullptr && !params->empty())
    {
        last_rc = SQLPrepareW(stmt, const_cast<SQLWCHAR*>(wide.c_str()), SQL_NTS);
        ok = SQL_SUCCEEDED(last_rc);
        std::vector<std::wstring> buffers(params->size());
        std::vector<SQLLEN> indicators(params->size(), 0);
        for (size_t index = 0; ok && index < params->size(); ++index)
        {
            const Param& param = (*params)[index];
            bool is_null = !param.has_value();
            if (!is_null)
            {
                buffers[index] = to_wide(*param);
            }
            SQLULEN column_size = static_cast<SQLULEN>(buffers[index].size() + 1);
            SQLLEN byte_length = static_cast<SQLLEN>(buffers[index].size() * sizeof(SQLWCHAR));
            indicators[index] = is_null ? SQL_NULL_DATA : byte_length;
            SQLPOINTER pointer = is_null ? nullptr : const_cast<SQLWCHAR*>(buffers[index].c_str());
            SQLRETURN rc = SQLBindParameter(stmt, static_cast<SQLUSMALLINT>(index + 1), SQL_PARAM_INPUT, SQL_C_WCHAR,
                                            SQL_WVARCHAR, is_null ? 1 : column_size, 0, pointer,
                                            is_null ? 0 : byte_length + static_cast<SQLLEN>(sizeof(SQLWCHAR)),
                                            &indicators[index]);
            last_rc = rc;
            ok = SQL_SUCCEEDED(rc);
        }
        if (ok)
        {
            last_rc = SQLExecute(stmt);
            ok = SQL_SUCCEEDED(last_rc) || last_rc == SQL_NO_DATA;
        }
    }
    else
    {
        last_rc = SQLExecDirectW(stmt, const_cast<SQLWCHAR*>(wide.c_str()), SQL_NTS);
        ok = SQL_SUCCEEDED(last_rc) || last_rc == SQL_NO_DATA;
    }

    if (!ok)
    {
        error = diag_message(SQL_HANDLE_STMT, stmt);
        if (error.empty())
        {
            error = "ODBC код возврата " + std::to_string(static_cast<int>(last_rc)) + " для запроса: " + sql;
        }
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        return false;
    }

    SQLLEN count = 0;
    SQLRowCount(stmt, &count);
    affected_ = count;

    if (rows != nullptr)
    {
        rows->clear();
        SQLSMALLINT columns = 0;
        SQLNumResultCols(stmt, &columns);
        while (columns > 0 && SQL_SUCCEEDED(SQLFetch(stmt)))
        {
            std::vector<std::string> row;
            row.reserve(static_cast<size_t>(columns));
            for (SQLUSMALLINT column = 1; column <= static_cast<SQLUSMALLINT>(columns); ++column)
            {
                row.push_back(fetch_column(stmt, column));
            }
            rows->push_back(row);
        }
    }

    // SQL Server отдаёт длительные команды (например, BACKUP DATABASE) несколькими
    // наборами результатов с сообщениями о ходе. Пока они не прочитаны, команда
    // не завершена; закрытие запроса прерывает её. Дочитываем до SQL_NO_DATA.
    for (;;)
    {
        SQLRETURN more = SQLMoreResults(stmt);
        if (more == SQL_NO_DATA)
        {
            break;
        }
        if (!SQL_SUCCEEDED(more))
        {
            error = diag_message(SQL_HANDLE_STMT, stmt);
            if (error.empty())
            {
                error = "Ошибка завершения команды, код ODBC " + std::to_string(static_cast<int>(more)) + ".";
            }
            SQLFreeHandle(SQL_HANDLE_STMT, stmt);
            return false;
        }
    }

    SQLFreeHandle(SQL_HANDLE_STMT, stmt);
    return true;
}

bool Db::begin(std::string& error)
{
    return set_autocommit(false, error);
}

bool Db::commit(std::string& error)
{
    if (dbc_ == nullptr)
    {
        error = "Нет соединения с базой данных.";
        return false;
    }
    SQLHDBC dbc = static_cast<SQLHDBC>(dbc_);
    if (!SQL_SUCCEEDED(SQLEndTran(SQL_HANDLE_DBC, dbc, SQL_COMMIT)))
    {
        error = diag_message(SQL_HANDLE_DBC, dbc);
        return false;
    }
    return set_autocommit(true, error);
}

bool Db::rollback(std::string& error)
{
    if (dbc_ == nullptr)
    {
        error = "Нет соединения с базой данных.";
        return false;
    }
    SQLHDBC dbc = static_cast<SQLHDBC>(dbc_);
    if (!SQL_SUCCEEDED(SQLEndTran(SQL_HANDLE_DBC, dbc, SQL_ROLLBACK)))
    {
        error = diag_message(SQL_HANDLE_DBC, dbc);
        return false;
    }
    return set_autocommit(true, error);
}

bool Db::set_autocommit(bool enabled, std::string& error)
{
    if (dbc_ == nullptr)
    {
        error = "Нет соединения с базой данных.";
        return false;
    }
    SQLHDBC dbc = static_cast<SQLHDBC>(dbc_);
    SQLPOINTER value = reinterpret_cast<SQLPOINTER>(static_cast<SQLULEN>(enabled ? SQL_AUTOCOMMIT_ON
                                                                                : SQL_AUTOCOMMIT_OFF));
    if (!SQL_SUCCEEDED(SQLSetConnectAttr(dbc, SQL_ATTR_AUTOCOMMIT, value, 0)))
    {
        error = diag_message(SQL_HANDLE_DBC, dbc);
        return false;
    }
    return true;
}




#include <fstream>
#include <sstream>
#include <vector>

namespace
{
bool read_file(const std::string& path, std::string& content)
{
    std::ifstream file(path.c_str(), std::ios::binary);
    if (!file.good())
    {
        return false;
    }
    std::ostringstream stream;
    stream << file.rdbuf();
    content = stream.str();
    return true;
}

std::vector<std::string> split_batches(const std::string& content)
{
    std::vector<std::string> batches;
    std::istringstream stream(content);
    std::string line;
    std::string current;
    while (std::getline(stream, line))
    {
        if (iequals(trim(line), "go"))
        {
            if (!trim(current).empty())
            {
                batches.push_back(current);
            }
            current.clear();
            continue;
        }
        current += line + "\n";
    }
    if (!trim(current).empty())
    {
        batches.push_back(current);
    }
    return batches;
}

bool run_script(Db& db, const std::string& path, std::string& error)
{
    std::string content;
    if (!read_file(path, content))
    {
        error = "Не удалось прочитать файл " + path;
        return false;
    }
    std::vector<std::string> batches = split_batches(content);
    for (size_t index = 0; index < batches.size(); ++index)
    {
        if (!db.exec(batches[index], error))
        {
            error = "Пакет " + std::to_string(index + 1) + ": " + error;
            return false;
        }
    }
    return true;
}

bool table_exists(Db& db, const std::string& name, bool& exists, std::string& error)
{
    Params params;
    params.push_back(name);
    Rows rows;
    if (!db.query_params("SELECT COUNT(*) FROM sys.tables WHERE name = ?", params, rows, error))
    {
        return false;
    }
    exists = std::stoi(rows[0][0]) > 0;
    return true;
}

bool count_rows(Db& db, const std::string& sql, int& value, std::string& error)
{
    Rows rows;
    if (!db.query(sql, rows, error))
    {
        return false;
    }
    value = rows.empty() ? 0 : std::stoi(rows[0][0]);
    return true;
}

bool safe_name(const std::string& name)
{
    if (name.empty() || name.size() > 64)
    {
        return false;
    }
    for (char ch : name)
    {
        bool ok = (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_';
        if (!ok)
        {
            return false;
        }
    }
    return true;
}

std::string find_schema(const Config& config)
{
    std::vector<std::string> candidates;
    candidates.push_back(config.path("sql\\schema.sql"));
    candidates.push_back(config.path("sql/schema.sql"));
    candidates.push_back("sql\\schema.sql");
    for (const auto& path : candidates)
    {
        std::ifstream file(path.c_str());
        if (file.good())
        {
            return path;
        }
    }
    return std::string();
}

std::string find_extra_schema(const Config& config)
{
    std::vector<std::string> candidates;
    candidates.push_back(config.path("sql\\schema_extra.sql"));
    candidates.push_back(config.path("sql/schema_extra.sql"));
    candidates.push_back("sql\\schema_extra.sql");
    for (const auto& path : candidates)
    {
        std::ifstream file(path.c_str());
        if (file.good())
        {
            return path;
        }
    }
    return std::string();
}
} // namespace

bool schema_present(Db& db)
{
    bool exists = false;
    std::string error;
    if (!table_exists(db, "app_user", exists, error))
    {
        return false;
    }
    return exists;
}

bool init_database(const Config& config, std::string& message)
{
    message.clear();
    if (!safe_name(config.database))
    {
        message = "Недопустимое имя базы данных в config.ini.";
        return false;
    }

    std::string error;
    {
        Db master;
        if (!master.connect(config.connection_string("master"), error))
        {
            message = "Нет доступа к серверу SQL Server: " + error;
            return false;
        }
        std::string create = "IF DB_ID(N'" + config.database + "') IS NULL CREATE DATABASE [" + config.database + "]";
        if (!master.exec(create, error))
        {
            message = "Не удалось создать базу данных: " + error;
            return false;
        }
        master.disconnect();
        message += "База данных " + config.database + " проверена.\n";
    }

    Db db;
    if (!db.connect(config.connection_string(config.database), error))
    {
        message = "Не удалось подключиться к базе данных: " + error;
        return false;
    }

    if (!schema_present(db))
    {
        std::string script = find_schema(config);
        if (script.empty())
        {
            message = "Не найден файл sql\\schema.sql рядом с приложением.";
            return false;
        }
        if (!run_script(db, script, error))
        {
            message = "Ошибка создания структуры БД: " + error;
            return false;
        }
        message += "Структура БД и справочники созданы.\n";
    }
    else
    {
        message += "Структура БД уже существует.\n";
    }

    std::string extra = find_extra_schema(config);
    if (!extra.empty() && !run_script(db, extra, error))
    {
        message = "Ошибка обновления структуры БД: " + error;
        return false;
    }

    int users = 0;
    if (!count_rows(db, "SELECT COUNT(*) FROM app_user", users, error))
    {
        message = "Не удалось прочитать пользователей: " + error;
        return false;
    }
    if (users == 0)
    {
        if (!seed_demo_users(db, error))
        {
            message = "Ошибка добавления пользователей: " + error;
            return false;
        }
        message += "Добавлены демонстрационные пользователи.\n";
    }
    if (!seed_demo_orders(db, error))
    {
        message = "Ошибка добавления заказов: " + error;
        return false;
    }
    message += "Готово.";
    return true;
}




#include <string>
#include <vector>

namespace
{
struct DemoUser
{
    const char* login;
    const char* password;
    const char* role;
    const char* full_name;
    const char* phone;
    const char* email;
    const char* gender;
    const char* birth;
};

const DemoUser kDemoUsers[] = {
    {"admin", "admin123", "admin", "Иванов Иван Иванович", "+7 (495) 111-22-33", "admin@garmoniya.ru", "м",
     "1980-02-15"},
    {"manager", "manager123", "manager", "Петрова Мария Сергеевна", "+7 (916) 222-33-44", "manager@garmoniya.ru", "ж",
     "1988-07-21"},
    {"client", "client123", "client", "Смирнов Алексей Петрович", "+7 (916) 123-45-67", "alex@mail.ru", "м",
     "1990-05-14"},
    {"orlova", "client123", "client", "Орлова Мария Ивановна", "8 (916) 123-45-67", "maria@mail.ru", "ж", "1992-08-03"},
    {"kuznetsov", "client123", "client", "Кузнецов Дмитрий Сергеевич", "+7 (916) 555-11-22", "dk@mail.ru", "м",
     "1988-01-22"},
    {"kuznetsov2", "client123", "client", "Кузнецов Дмитрий Сергеевич", "+7 (916) 555-33-44", "kuznecov@bk.ru", "м",
     "1988-01-22"},
    {"sokolova", "client123", "client", "Соколова Анна Викторовна", "+7 (903) 777-88-99", "anna@yandex.ru", "ж",
     "1995-11-30"},
    {"popov", "client123", "client", "Попов Игорь Олегович", "+7 (925) 000-11-22", "popov@mail.ru", "м", "1985-03-09"},
};

struct DemoLine
{
    const char* article;
    int quantity;
};

struct DemoOrder
{
    const char* number;
    const char* login;
    const char* status;
    int pickup_id;
    const char* order_date;
    const char* delivery_date;
    const char* code;
    const DemoLine* lines;
    int line_count;
};

const DemoLine kOrderOneLines[] = {{"G-001", 1}, {"A-001", 2}};
const DemoLine kOrderTwoLines[] = {{"K-001", 1}};
const DemoLine kOrderThreeLines[] = {{"U-002", 1}, {"A-004", 1}};

const DemoOrder kDemoOrders[] = {
    {"ORD-2026-0001", "client", "Завершён", 1, "2026-11-20", "2026-11-25", "4821", kOrderOneLines, 2},
    {"ORD-2026-0002", "orlova", "Готов к выдаче", 2, "2026-11-27", "2026-11-30", "7315", kOrderTwoLines, 1},
    {"ORD-2026-0003", "kuznetsov", "Новый", 3, "2026-11-29", "", "2044", kOrderThreeLines, 2},
};

bool lookup_int(Db& db, const std::string& sql, const std::string& parameter, int& value, std::string& error)
{
    Params params;
    params.push_back(parameter);
    Rows rows;
    if (!db.query_params(sql, params, rows, error))
    {
        return false;
    }
    if (rows.empty())
    {
        error = "Не найдено значение: " + parameter;
        return false;
    }
    value = std::stoi(rows[0][0]);
    return true;
}

long long demo_order_total(const std::vector<OrderLine>& lines)
{
    long long total = 0;
    for (const auto& line : lines)
    {
        total += final_price(line.unit_price_cents, line.discount_hundredths) * line.quantity;
    }
    return total;
}

bool load_demo_line(Db& db, const DemoLine& source, OrderLine& line, std::string& error)
{
    Params params;
    params.push_back(std::string(source.article));
    Rows rows;
    const char* sql = "SELECT i.id_item, i.price, i.discount_percent, u.name, i.name "
                      "FROM item i JOIN unit u ON u.id_unit = i.id_unit WHERE i.article = ?";
    if (!db.query_params(sql, params, rows, error))
    {
        return false;
    }
    if (rows.empty())
    {
        error = "В справочнике позиций нет артикула " + std::string(source.article);
        return false;
    }
    line.item_id = std::stoi(rows[0][0]);
    line.unit_price_cents = money_from_sql(rows[0][1]);
    line.discount_hundredths = percent_from_sql(rows[0][2]);
    line.unit = rows[0][3];
    line.name = rows[0][4];
    line.article = source.article;
    line.quantity = source.quantity;
    return true;
}

bool insert_demo_order(Db& db, Order& order, std::string& error)
{
    Params header;
    header.push_back(order.number);
    header.push_back(std::to_string(order.status_id));
    header.push_back(std::to_string(order.pickup_id));
    header.push_back(std::to_string(order.customer_id));
    header.push_back(order.order_date);
    header.push_back(order.delivery_date.empty() ? Param() : Param(order.delivery_date));
    header.push_back(order.pickup_code);
    header.push_back(money_to_sql(order.total_cents));
    Rows rows;
    const char* sql =
        "INSERT INTO shop_order (order_number, id_order_status, id_pickup_point, id_customer, order_date, "
        "delivery_date, pickup_code, total_amount) OUTPUT INSERTED.id_order VALUES (?, ?, ?, ?, ?, ?, ?, ?)";
    if (!db.query_params(sql, header, rows, error))
    {
        return false;
    }
    order.id = std::stoi(rows[0][0]);
    for (const auto& line : order.lines)
    {
        Params line_params;
        line_params.push_back(std::to_string(order.id));
        line_params.push_back(std::to_string(line.item_id));
        line_params.push_back(std::to_string(line.quantity));
        line_params.push_back(money_to_sql(line.unit_price_cents));
        line_params.push_back(percent_to_sql(line.discount_hundredths));
        if (!db.exec_params("INSERT INTO order_item (id_order, id_item, quantity, unit_price, discount_percent) "
                            "VALUES (?, ?, ?, ?, ?)",
                            line_params, error))
        {
            return false;
        }
        Params stock;
        stock.push_back(std::to_string(line.quantity));
        stock.push_back(std::to_string(line.item_id));
        if (!db.exec_params("UPDATE item SET stock_qty = stock_qty - ? WHERE id_item = ?", stock, error))
        {
            return false;
        }
    }
    return true;
}

bool seed_one_order(Db& db, const DemoOrder& source, std::string& error)
{
    Order order;
    order.number = source.number;
    order.order_date = source.order_date;
    order.delivery_date = source.delivery_date;
    order.pickup_code = source.code;
    order.pickup_id = source.pickup_id;
    if (!lookup_int(db, "SELECT id_user FROM app_user WHERE login = ?", source.login, order.customer_id, error) ||
        !lookup_int(db, "SELECT id_order_status FROM order_status WHERE name = ?", source.status, order.status_id,
                    error))
    {
        return false;
    }
    for (int index = 0; index < source.line_count; ++index)
    {
        OrderLine line;
        if (!load_demo_line(db, source.lines[index], line, error))
        {
            return false;
        }
        order.lines.push_back(line);
    }
    order.total_cents = demo_order_total(order.lines);

    if (!db.begin(error))
    {
        return false;
    }
    if (!insert_demo_order(db, order, error))
    {
        std::string ignored;
        db.rollback(ignored);
        return false;
    }
    return db.commit(error);
}
} // namespace

bool seed_demo_users(Db& db, std::string& error)
{
    for (const auto& demo : kDemoUsers)
    {
        Params check;
        check.push_back(std::string(demo.login));
        Rows rows;
        if (!db.query_params("SELECT COUNT(*) FROM app_user WHERE login = ?", check, rows, error))
        {
            return false;
        }
        if (std::stoi(rows[0][0]) > 0)
        {
            continue;
        }

        int role_id = 0;
        if (!lookup_int(db, "SELECT id_role FROM role WHERE name = ?", demo.role, role_id, error))
        {
            return false;
        }
        PasswordHash hash;
        if (!make_password_hash(demo.password, hash))
        {
            error = "Не удалось вычислить хэш пароля.";
            return false;
        }

        Params params;
        params.push_back(std::to_string(role_id));
        params.push_back(demo.full_name);
        params.push_back(demo.login);
        params.push_back(hash.salt_hex);
        params.push_back(hash.hash_hex);
        params.push_back(demo.phone);
        params.push_back(normalize_phone(demo.phone));
        params.push_back(demo.email);
        params.push_back(normalize_email(demo.email));
        params.push_back(demo.gender);
        params.push_back(demo.birth);
        const char* sql = "INSERT INTO app_user (id_role, full_name, login, password_salt, password_hash, phone, "
                          "phone_norm, email, email_norm, gender, birth_date) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)";
        if (!db.exec_params(sql, params, error))
        {
            return false;
        }
    }
    return true;
}

bool seed_demo_orders(Db& db, std::string& error)
{
    Rows rows;
    if (!db.query("SELECT COUNT(*) FROM shop_order", rows, error))
    {
        return false;
    }
    if (std::stoi(rows[0][0]) > 0)
    {
        return true;
    }
    for (const auto& demo : kDemoOrders)
    {
        if (!seed_one_order(db, demo, error))
        {
            return false;
        }
    }
    return true;
}
