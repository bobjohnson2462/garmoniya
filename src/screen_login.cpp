// Назначение: окно входа и выбор роли гостя.
// Автор: студент, 30.11.2026.

#include "screens.h"

#include "auth.h"
#include "ui.h"

#include <iostream>

std::optional<User> login_screen(Db& db)
{
    for (;;)
    {
        clear_screen();
        print_app_header("Вход", "");
        std::cout << "  1 — Войти по логину и паролю\n";
        std::cout << "  2 — Продолжить как гость\n";
        std::cout << "  0 — Выход\n\n";
        std::cout << "  Демо-доступ: admin/admin123, manager/manager123, client/client123\n\n";

        int choice = read_int("  Выбор: ", 0, 2);
        if (choice <= 0)
        {
            return std::nullopt;
        }
        if (choice == 2)
        {
            User guest;
            guest.role = "guest";
            guest.full_name = "Гость";
            return guest;
        }

        std::string login = read_text("  Логин: ");
        std::string password = read_password("  Пароль: ");
        if (login.empty() || password.empty())
        {
            print_warn("Введите логин и пароль.");
            pause_screen();
            continue;
        }

        User user;
        std::string error;
        if (auth_login(db, login, password, user, error))
        {
            print_ok("Добро пожаловать, " + user.full_name + "!");
            return user;
        }
        print_error(error);
        pause_screen();
    }
}
