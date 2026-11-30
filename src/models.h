// Назначение: структуры предметной области.
// Автор: студент, 30.11.2026.

#pragma once

#include <string>
#include <vector>

struct User
{
    int id = 0;
    std::string login;
    std::string role;
    std::string full_name;

    bool is_guest() const
    {
        return role == "guest";
    }
};

struct RefItem
{
    int id = 0;
    std::string name;
};

struct Item
{
    int id = 0;
    std::string article;
    int category_id = 0;
    std::string category;
    std::string name;
    std::string description;
    int manufacturer_id = 0;
    std::string manufacturer;
    int supplier_id = 0;
    std::string supplier;
    long long price_cents = 0;
    int unit_id = 0;
    std::string unit;
    int stock_qty = 0;
    int discount_hundredths = 0;
    std::string image_path;
};

struct OrderLine
{
    int item_id = 0;
    std::string article;
    std::string name;
    int quantity = 0;
    long long unit_price_cents = 0;
    int discount_hundredths = 0;
    std::string unit;
};

struct Order
{
    int id = 0;
    std::string number;
    int status_id = 0;
    std::string status;
    int pickup_id = 0;
    std::string pickup_address;
    int customer_id = 0;
    std::string customer_name;
    std::string order_date;
    std::string delivery_date;
    std::string pickup_code;
    long long total_cents = 0;
    std::vector<OrderLine> lines;
};
