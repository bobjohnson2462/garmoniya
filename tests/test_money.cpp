// Назначение: модульные тесты денежных расчётов.
// Автор: студент, 30.11.2026.

#include "test_framework.h"

#include "money.h"

void run_money_tests(TestRunner& runner)
{
    bool ok = false;

    runner.equal_int(parse_money("18990.50", ok), 1899050, "цена 18990.50 перевод в копейки");
    runner.check(ok, "цена 18990.50 разобрана без ошибки");
    runner.equal_int(parse_money("1 234,56", ok), 123456, "цена с пробелом и запятой");
    runner.equal_int(parse_money("12.5", ok), 1250, "одна цифра после запятой");
    runner.equal_int(parse_money("0", ok), 0, "нулевая цена");
    parse_money("abc", ok);
    runner.check(!ok, "текст вместо цены отклонён");

    runner.equal_text(format_money(1899050), "18 990,50 руб.", "вывод цены с группировкой разрядов");
    runner.equal_text(format_money(0), "0,00 руб.", "вывод нулевой цены");
    runner.equal_text(format_percent(2550), "25,50%", "вывод скидки 25,50%");

    runner.equal_int(final_price(10000, 2500), 7500, "цена со скидкой 25%");
    runner.equal_int(final_price(10000, 10000), 0, "скидка 100% даёт ноль");
    runner.equal_int(final_price(999, 3333), 666, "округление итоговой цены");

    runner.equal_text(money_to_sql(1899050), "18990.50", "цена для SQL");
    runner.equal_int(money_from_sql("18990.5000"), 1899050, "цена из SQL");
    runner.equal_text(percent_to_sql(2550), "25.50", "скидка для SQL");
    runner.equal_int(percent_from_sql("25.5000"), 2550, "скидка из SQL");

    runner.equal_int(parse_percent("100", ok), 10000, "скидка 100% разобрана");
    parse_percent("125", ok);
    runner.check(!ok, "скидка больше 100% отклонена");
}
