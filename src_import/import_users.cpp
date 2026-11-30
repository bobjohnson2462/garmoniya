// Назначение: загрузка пользователей из Users_import.xlsx.
// Автор: студент, 30.11.2026.

#include "import_loaders.h"

#include "import_rules.h"
#include "security.h"
#include "text.h"

#include <map>

namespace
{
const char* kDefaultPassword = "client123";

int role_id(Db& db, const std::string& role, std::string& error)
{
    Params params;
    params.push_back(role);
    Rows rows;
    if (!db.query_params("SELECT id_role FROM role WHERE name = ?", params, rows, error))
    {
        return 0;
    }
    return rows.empty() ? 0 : std::atoi(rows[0][0].c_str());
}
} // namespace

bool import_users(ImportContext& context, const XlsxSheet& sheet, std::string& error)
{
    Db& db = context.db;
    if (sheet.rows.size() < 2)
    {
        error = "Файл не содержит строк данных.";
        return false;
    }
    if (!db.begin(error))
    {
        return false;
    }

    std::map<std::string, int> roles;
    std::map<std::string, std::string> seen;

    for (size_t index = 1; index < sheet.rows.size(); ++index)
    {
        const std::vector<std::string>& row = sheet.rows[index];
        int row_no = static_cast<int>(index) + 1;
        std::string raw = join_row(row);
        if (raw.empty())
        {
            continue;
        }
        context.stats.total += 1;
        if (context.progress)
        {
            context.progress(context.stats.total, static_cast<int>(sheet.rows.size()) - 1);
        }
        bool changed = false;

        std::string role = clean_role(cell(row, 0));
        if (role.empty())
        {
            context.reject(row_no, "A", "неизвестная роль", raw);
            continue;
        }
        std::string full_name = collapse_spaces(cell(row, 1));
        if (full_name.empty())
        {
            context.reject(row_no, "B", "пустое ФИО", raw);
            continue;
        }
        std::string login = trim(cell(row, 2));
        if (login.empty())
        {
            context.reject(row_no, "C", "пустой логин", raw);
            continue;
        }
        std::string password = trim(cell(row, 3));

        std::string phone_raw = trim(cell(row, 4));
        std::string phone = clean_phone(phone_raw);
        if (!phone_raw.empty() && phone.empty())
        {
            context.reject(row_no, "E", "телефон не удалось привести к формату +7XXXXXXXXXX", raw);
            continue;
        }
        std::string phone_norm = phone.empty() ? std::string() : phone.substr(1);

        std::string email_raw = trim(cell(row, 5));
        std::string email = clean_email(email_raw);
        if (!email_raw.empty() && email.empty())
        {
            context.fix(row_no, "F", "некорректный email удалён");
            changed = true;
        }

        std::string gender_raw = trim(cell(row, 6));
        std::string gender = clean_gender(gender_raw);
        if (!gender_raw.empty() && gender.empty())
        {
            context.fix(row_no, "G", "неизвестный пол удалён");
            changed = true;
        }

        std::string birth_raw = trim(cell(row, 7));
        std::string birth;
        if (!birth_raw.empty() && !parse_date_any(birth_raw, birth))
        {
            context.reject(row_no, "H", "некорректная дата рождения", raw);
            continue;
        }

        std::string login_key = utf8_lower(login);
        if (seen.find(login_key) != seen.end())
        {
            context.reject(row_no, "C", "дубликат логина в файле", raw);
            continue;
        }
        seen[login_key] = full_name;

        if (roles.find(role) == roles.end())
        {
            int id = role_id(db, role, error);
            if (id == 0)
            {
                if (error.empty())
                {
                    error = "В таблице role нет роли " + role + ".";
                }
                db.rollback(error);
                return false;
            }
            roles[role] = id;
        }
        int id_role = roles[role];

        Params key;
        key.push_back(login);
        Rows existing;
        if (!db.query_params("SELECT id_user, id_role, full_name, phone_norm, email_norm, gender, "
                             "CONVERT(varchar(10), birth_date, 23) FROM app_user WHERE login = ?",
                             key, existing, error))
        {
            db.rollback(error);
            return false;
        }

        bool need_password = false;
        if (password.empty())
        {
            password = kDefaultPassword;
            need_password = existing.empty();
            if (!need_password)
            {
                password.clear();
            }
            if (need_password)
            {
                context.fix(row_no, "D", "пустой пароль заменён на client123");
                changed = true;
            }
        }

        if (existing.empty())
        {
            PasswordHash hash;
            if (!make_password_hash(password, hash))
            {
                error = "Не удалось вычислить хэш пароля.";
                db.rollback(error);
                return false;
            }
            Params insert;
            insert.push_back(std::to_string(id_role));
            insert.push_back(full_name);
            insert.push_back(login);
            insert.push_back(hash.salt_hex);
            insert.push_back(hash.hash_hex);
            insert.push_back(phone.empty() ? Param() : Param(phone));
            insert.push_back(phone_norm.empty() ? Param() : Param(phone_norm));
            insert.push_back(email.empty() ? Param() : Param(email));
            insert.push_back(email.empty() ? Param() : Param(email));
            insert.push_back(gender.empty() ? Param() : Param(gender));
            insert.push_back(birth.empty() ? Param() : Param(birth));
            if (!db.exec_params("INSERT INTO app_user (id_role, full_name, login, password_salt, password_hash, "
                                "phone, phone_norm, email, email_norm, gender, birth_date) "
                                "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)",
                                insert, error))
            {
                db.rollback(error);
                return false;
            }
            context.accept(changed);
            continue;
        }

        const std::vector<std::string>& current = existing[0];
        bool same = current[1] == std::to_string(id_role) && current[2] == full_name && current[3] == phone_norm &&
                    current[4] == email && current[5] == gender && current[6] == birth;
        if (same)
        {
            context.accept(changed);
            continue;
        }
        Params update;
        update.push_back(std::to_string(id_role));
        update.push_back(full_name);
        update.push_back(phone.empty() ? Param() : Param(phone));
        update.push_back(phone_norm.empty() ? Param() : Param(phone_norm));
        update.push_back(email.empty() ? Param() : Param(email));
        update.push_back(email.empty() ? Param() : Param(email));
        update.push_back(gender.empty() ? Param() : Param(gender));
        update.push_back(birth.empty() ? Param() : Param(birth));
        update.push_back(current[0]);
        if (!db.exec_params("UPDATE app_user SET id_role = ?, full_name = ?, phone = ?, phone_norm = ?, email = ?, "
                            "email_norm = ?, gender = ?, birth_date = ? WHERE id_user = ?",
                            update, error))
        {
            db.rollback(error);
            return false;
        }
        context.fix(row_no, "C", "пользователь уже есть в БД, контактные данные обновлены");
        context.accept(true);
    }

    return db.commit(error);
}
