# ПД-04. Листинги ключевых модулей

По согласованию с руководителем практики выбраны три модуля:

1. `src/duplicates.cpp` — алгоритм объединения дублей клиентов (АЛ-03);
2. `src/orders_write.cpp` — транзакционная запись заказов и остатков (ДН-03, ФТ-21, ФТ-22);
3. `src_sys/sys_win.c` — системный модуль на C: опрос компьютера, диски и принтеры (СМ-01).

## 1. src/duplicates.cpp

````cpp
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
````

## 2. src/orders_write.cpp

````cpp
// Назначение: операции изменения заказа: создание, редактирование, удаление.
// Автор: студент, 30.11.2026.

#include "orders.h"

#include "orders_internal.h"

#include "journal.h"
#include "money.h"

#include <string>
#include <vector>

bool order_create(Db& db, Order& order, int user_id, History& history, std::string& error)
{
    if (!validate_order(order, error))
    {
        return false;
    }
    bool exists = false;
    if (!order_number_exists(db, order.number, 0, exists, error))
    {
        return false;
    }
    if (exists)
    {
        error = "Номер заказа " + order.number + " уже используется.";
        return false;
    }
    if (!order_check_stock(db, order, nullptr, error))
    {
        return false;
    }

    if (!db.begin(error))
    {
        return false;
    }
    Params header;
    header.push_back(order.number);
    header.push_back(std::to_string(order.status_id));
    header.push_back(std::to_string(order.pickup_id));
    header.push_back(std::to_string(order.customer_id));
    header.push_back(order.order_date);
    header.push_back(order.delivery_date.empty() ? Param() : Param(order.delivery_date));
    header.push_back(order.pickup_code);
    header.push_back(money_to_sql(order.total_cents));
    Rows rows;
    const char* sql =
        "INSERT INTO shop_order (order_number, id_order_status, id_pickup_point, id_customer, order_date, "
        "delivery_date, pickup_code, total_amount) OUTPUT INSERTED.id_order VALUES (?, ?, ?, ?, ?, ?, ?, ?)";
    if (!db.query_params(sql, header, rows, error))
    {
        std::string ignored;
        db.rollback(ignored);
        return false;
    }
    order.id = std::stoi(rows[0][0]);

    std::vector<DbStatement> statements;
    for (const auto& line : order.lines)
    {
        statements.push_back(line_insert_statement(order.id, line));
    }
    append_stock(statements, order.lines, -1);
    for (const auto& statement : statements)
    {
        if (!exec_statement(db, statement, error))
        {
            std::string ignored;
            db.rollback(ignored);
            return false;
        }
    }
    if (!db.commit(error))
    {
        return false;
    }

    DbCommand command;
    command.title = "Добавление заказа " + order.number;
    append_stock(command.undo, order.lines, 1);
    command.undo.push_back({"DELETE FROM shop_order WHERE id_order = ?", Params{std::to_string(order.id)}});
    command.redo = restore_order_statements(order);
    append_stock(command.redo, order.lines, -1);
    history.remember(command);
    journal_add(db, user_id, "Добавление", "Заказ", order.number, order.customer_name);
    return true;
}

bool order_update(Db& db, const Order& original, const Order& updated, int user_id, History& history,
                  std::string& error)
{
    Order edited = updated;
    if (!validate_order(edited, error))
    {
        return false;
    }
    bool exists = false;
    if (!order_number_exists(db, edited.number, original.id, exists, error))
    {
        return false;
    }
    if (exists)
    {
        error = "Номер заказа " + edited.number + " уже используется.";
        return false;
    }
    if (!order_check_stock(db, edited, &original, error))
    {
        return false;
    }

    std::vector<DbStatement> redo;
    append_stock(redo, original.lines, 1);
    std::vector<DbStatement> restored = restore_order_statements(edited);
    redo.insert(redo.end(), restored.begin(), restored.end());
    append_stock(redo, edited.lines, -1);
    if (!run_statements(db, redo, error))
    {
        return false;
    }

    std::vector<DbStatement> undo;
    append_stock(undo, edited.lines, 1);
    restored = restore_order_statements(original);
    undo.insert(undo.end(), restored.begin(), restored.end());
    append_stock(undo, original.lines, -1);

    DbCommand command;
    command.title = "Изменение заказа " + edited.number;
    command.undo = undo;
    command.redo = redo;
    history.remember(command);
    journal_add(db, user_id, "Редактирование", "Заказ", edited.number, edited.customer_name);
    return true;
}

bool order_delete(Db& db, int order_id, int user_id, History& history, std::string& error)
{
    Order order;
    if (!order_load(db, order_id, order, error))
    {
        return false;
    }
    std::vector<DbStatement> redo;
    append_stock(redo, order.lines, 1);
    redo.push_back({"DELETE FROM shop_order WHERE id_order = ?", Params{std::to_string(order.id)}});
    if (!run_statements(db, redo, error))
    {
        return false;
    }

    DbCommand command;
    command.title = "Удаление заказа " + order.number;
    command.undo = restore_order_statements(order);
    append_stock(command.undo, order.lines, -1);
    command.redo = redo;
    history.remember(command);
    journal_add(db, user_id, "Удаление", "Заказ", order.number, order.customer_name);
    return true;
}
````

## 3. src_sys/sys_win.c

````c
/* Назначение: системный модуль: сведения о компьютере, диски и принтеры.
 * Автор: студент, 30.11.2026.
 */

