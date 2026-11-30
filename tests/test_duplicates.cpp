// Назначение: модульные тесты алгоритма поиска дублей клиентов (АЛ-03).
// Автор: студент, 30.11.2026.

#include "test_framework.h"

#include "duplicates.h"

#include <string>
#include <vector>

namespace
{
ClientRecord make_client(int id, const std::string& name, const std::string& phone, const std::string& email,
                         const std::string& birth)
{
    ClientRecord client;
    client.id = id;
    client.full_name = name;
    client.phone_norm = phone;
    client.email_norm = email;
    client.birth_date = birth;
    return client;
}
} // namespace

void run_duplicates_tests(TestRunner& runner)
{
    runner.check(find_duplicates({}).empty(), "пустой список клиентов");

    std::vector<ClientRecord> single = {make_client(1, "Иванов Иван", "79990000001", "ivan@mail.ru", "1990-01-01")};
    runner.check(find_duplicates(single).empty(), "один клиент без дублей");

    std::vector<ClientRecord> phones = {
        make_client(1, "Иванов Иван", "79990000001", "ivan@mail.ru", "1990-01-01"),
        make_client(2, "Петров Пётр", "79990000001", "petr@mail.ru", "1985-05-05")};
    std::vector<DuplicateGroup> phone_groups = find_duplicates(phones);
    runner.equal_int(static_cast<long long>(phone_groups.size()), 1, "совпадение телефона даёт группу");
    runner.equal_int(static_cast<long long>(phone_groups[0].member_ids.size()), 2, "в группе две записи");
    runner.check(!phone_groups[0].reasons.empty() && phone_groups[0].reasons[0].find("телефон") == 0,
                 "причина группы — телефон");

    std::vector<ClientRecord> emails = {
        make_client(1, "Иванов Иван", "79990000001", "same@mail.ru", "1990-01-01"),
        make_client(2, "Петров Пётр", "79990000002", "same@mail.ru", "1985-05-05")};
    runner.equal_int(static_cast<long long>(find_duplicates(emails).size()), 1, "совпадение email даёт группу");

    std::vector<ClientRecord> names = {
        make_client(1, "Иванов Иван", "79990000001", "ivan@mail.ru", "1990-01-01"),
        make_client(2, "Иванов Иван", "79990000002", "petr@mail.ru", "1990-01-01")};
    runner.equal_int(static_cast<long long>(find_duplicates(names).size()), 1, "ФИО и дата рождения дают группу");

    std::vector<ClientRecord> names_diff_birth = {
        make_client(1, "Иванов Иван", "79990000001", "ivan@mail.ru", "1990-01-01"),
        make_client(2, "Иванов Иван", "79990000002", "petr@mail.ru", "1991-01-01")};
    runner.check(find_duplicates(names_diff_birth).empty(), "одинаковое ФИО при разных датах не дубль");

    std::vector<ClientRecord> chain = {
        make_client(1, "Иванов Иван", "79990000001", "ivan@mail.ru", "1990-01-01"),
        make_client(2, "Петров Пётр", "79990000001", "petr@mail.ru", "1985-05-05"),
        make_client(3, "Сидоров Сидор", "79990000003", "petr@mail.ru", "1980-03-03")};
    std::vector<DuplicateGroup> chain_groups = find_duplicates(chain);
    runner.equal_int(static_cast<long long>(chain_groups.size()), 1, "транзитивность объединяет цепочку");
    runner.equal_int(static_cast<long long>(chain_groups[0].member_ids.size()), 3, "в транзитивной группе три записи");

    std::vector<ClientRecord> empty_keys = {
        make_client(1, "Иванов Иван", "", "", ""),
        make_client(2, "Петров Пётр", "", "", "")};
    runner.check(find_duplicates(empty_keys).empty(), "пустые телефон и email не объединяют записи");

    std::vector<ClientRecord> two_groups = {
        make_client(9, "Сидоров Сидор", "79990000009", "sidor@mail.ru", "1980-03-03"),
        make_client(4, "Иванов Иван", "79990000004", "ivan@mail.ru", "1990-01-01"),
        make_client(2, "Петров Пётр", "79990000004", "petr@mail.ru", "1985-05-05"),
        make_client(7, "Сидоров Сидор", "79990000009", "sidor2@mail.ru", "1980-03-03")};
    std::vector<DuplicateGroup> sorted_groups = find_duplicates(two_groups);
    runner.equal_int(static_cast<long long>(sorted_groups.size()), 2, "две независимые группы");
    runner.equal_int(sorted_groups[0].member_ids.front(), 2, "группы упорядочены по первому идентификатору");
    runner.equal_int(sorted_groups[0].member_ids.back(), 4, "идентификаторы в группе возрастают");

    std::vector<ClientRecord> case_names = {
        make_client(1, "ПЁТРОВ ПЁТР", "79990000001", "petr@mail.ru", "1985-05-05"),
        make_client(2, "петров петр", "79990000002", "petr2@mail.ru", "1985-05-05")};
    runner.equal_int(static_cast<long long>(find_duplicates(case_names).size()), 1,
                     "регистр и буква ё не мешают совпадению ФИО");
}
