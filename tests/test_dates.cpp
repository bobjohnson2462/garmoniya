// Назначение: модульные тесты разбора и вывода дат.
// Автор: студент, 30.11.2026.

#include "test_framework.h"

#include "dates.h"

void run_dates_tests(TestRunner& runner)
{
    std::string iso;

    runner.check(parse_date_ddmmyyyy("31.12.2024", iso) && iso == "2024-12-31", "дата 31.12.2024");
    runner.check(parse_date_ddmmyyyy("29.02.2024", iso) && iso == "2024-02-29", "29 февраля високосного года");
    runner.check(!parse_date_ddmmyyyy("29.02.2023", iso), "29 февраля невисокосного года отклонено");
    runner.check(!parse_date_ddmmyyyy("31.02.2024", iso), "31 февраля отклонено");
    runner.check(!parse_date_ddmmyyyy("12.13.2024", iso), "месяц 13 отклонён");
    runner.check(parse_date_ddmmyyyy("2024-12-31", iso) && iso == "2024-12-31", "дата в формате ISO");
    runner.check(!parse_date_ddmmyyyy("31.12", iso), "неполная дата отклонена");

    runner.equal_text(iso_to_display("2024-12-31"), "31.12.2024", "дата для интерфейса");
    runner.equal_text(iso_to_display("плохо"), "—", "некорректная дата для интерфейса");

    std::string today = today_iso();
    runner.check(today.size() == 10 && today[4] == '-' && today[7] == '-', "текущая дата в формате БД");

    std::string stamp = timestamp_for_file();
    runner.check(stamp.size() == 19 && stamp[10] == '_', "метка времени для имени файла");
}
