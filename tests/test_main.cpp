// Назначение: запуск всех модульных тестов (ИС-02).
// Автор: студент, 30.11.2026.

#include "test_framework.h"

#include <windows.h>

#include <iostream>

int main()
{
    SetConsoleOutputCP(CP_UTF8);
    TestRunner runner;

    std::cout << "Деньги и скидки\n";
    run_money_tests(runner);
    std::cout << "\nДаты\n";
    run_dates_tests(runner);
    std::cout << "\nСтроки\n";
    run_text_tests(runner);
    std::cout << "\nПароли и коды\n";
    run_security_tests(runner);
    std::cout << "\nПоиск дублей клиентов\n";
    run_duplicates_tests(runner);
    std::cout << "\nПравила очистки данных\n";
    run_import_rules_tests(runner);

    int total = runner.passed + runner.failed;
    std::cout << "\nВсего проверок: " << total << ", пройдено: " << runner.passed
              << ", не пройдено: " << runner.failed << "\n";
    return runner.failed == 0 ? 0 : 1;
}
