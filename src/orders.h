// Назначение: заказы, состав заказов и согласованное изменение остатков.
// Автор: студент, 30.11.2026.

#pragma once

#include "db.h"
#include "history.h"
#include "models.h"

#include <string>
#include <vector>

bool order_load(Db& db, int order_id, Order& order, std::string& error);
bool order_load_by_number(Db& db, const std::string& number, Order& order, std::string& error);
bool orders_load(Db& db, std::vector<Order>& orders, int& total, int offset, int limit, std::string& error);
std::string order_suggest_number(Db& db);
long long order_total(const std::vector<OrderLine>& lines);
bool order_check_stock(Db& db, const Order& order, const Order* old_order, std::string& error);
bool order_create(Db& db, Order& order, int user_id, History& history, std::string& error);
bool order_update(Db& db, const Order& original, const Order& updated, int user_id, History& history,
                  std::string& error);
bool order_delete(Db& db, int order_id, int user_id, History& history, std::string& error);
bool order_status_is_final(const Order& order);
