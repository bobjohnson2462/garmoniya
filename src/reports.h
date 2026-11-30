// Назначение: отчёты и выгрузка в CSV и XML.
// Автор: студент, 30.11.2026.

#pragma once

#include "config.h"
#include "db.h"

#include <string>
#include <vector>

struct ReportData
{
    std::string name;
    std::vector<std::string> headers;
    Rows rows;
};

bool build_stock_report(Db& db, ReportData& report, std::string& error);
bool build_orders_report(Db& db, const std::string& date_from, const std::string& date_to, ReportData& report,
                         std::string& error);
bool build_users_report(Db& db, ReportData& report, std::string& error);
bool build_pickup_report(Db& db, ReportData& report, std::string& error);

bool export_report(const Config& config, const ReportData& report, const std::string& file_base, std::string& csv_path,
                   std::string& xml_path, std::string& error);
