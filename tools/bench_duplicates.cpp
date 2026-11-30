// Назначение: генератор тестовых данных и замеры алгоритма поиска дублей (АЛ-04, АЛ-05).
// Автор: студент, 30.11.2026.

#include "duplicates.h"

#include <windows.h>

#include <chrono>
#include <cstdio>
#include <iomanip>
#include <iostream>
#include <random>
#include <string>
#include <vector>

namespace
{
struct MeasureResult
{
    int groups = 0;
    size_t members = 0;
    double best_ms = 0.0;
};

std::string birth_for(int index)
{
    int year = 1950 + index % 60;
    int month = index % 12 + 1;
    int day = index % 28 + 1;
    char buffer[16];
    std::snprintf(buffer, sizeof(buffer), "%04d-%02d-%02d", year, month, day);
    return buffer;
}

std::vector<ClientRecord> make_clients(int size, unsigned seed)
{
    std::mt19937 rng(seed);
    std::vector<ClientRecord> clients;
    clients.reserve(static_cast<size_t>(size));
    for (int index = 0; index < size; ++index)
    {
        ClientRecord client;
        client.id = index + 1;
        client.full_name = "Клиент " + std::to_string(index);
        client.phone_norm = "79" + std::to_string(100000000 + index);
        client.email_norm = "client" + std::to_string(index) + "@mail.test";
        client.birth_date = birth_for(index);
        if (index > 0 && index % 10 == 0)
        {
            client.phone_norm = clients[static_cast<size_t>(rng() % static_cast<unsigned>(index))].phone_norm;
        }
        if (index > 0 && index % 15 == 0)
        {
            client.email_norm = clients[static_cast<size_t>(rng() % static_cast<unsigned>(index))].email_norm;
        }
        if (index > 0 && index % 21 == 0)
        {
            const ClientRecord& source = clients[static_cast<size_t>(rng() % static_cast<unsigned>(index))];
            client.full_name = source.full_name;
            client.birth_date = source.birth_date;
        }
        clients.push_back(client);
    }
    return clients;
}

MeasureResult measure(const std::vector<ClientRecord>& clients, int repeats)
{
    MeasureResult result;
    for (int run = 0; run < repeats; ++run)
    {
        auto start = std::chrono::steady_clock::now();
        std::vector<DuplicateGroup> groups = find_duplicates(clients);
        auto finish = std::chrono::steady_clock::now();
        double elapsed = std::chrono::duration<double, std::milli>(finish - start).count();
        if (run == 0)
        {
            result.groups = static_cast<int>(groups.size());
            for (const auto& group : groups)
            {
                result.members += group.member_ids.size();
            }
            result.best_ms = elapsed;
        }
        else if (elapsed < result.best_ms)
        {
            result.best_ms = elapsed;
        }
    }
    return result;
}

bool same_client(const ClientRecord& left, const ClientRecord& right)
{
    bool phone_equal = !left.phone_norm.empty() && left.phone_norm == right.phone_norm;
    bool email_equal = !left.email_norm.empty() && left.email_norm == right.email_norm;
    bool name_equal =
        !left.full_name.empty() && left.full_name == right.full_name && left.birth_date == right.birth_date;
    return phone_equal || email_equal || name_equal;
}

// Простой перебор всех пар — исходный вариант до оптимизации (О(n^2)).
double measure_naive(const std::vector<ClientRecord>& clients)
{
    auto start = std::chrono::steady_clock::now();
    size_t matches = 0;
    for (size_t left = 0; left < clients.size(); ++left)
    {
        for (size_t right = left + 1; right < clients.size(); ++right)
        {
            if (same_client(clients[left], clients[right]))
            {
                ++matches;
            }
        }
    }
    auto finish = std::chrono::steady_clock::now();
    double elapsed = std::chrono::duration<double, std::milli>(finish - start).count();
    std::cout << "  (пар совпадений при переборе: " << matches << ")\n";
    return elapsed;
}
} // namespace

int main()
{
    SetConsoleOutputCP(CP_UTF8);

    const int sizes[] = {500, 5000, 25000, 100000};
    const unsigned seed = 42;
    const int repeats = 3;

    std::cout << "Клиентов |   Групп | В группах | Время, мс (лучшее из " << repeats << ")\n";
    for (int size : sizes)
    {
        std::vector<ClientRecord> clients = make_clients(size, seed);
        MeasureResult result = measure(clients, repeats);
        std::cout << std::setw(8) << size << " | " << std::setw(7) << result.groups << " | " << std::setw(9)
                  << result.members << " | " << std::fixed << std::setprecision(1) << result.best_ms << "\n";
    }
    std::cout << "\nОграничение ТЗ: анализ до 100 000 клиентов не более 2000 мс.\n";

    const int naive_sizes[] = {500, 5000};
    std::cout << "\nСравнение с простым перебором пар (до оптимизации):\n";
    for (int size : naive_sizes)
    {
        std::vector<ClientRecord> clients = make_clients(size, seed);
        MeasureResult fast = measure(clients, 1);
        double naive_ms = measure_naive(clients);
        std::cout << std::setw(8) << size << " клиентов: перебор " << std::fixed << std::setprecision(1) << naive_ms
                  << " мс, индексы " << fast.best_ms << " мс, ускорение " << std::setprecision(1)
                  << naive_ms / (fast.best_ms > 0.0 ? fast.best_ms : 0.001) << "x\n";
    }
    return 0;
}