#define _CRT_SECURE_NO_WARNINGS
#include "sys_api.h"
#include "sys_internal.h"

#include <windows.h>
#include <winspool.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>


void sys_copy_wide(wchar_t* dst, int cap, const wchar_t* src)
{
    if (dst == NULL || cap <= 0)
    {
        return;
    }
    if (src == NULL)
    {
        dst[0] = 0;
        return;
    }
    wcsncpy(dst, src, (size_t)cap - 1);
    dst[cap - 1] = 0;
}

void sys_trim_wide(wchar_t* text)
{
    wchar_t* start = text;
    while (*start == L' ' || *start == L'\t' || *start == L'\r' || *start == L'\n')
    {
        ++start;
    }
    if (start != text)
    {
        memmove(text, start, (wcslen(start) + 1) * sizeof(wchar_t));
    }
    size_t length = wcslen(text);
    while (length > 0)
    {
        wchar_t ch = text[length - 1];
        if (ch == L' ' || ch == L'\t' || ch == L'\r' || ch == L'\n')
        {
            text[length - 1] = 0;
            --length;
        }
        else
        {
            break;
        }
    }
}

int sys_collect_system(wchar_t* computer, int computer_cap, wchar_t* os, int os_cap, wchar_t* cpu, int cpu_cap,
                       int* cores)
{
    wchar_t buffer[MAX_PATH] = {0};
    DWORD size = MAX_PATH;
    if (!GetComputerNameExW(ComputerNameDnsHostname, buffer, &size))
    {
        sys_copy_wide(buffer, MAX_PATH, L"не определено");
    }
    sys_copy_wide(computer, computer_cap, buffer);

    wchar_t product[256] = {0};
    DWORD product_size = sizeof(product);
    if (RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", L"ProductName",
                     RRF_RT_REG_SZ, NULL, product, &product_size) != ERROR_SUCCESS)
    {
        sys_copy_wide(product, 256, L"Windows");
    }
    wchar_t build[64] = {0};
    DWORD build_size = sizeof(build);
    if (RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", L"CurrentBuild",
                     RRF_RT_REG_SZ, NULL, build, &build_size) == ERROR_SUCCESS)
    {
        size_t length = wcslen(product);
        swprintf(product + length, 256 - length, L" (сборка %ls)", build);
    }
    sys_copy_wide(os, os_cap, product);

    wchar_t processor[256] = {0};
    DWORD processor_size = sizeof(processor);
    if (RegGetValueW(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", L"ProcessorNameString",
                     RRF_RT_REG_SZ, NULL, processor, &processor_size) != ERROR_SUCCESS)
    {
        sys_copy_wide(processor, 256, L"не определено");
    }
    sys_trim_wide(processor);
    sys_copy_wide(cpu, cpu_cap, processor);

    DWORD count = GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
    *cores = count > 0 ? (int)count : 1;
    return SYS_OK;
}

int sys_enum_disks(SysDisk* disks, int max_count)
{
    int count = 0;
    for (wchar_t letter = L'A'; letter <= L'Z' && count < max_count; ++letter)
    {
        wchar_t root[4] = {letter, L':', L'\\', 0};
        if (GetDriveTypeW(root) != DRIVE_FIXED)
        {
            continue;
        }
        wchar_t fs[32] = {0};
        if (!GetVolumeInformationW(root, NULL, 0, NULL, NULL, NULL, fs, 32))
        {
            sys_copy_wide(fs, 32, L"неизвестна");
        }
        ULARGE_INTEGER free_bytes;
        ULARGE_INTEGER total_bytes;
        if (!GetDiskFreeSpaceExW(root, &free_bytes, &total_bytes, NULL))
        {
            continue;
        }
        SysDisk* disk = &disks[count];
        memset(disk, 0, sizeof(*disk));
        sys_copy_wide(disk->name, 16, root);
        sys_copy_wide(disk->fs, 32, fs);
        disk->total_bytes = (long long)total_bytes.QuadPart;
        disk->free_bytes = (long long)free_bytes.QuadPart;
        ++count;
    }
    return count;
}

int sys_enum_printers(SysPrinter* printers, int max_count)
{
    DWORD needed = 0;
    DWORD returned = 0;
    if (EnumPrintersW(PRINTER_ENUM_LOCAL | PRINTER_ENUM_CONNECTIONS, NULL, 4, NULL, 0, &needed, &returned) ||
        GetLastError() != ERROR_INSUFFICIENT_BUFFER)
    {
        return 0;
    }
    BYTE* buffer = (BYTE*)malloc(needed);
    if (buffer == NULL)
    {
        return -1;
    }
    if (!EnumPrintersW(PRINTER_ENUM_LOCAL | PRINTER_ENUM_CONNECTIONS, NULL, 4, buffer, needed, &needed, &returned))
    {
        free(buffer);
        return -1;
    }
    wchar_t default_name[256] = {0};
    DWORD default_size = 256;
    BOOL has_default = GetDefaultPrinterW(default_name, &default_size);

    int count = 0;
    PRINTER_INFO_4W* info = (PRINTER_INFO_4W*)buffer;
    for (DWORD index = 0; index < returned && count < max_count; ++index)
    {
        memset(&printers[count], 0, sizeof(printers[count]));
        sys_copy_wide(printers[count].name, 256, info[index].pPrinterName);
        printers[count].is_default = has_default && wcscmp(default_name, info[index].pPrinterName) == 0 ? 1 : 0;
        ++count;
    }
    free(buffer);
    return count;
}

````
