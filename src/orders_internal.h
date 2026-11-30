// Назначение: внутренние помощники модуля заказов (транзакции и остатки).
// Автор: студент, 30.11.2026.

#pragma once

#include "db.h"
#include "history.h"
#include "models.h"

#include <string>
#include <vector>

bool exec_statement(Db& db, const DbStatement& statement, std::string& error);
DbStatement line_insert_statement(int order_id, const OrderLine& line);
void append_stock(std::vector<DbStatement>& statements, const std::vector<OrderLine>& lines, int sign);
std::vector<DbStatement> restore_order_statements(const Order& order);
bool order_number_exists(Db& db, const std::string& number, int exclude_id, bool& exists, std::string& error);
bool validate_order(Order& order, std::string& error);
