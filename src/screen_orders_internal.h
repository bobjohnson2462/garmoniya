// Назначение: внутренние помощники экранов заказов (просмотр, ввод полей, формы).
// Автор: студент, 30.11.2026.

#pragma once

#include "db.h"
#include "history.h"
#include "models.h"
#include "refs.h"

#include <string>
#include <vector>

std::string ref_name(const std::vector<RefItem>& items, int id);
void print_lines(const Order& order);
void print_order(const Order& order);

bool choose_status(Db& db, Order& order);
bool choose_customer(Db& db, Order& order);
bool choose_pickup(Db& db, Order& order);
void edit_dates(Order& order);

void view_order(Db& db, const User& user, History& history, const Order& original);
void create_order_flow(Db& db, const User& user, History& history);
void delete_order_flow(Db& db, const User& user, History& history);
