// Назначение: простой набор проверок для модульных тестов без внешних библиотек.
// Автор: студент, 30.11.2026.

#pragma once

#include <iostream>
#include <string>

struct TestRunner
{
    int passed = 0;
    int failed = 0;

    void check(bool condition, const std::string& name)
    {
        if (condition)
        {
            ++passed;
            std::cout << "  [ok]   " << name << "\n";
            return;
        }
        ++failed;
        std::cout << "  [FAIL] " << name << "\n";
    }

    void equal_text(const std::string& actual, const std::string& expected, const std::string& name)
    {
        bool ok = actual == expected;
        if (!ok)
        {
            std::cout << "         получено: \"" << actual << "\", ожидалось: \"" << expected << "\"\n";
        }
        check(ok, name);
    }

    void equal_int(long long actual, long long expected, const std::string& name)
    {
        bool ok = actual == expected;
        if (!ok)
        {
            std::cout << "         получено: " << actual << ", ожидалось: " << expected << "\n";
        }
        check(ok, name);
    }
};

void run_money_tests(TestRunner& runner);
void run_dates_tests(TestRunner& runner);
void run_text_tests(TestRunner& runner);
void run_security_tests(TestRunner& runner);
void run_duplicates_tests(TestRunner& runner);
void run_import_rules_tests(TestRunner& runner);
