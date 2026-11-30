// Назначение: вход в систему с блокировкой после неудачных попыток.
// Автор: студент, 30.11.2026.

#pragma once

#include "db.h"
#include "models.h"

#include <string>

bool auth_login(Db& db, const std::string& login, const std::string& password, User& user, std::string& error);
