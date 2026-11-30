// Назначение: денежные расчёты (копейки) и проценты скидки.
// Автор: студент, 30.11.2026.

#pragma once

#include <string>

long long parse_money(const std::string& text, bool& ok);
int parse_percent(const std::string& text, bool& ok);
std::string format_money(long long cents);
std::string format_percent(int hundredths);
long long final_price(long long price_cents, int discount_hundredths);
std::string money_to_sql(long long cents);
std::string percent_to_sql(int hundredths);
long long money_from_sql(const std::string& text);
int percent_from_sql(const std::string& text);
