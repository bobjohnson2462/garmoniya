// Назначение: вход в систему с блокировкой после неудачных попыток.
// Автор: студент, 30.11.2026.

#include "auth.h"

#include "journal.h"
#include "security.h"

namespace
{
const int kMaxAttempts = 3;
const int kLockMinutes = 3;

std::string human_duration(int seconds)
{
    if (seconds < 60)
    {
        return std::to_string(seconds) + " с";
    }
    return std::to_string(seconds / 60) + " мин " + std::to_string(seconds % 60) + " с";
}

void register_failure(Db& db, int user_id, const std::string& login, int attempts, std::string& message)
{
    Params params;
    std::string sql;
    if (attempts >= kMaxAttempts)
    {
        sql = "UPDATE app_user SET failed_attempts = 0, locked_until = DATEADD(MINUTE, " +
              std::to_string(kLockMinutes) + ", SYSDATETIME()) WHERE id_user = ?";
        params.push_back(std::to_string(user_id));
        message = "Неверный логин или пароль. Превышено число попыток: вход заблокирован на 3 минуты.";
    }
    else
    {
        sql = "UPDATE app_user SET failed_attempts = ? WHERE id_user = ?";
        params.push_back(std::to_string(attempts));
        params.push_back(std::to_string(user_id));
        message = "Неверный логин или пароль.";
    }
    std::string ignored;
    db.exec_params(sql, params, ignored);
    journal_add(db, user_id, "Неудачный вход", "Пользователь", login, "неверный пароль");
}
} // namespace

bool auth_login(Db& db, const std::string& login, const std::string& password, User& user, std::string& error)
{
    const char* sql =
        "SELECT u.id_user, r.name, u.full_name, u.password_salt, u.password_hash, u.failed_attempts, "
        "       CASE WHEN u.locked_until IS NOT NULL AND u.locked_until > SYSDATETIME() "
        "            THEN DATEDIFF(SECOND, SYSDATETIME(), u.locked_until) ELSE 0 END "
        "FROM app_user u JOIN role r ON r.id_role = u.id_role WHERE u.login = ?";
    Params params;
    params.push_back(login);
    Rows rows;
    if (!db.query_params(sql, params, rows, error))
    {
        return false;
    }
    if (rows.empty())
    {
        error = "Неверный логин или пароль.";
        return false;
    }

    int user_id = std::stoi(rows[0][0]);
    int attempts = std::stoi(rows[0][5]);
    int lock_seconds = std::stoi(rows[0][6]);
    if (lock_seconds > 0)
    {
        error = "Вход временно заблокирован. Осталось: " + human_duration(lock_seconds) + ".";
        return false;
    }

    if (!verify_password(password, rows[0][3], rows[0][4]))
    {
        register_failure(db, user_id, login, attempts + 1, error);
        return false;
    }

    Params reset;
    reset.push_back(std::to_string(user_id));
    std::string ignored;
    db.exec_params("UPDATE app_user SET failed_attempts = 0, locked_until = NULL WHERE id_user = ?", reset, ignored);

    user.id = user_id;
    user.login = login;
    user.role = rows[0][1];
    user.full_name = rows[0][2];
    journal_add(db, user_id, "Вход", "Пользователь", login, "роль: " + user.role);
    return true;
}
