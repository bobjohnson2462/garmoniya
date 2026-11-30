// Назначение: модульные тесты правил очистки данных заказчика (ДН-04).
// Автор: студент, 30.11.2026.

#include "test_framework.h"

#include "import_rules.h"

void run_import_rules_tests(TestRunner& runner)
{
    runner.equal_text(collapse_spaces("  Иванов   Иван "), "Иванов Иван", "схлопывание пробелов");
    runner.equal_text(utf8_lower("ПРИВЕТ"), "привет", "кириллица в нижний регистр");
    runner.equal_text(norm_name(" Кузнецов  Пётр "), "кузнецов петр", "нормализация ФИО с буквой ё");
    runner.equal_text(norm_address("ул. Ленина, д. 5"), "ул ленина д 5", "нормализация адреса");
    runner.equal_text(clean_article(" g-001 "), "G-001", "артикул в верхнем регистре без пробелов");

    long long cents = 0;
    runner.check(parse_rub("18 990,50 руб.", cents) && cents == 1899050, "цена в рублях с разделителями");
    runner.check(!parse_rub("руб.", cents), "цена без цифр отклонена");

    int value = 0;
    runner.check(parse_int_any("+42", value) && value == 42, "целое число со знаком плюс");
    runner.check(!parse_int_any("4a", value), "нечисловое значение отклонено");

    int hundredths = 0;
    bool clamped = false;
    runner.check(parse_percent_any("125 %", hundredths, clamped) && hundredths == 10000 && clamped,
                 "скидка 125% ограничена 100%");

    runner.equal_text(clean_role("Администратор"), "admin", "роль приведена к admin");
    runner.equal_text(clean_role("неизвестно"), "", "неизвестная роль отклонена");
    runner.equal_text(clean_gender("Ж"), "ж", "пол приведён к ж");

    runner.equal_text(clean_phone("8 (916) 223-34-44"), "+79162233444", "телефон приведён к +7");
    runner.equal_text(clean_phone("123"), "", "короткий телефон отклонён");
    runner.equal_text(clean_email(" Test@Mail.RU "), "test@mail.ru", "email приведён к нижнему регистру");
    runner.equal_text(clean_email("bad@"), "", "email без домена отклонён");

    std::string iso;
    runner.check(parse_date_any("31.12.2024", iso) && iso == "2024-12-31", "дата из файла заказчика");
    runner.check(parse_datetime_any("2024-12-31 14:05:06", iso) && iso == "2024-12-31 14:05:06",
                 "дата и время из файла заказчика");
    runner.equal_text(clean_order_number("№ 000123"), "123", "номер заказа без ведущих нулей");

    std::vector<std::pair<std::string, int>> lines;
    bool composition = parse_composition("GITAR001 x2; STRUNY02 3", lines);
    runner.check(composition && lines.size() == 2, "состав заказа разобран");
    runner.check(composition && lines[0].first == "GITAR001" && lines[0].second == 2, "первая позиция состава");
    runner.check(!parse_composition("музыка", lines), "состав без артикулов отклонён");

    runner.equal_text(clean_device("Аудиоустройство вывода"), "Аудио-вывод", "устройство приведено к типу");
    runner.equal_text(clean_event("Сигнал воспроизведён"), "Сигнал воспроизведён", "событие устройства распознано");

    int hz = 0;
    runner.check(parse_tone_hz("440 Гц", hz) && hz == 440, "тональность 440 Гц");
    runner.check(!parse_tone_hz("5", hz), "слишком низкая тональность отклонена");
    runner.equal_int(extract_duration_ms("длительность 500 мс"), 500, "длительность сигнала из комментария");
}
