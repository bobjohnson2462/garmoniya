// Назначение: общие структуры и загрузчики утилиты импорта, чтение xlsx.
// Автор: студент, 30.11.2026.

#pragma once

#include "app.h"
// Назначение: общие структуры утилиты импорта и запись отчёта (ДН-05).
// Автор: студент, 30.11.2026.



#include <functional>
#include <string>
#include <vector>

struct RejectRow
{
    std::string file;
    int row = 0;
    std::string column;
    std::string reason;
    std::string raw;
};

struct FixNote
{
    int row = 0;
    std::string column;
    std::string note;
};

struct ImportStats
{
    int total = 0;
    int accepted = 0;
    int fixed = 0;
    int rejected = 0;
};

struct ImportContext
{
    Db& db;
    const Config& config;
    std::string file_name;
    ImportStats stats;
    std::vector<RejectRow> rejects;
    std::vector<FixNote> fixes;
    std::vector<std::string> notes;
    std::function<void(int, int)> progress;

    ImportContext(Db& database, const Config& cfg) : db(database), config(cfg) {}

    void accept(bool changed);
    void reject(int row, const std::string& column, const std::string& reason, const std::string& raw);
    void fix(int row, const std::string& column, const std::string& note);
};

std::string cell(const std::vector<std::string>& row, size_t index);
std::string join_row(const std::vector<std::string>& row);
std::string column_letter(size_t index);
bool write_import_report(const ImportContext& context, const std::string& kind, const std::string& started_at,
                         const std::string& finished_at, const std::string& report_path,
                         const std::string& rejects_path);
bool ensure_lookup_id(Db& db, const std::string& table, const std::string& id_column, const std::string& name_column,
                      const std::string& name, int& id, std::string& error);
// Назначение: чтение первого листа книги Excel (.xlsx) без внешних библиотек.
// Автор: студент, 30.11.2026.


#include <string>
#include <vector>

struct XlsxSheet
{
    std::vector<std::vector<std::string>> rows;
};

bool read_xlsx(const std::string& path, XlsxSheet& sheet, std::string& error);
// Назначение: загрузчики данных заказчика по видам файлов (ДН-04, ДН-05).
// Автор: студент, 30.11.2026.



bool import_items(ImportContext& context, const XlsxSheet& sheet, std::string& error);
bool import_users(ImportContext& context, const XlsxSheet& sheet, std::string& error);
bool import_pickup_points(ImportContext& context, const XlsxSheet& sheet, std::string& error);
bool import_devices(ImportContext& context, const XlsxSheet& sheet, std::string& error);
bool import_orders(ImportContext& context, const XlsxSheet& sheet, std::string& error);
