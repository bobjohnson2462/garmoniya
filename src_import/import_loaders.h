// Назначение: загрузчики данных заказчика по видам файлов (ДН-04, ДН-05).
// Автор: студент, 30.11.2026.

#pragma once

#include "import_common.h"
#include "xlsx.h"

bool import_items(ImportContext& context, const XlsxSheet& sheet, std::string& error);
bool import_users(ImportContext& context, const XlsxSheet& sheet, std::string& error);
bool import_pickup_points(ImportContext& context, const XlsxSheet& sheet, std::string& error);
bool import_devices(ImportContext& context, const XlsxSheet& sheet, std::string& error);
bool import_orders(ImportContext& context, const XlsxSheet& sheet, std::string& error);
