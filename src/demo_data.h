// Назначение: демонстрационные пользователи и заказы для первого запуска.
// Автор: студент, 30.11.2026.

#pragma once

#include "db.h"

#include <string>

bool seed_demo_users(Db& db, std::string& error);
bool seed_demo_orders(Db& db, std::string& error);
