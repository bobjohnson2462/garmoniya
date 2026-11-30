// Назначение: поиск дублей клиентов (телефон, email, ФИО + дата рождения; транзитивно).
// Автор: студент, 30.11.2026.

#pragma once

#include <string>
#include <vector>

struct ClientRecord
{
    int id = 0;
    std::string full_name;
    std::string phone_norm;
    std::string email_norm;
    std::string birth_date;
};

struct DuplicateGroup
{
    std::vector<int> member_ids;
    std::vector<std::string> reasons;
};

// Группы из двух и более записей. Порядок устойчивый: по первому идентификатору группы.
std::vector<DuplicateGroup> find_duplicates(const std::vector<ClientRecord>& clients);
