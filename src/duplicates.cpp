// Назначение: поиск дублей клиентов (телефон, email, ФИО + дата рождения; транзитивно).
// Автор: студент, 30.11.2026.

#include "duplicates.h"

#include "import_rules.h"

#include <algorithm>
#include <map>

namespace
{
int find_root(std::vector<int>& parent, int index)
{
    while (parent[index] != index)
    {
        parent[index] = parent[parent[index]];
        index = parent[index];
    }
    return index;
}

void unite(std::vector<int>& parent, std::vector<int>& rank, int left, int right)
{
    left = find_root(parent, left);
    right = find_root(parent, right);
    if (left == right)
    {
        return;
    }
    if (rank[left] < rank[right])
    {
        std::swap(left, right);
    }
    parent[right] = left;
    if (rank[left] == rank[right])
    {
        ++rank[left];
    }
}

void merge_keys(const std::map<std::string, std::vector<int>>& keys, std::vector<int>& parent,
                std::vector<int>& rank)
{
    for (const auto& entry : keys)
    {
        for (size_t index = 1; index < entry.second.size(); ++index)
        {
            unite(parent, rank, entry.second[0], entry.second[index]);
        }
    }
}

void add_reasons(const std::map<std::string, std::vector<int>>& keys, const std::string& prefix,
                 std::vector<int>& parent, std::map<int, DuplicateGroup>& groups)
{
    for (const auto& entry : keys)
    {
        if (entry.second.size() < 2)
        {
            continue;
        }
        int root = find_root(parent, entry.second[0]);
        groups[root].reasons.push_back(prefix + entry.first);
    }
}
} // namespace

std::vector<DuplicateGroup> find_duplicates(const std::vector<ClientRecord>& clients)
{
    const int count = static_cast<int>(clients.size());
    std::vector<int> parent(static_cast<size_t>(count));
    std::vector<int> rank(static_cast<size_t>(count), 0);
    for (int index = 0; index < count; ++index)
    {
        parent[static_cast<size_t>(index)] = index;
    }

    std::map<std::string, std::vector<int>> phones;
    std::map<std::string, std::vector<int>> emails;
    std::map<std::string, std::vector<int>> names;
    for (int index = 0; index < count; ++index)
    {
        const ClientRecord& client = clients[static_cast<size_t>(index)];
        if (!client.phone_norm.empty())
        {
            phones[client.phone_norm].push_back(index);
        }
        if (!client.email_norm.empty())
        {
            emails[client.email_norm].push_back(index);
        }
        if (!client.full_name.empty() && !client.birth_date.empty())
        {
            names[norm_name(client.full_name) + "|" + client.birth_date].push_back(index);
        }
    }

    merge_keys(phones, parent, rank);
    merge_keys(emails, parent, rank);
    merge_keys(names, parent, rank);

    std::map<int, DuplicateGroup> groups;
    for (int index = 0; index < count; ++index)
    {
        int root = find_root(parent, index);
        groups[root].member_ids.push_back(clients[static_cast<size_t>(index)].id);
    }

    add_reasons(phones, "телефон ", parent, groups);
    add_reasons(emails, "email ", parent, groups);
    for (const auto& entry : names)
    {
        if (entry.second.size() < 2)
        {
            continue;
        }
        const ClientRecord& client = clients[static_cast<size_t>(entry.second[0])];
        int root = find_root(parent, entry.second[0]);
        groups[root].reasons.push_back("ФИО и дата рождения: " + client.full_name + ", " + client.birth_date);
    }

    std::vector<DuplicateGroup> result;
    for (auto& entry : groups)
    {
        if (entry.second.member_ids.size() < 2)
        {
            continue;
        }
        std::sort(entry.second.member_ids.begin(), entry.second.member_ids.end());
        result.push_back(entry.second);
    }
    std::sort(result.begin(), result.end(),
              [](const DuplicateGroup& left, const DuplicateGroup& right)
              { return left.member_ids.front() < right.member_ids.front(); });
    return result;
}
