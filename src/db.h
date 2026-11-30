// Назначение: минимальная обёртка над ODBC для SQL Server.
// Автор: студент, 30.11.2026.

#pragma once

#include <optional>
#include <string>
#include <vector>

using Param = std::optional<std::string>;
using Params = std::vector<Param>;
using Rows = std::vector<std::vector<std::string>>;

class Db
{
public:
    Db();
    ~Db();

    Db(const Db&) = delete;
    Db& operator=(const Db&) = delete;

    bool connect(const std::string& connection_string, std::string& error);
    void disconnect();
    bool is_connected() const;

    bool exec(const std::string& sql, std::string& error);
    bool query(const std::string& sql, Rows& rows, std::string& error);
    bool exec_params(const std::string& sql, const Params& params, std::string& error);
    bool query_params(const std::string& sql, const Params& params, Rows& rows, std::string& error);

    long long affected_rows() const;
    bool begin(std::string& error);
    bool commit(std::string& error);
    bool rollback(std::string& error);

private:
    bool run(const std::string& sql, const Params* params, Rows* rows, std::string& error);
    bool set_autocommit(bool enabled, std::string& error);

    void* env_ = nullptr;
    void* dbc_ = nullptr;
    long long affected_ = 0;
};
