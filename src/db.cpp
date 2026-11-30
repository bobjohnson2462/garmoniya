// Назначение: минимальная обёртка над ODBC для SQL Server.
// Автор: студент, 30.11.2026.

#include "db.h"

#include "text.h"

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
