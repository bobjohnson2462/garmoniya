// Назначение: экран поиска и объединения дублей клиентов.
// Автор: студент, 30.11.2026.

#include "screens.h"

#include "duplicates.h"
#include "journal.h"
#include "ui.h"

#include <algorithm>
#include <iostream>
#include <string>
#include <vector>

namespace
{
const size_t kShownGroups = 20;

bool load_clients(Db& db, std::vector<ClientRecord>& clients, std::string& error)
{
    Rows rows;
    const char* sql = "SELECT id_user, full_name, ISNULL(phone_norm, N''), ISNULL(email_norm, N''), "
                      "CONVERT(NVARCHAR(10), birth_date, 23) FROM app_user ORDER BY id_user";
    if (!db.query(sql, rows, error))
    {
        return false;
    }
    clients.clear();
    for (const auto& row : rows)
    {
        ClientRecord client;
        client.id = std::stoi(row[0]);
        client.full_name = row[1];
        client.phone_norm = row[2];
        client.email_norm = row[3];
        client.birth_date = row[4];
        clients.push_back(client);
    }
    return true;
}

const ClientRecord* find_client(const std::vector<ClientRecord>& clients, int id)
{
    for (const auto& client : clients)
    {
        if (client.id == id)
        {
            return &client;
        }
    }
    return nullptr;
}

void print_members(const DuplicateGroup& group, const std::vector<ClientRecord>& clients, bool numbered)
{
    int number = 0;
    for (int id : group.member_ids)
    {
        const ClientRecord* client = find_client(clients, id);
        ++number;
        if (numbered)
        {
            std::cout << "    " << number << ") ";
        }
        else
        {
            std::cout << "      ";
        }
        std::cout << "#" << id;
        if (client != nullptr)
        {
            std::cout << " " << client->full_name << " | " << client->phone_norm << " | " << client->email_norm
                      << " | " << client->birth_date;
        }
        std::cout << "\n";
    }
}

void print_group(size_t number, const DuplicateGroup& group, const std::vector<ClientRecord>& clients)
{
    set_color(ui::kCyan);
    std::cout << "  Группа " << number << " (записей: " << group.member_ids.size() << ")\n";
    reset_color();
    print_members(group, clients, false);
    std::cout << "      Причины: ";
    for (size_t index = 0; index < group.reasons.size(); ++index)
    {
        if (index > 0)
        {
            std::cout << "; ";
        }
        std::cout << group.reasons[index];
    }
    std::cout << "\n\n";
}

bool merge_group(Db& db, const User& user, const DuplicateGroup& group, int main_id, std::string& error)
{
    if (!db.begin(error))
    {
        return false;
    }
    for (int id : group.member_ids)
    {
        if (id == main_id)
        {
            continue;
        }
        Params move;
        move.push_back(std::to_string(main_id));
        move.push_back(std::to_string(id));
        if (!db.exec_params("UPDATE shop_order SET id_customer = ? WHERE id_customer = ?", move, error) ||
            !db.exec_params("UPDATE action_log SET id_user = ? WHERE id_user = ?", move, error))
        {
            std::string rollback_error;
            db.rollback(rollback_error);
            return false;
        }
        Params remove;
        remove.push_back(std::to_string(id));
        if (!db.exec_params("DELETE FROM app_user WHERE id_user = ?", remove, error))
        {
            std::string rollback_error;
            db.rollback(rollback_error);
            return false;
        }
    }
    if (!db.commit(error))
    {
        std::string rollback_error;
        db.rollback(rollback_error);
        return false;
    }
    journal_add(db, user.id, "Объединение", "Клиент", std::to_string(main_id),
                "объединена группа из " + std::to_string(group.member_ids.size()) + " записей");
    return true;
}
} // namespace

void duplicates_screen(Db& db, const User& user)
{
    for (;;)
    {
        clear_screen();
        print_app_header("Дубли клиентов", user.full_name);

        std::vector<ClientRecord> clients;
        std::string error;
        if (!load_clients(db, clients, error))
        {
            print_error(error);
            pause_screen();
            return;
        }
        std::vector<DuplicateGroup> groups = find_duplicates(clients);
        std::cout << "  Записей клиентов: " << clients.size() << "\n";
        if (groups.empty())
        {
            print_ok("Дубли не обнаружены.");
            pause_screen();
            return;
        }
        std::cout << "  Групп дублей: " << groups.size() << "\n\n";

        size_t shown = std::min(groups.size(), kShownGroups);
        for (size_t index = 0; index < shown; ++index)
        {
            print_group(index + 1, groups[index], clients);
        }
        if (shown < groups.size())
        {
            print_warn("Показаны первые " + std::to_string(shown) + " групп. Объедините их и обновите список.");
        }

        std::cout << "  1 — объединить группу, 2 — обновить, 0 — назад\n";
        std::string command = read_text("  Команда: ");
        if (command.empty() || command == "0")
        {
            return;
        }
        if (command != "1")
        {
            print_warn("Неизвестная команда.");
            pause_screen();
            continue;
        }

        int number = read_int("  Номер группы: ", 1, static_cast<int>(shown));
        const DuplicateGroup& group = groups[static_cast<size_t>(number - 1)];
        std::cout << "  Выберите основную запись, в неё вольются остальные:\n";
        print_members(group, clients, true);
        int choice = read_int("  Номер основной записи: ", 1, static_cast<int>(group.member_ids.size()));
        int main_id = group.member_ids[static_cast<size_t>(choice - 1)];
        if (!ask_yes_no("Объединить группу в запись #" + std::to_string(main_id) + "?"))
        {
            continue;
        }
        if (merge_group(db, user, group, main_id, error))
        {
            print_ok("Записи объединены, заказы и журнал перенесены в #" + std::to_string(main_id) + ".");
        }
        else
        {
            print_error("Объединение не выполнено: " + error);
        }
        pause_screen();
    }
}
