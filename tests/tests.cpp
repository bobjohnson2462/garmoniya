// Назначение: модульные тесты бизнес-логики (деньги, даты, строки, пароли, дубли, правила импорта).
// Автор: студент, 30.11.2026.

#include <windows.h>

#include "app.h"

#include <iostream>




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




void run_text_tests(TestRunner& runner)
{
    runner.equal_text(trim("  abc \t"), "abc", "удаление пробелов по краям");
    runner.equal_text(trim("   "), "", "строка из пробелов становится пустой");
    runner.equal_text(lower_ascii("AbC1"), "abc1", "приведение латиницы к нижнему регистру");
    runner.check(iequals("Yamaha", "yAmAhA"), "сравнение без учёта регистра");

    std::vector<std::string> words = split_words("guitar  bass\tdrums");
    runner.equal_int(static_cast<long long>(words.size()), 3, "разбиение на слова");

    runner.equal_text(normalize_phone("8 (999) 123-45-67"), "79991234567", "телефон с 8 и разделителями");
    runner.equal_text(normalize_phone("+7 999 123 45 67"), "79991234567", "телефон с +7 и пробелами");
    runner.equal_text(normalize_email(" Test@Mail.RU "), "test@mail.ru", "email приводится к нижнему регистру");

    runner.equal_text(to_utf8(to_wide("Гитара")), "Гитара", "преобразование UTF-8 в UTF-16 и обратно");
}




void run_security_tests(TestRunner& runner)
{
    PasswordHash hash;
    runner.check(make_password_hash("secret123", hash), "хэш пароля создан");
    runner.check(hash.salt_hex.size() == 32, "соль длиной 16 байт");
    runner.check(hash.hash_hex.size() == 64, "хэш длиной 32 байта");
    runner.check(verify_password("secret123", hash.salt_hex, hash.hash_hex), "верный пароль подтверждён");
    runner.check(!verify_password("secret124", hash.salt_hex, hash.hash_hex), "неверный пароль отклонён");
    runner.check(!verify_password("secret123", "0", hash.hash_hex), "повреждённая соль отклонена");

    std::string code = random_code(6);
    bool digits_only = code.size() == 6;
    for (char ch : code)
    {
        if (ch < '0' || ch > '9')
        {
            digits_only = false;
        }
    }
    runner.check(digits_only, "код получения из 6 цифр");

    const unsigned char bytes[] = {0x0A, 0xFF};
    runner.equal_text(hex_encode(bytes, sizeof(bytes)), "0aff", "шестнадцатеричное кодирование");
}





namespace
{
ClientRecord make_client(int id, const std::string& name, const std::string& phone, const std::string& email,
                         const std::string& birth)
{
    ClientRecord client;
    client.id = id;
    client.full_name = name;
    client.phone_norm = phone;
    client.email_norm = email;
    client.birth_date = birth;
    return client;
}
} // namespace

void run_duplicates_tests(TestRunner& runner)
{
    runner.check(find_duplicates({}).empty(), "пустой список клиентов");

    std::vector<ClientRecord> single = {make_client(1, "Иванов Иван", "79990000001", "ivan@mail.ru", "1990-01-01")};
    runner.check(find_duplicates(single).empty(), "один клиент без дублей");

    std::vector<ClientRecord> phones = {
        make_client(1, "Иванов Иван", "79990000001", "ivan@mail.ru", "1990-01-01"),
        make_client(2, "Петров Пётр", "79990000001", "petr@mail.ru", "1985-05-05")};
    std::vector<DuplicateGroup> phone_groups = find_duplicates(phones);
    runner.equal_int(static_cast<long long>(phone_groups.size()), 1, "совпадение телефона даёт группу");
    runner.equal_int(static_cast<long long>(phone_groups[0].member_ids.size()), 2, "в группе две записи");
    runner.check(!phone_groups[0].reasons.empty() && phone_groups[0].reasons[0].find("телефон") == 0,
                 "причина группы — телефон");

    std::vector<ClientRecord> emails = {
        make_client(1, "Иванов Иван", "79990000001", "same@mail.ru", "1990-01-01"),
        make_client(2, "Петров Пётр", "79990000002", "same@mail.ru", "1985-05-05")};
    runner.equal_int(static_cast<long long>(find_duplicates(emails).size()), 1, "совпадение email даёт группу");

    std::vector<ClientRecord> names = {
        make_client(1, "Иванов Иван", "79990000001", "ivan@mail.ru", "1990-01-01"),
        make_client(2, "Иванов Иван", "79990000002", "petr@mail.ru", "1990-01-01")};
    runner.equal_int(static_cast<long long>(find_duplicates(names).size()), 1, "ФИО и дата рождения дают группу");

    std::vector<ClientRecord> names_diff_birth = {
        make_client(1, "Иванов Иван", "79990000001", "ivan@mail.ru", "1990-01-01"),
        make_client(2, "Иванов Иван", "79990000002", "petr@mail.ru", "1991-01-01")};
    runner.check(find_duplicates(names_diff_birth).empty(), "одинаковое ФИО при разных датах не дубль");

    std::vector<ClientRecord> chain = {
        make_client(1, "Иванов Иван", "79990000001", "ivan@mail.ru", "1990-01-01"),
        make_client(2, "Петров Пётр", "79990000001", "petr@mail.ru", "1985-05-05"),
        make_client(3, "Сидоров Сидор", "79990000003", "petr@mail.ru", "1980-03-03")};
    std::vector<DuplicateGroup> chain_groups = find_duplicates(chain);
    runner.equal_int(static_cast<long long>(chain_groups.size()), 1, "транзитивность объединяет цепочку");
    runner.equal_int(static_cast<long long>(chain_groups[0].member_ids.size()), 3, "в транзитивной группе три записи");

    std::vector<ClientRecord> empty_keys = {
        make_client(1, "Иванов Иван", "", "", ""),
        make_client(2, "Петров Пётр", "", "", "")};
    runner.check(find_duplicates(empty_keys).empty(), "пустые телефон и email не объединяют записи");

    std::vector<ClientRecord> two_groups = {
        make_client(9, "Сидоров Сидор", "79990000009", "sidor@mail.ru", "1980-03-03"),
        make_client(4, "Иванов Иван", "79990000004", "ivan@mail.ru", "1990-01-01"),
        make_client(2, "Петров Пётр", "79990000004", "petr@mail.ru", "1985-05-05"),
        make_client(7, "Сидоров Сидор", "79990000009", "sidor2@mail.ru", "1980-03-03")};
    std::vector<DuplicateGroup> sorted_groups = find_duplicates(two_groups);
    runner.equal_int(static_cast<long long>(sorted_groups.size()), 2, "две независимые группы");
    runner.equal_int(sorted_groups[0].member_ids.front(), 2, "группы упорядочены по первому идентификатору");
    runner.equal_int(sorted_groups[0].member_ids.back(), 4, "идентификаторы в группе возрастают");

    std::vector<ClientRecord> case_names = {
        make_client(1, "ПЁТРОВ ПЁТР", "79990000001", "petr@mail.ru", "1985-05-05"),
        make_client(2, "петров петр", "79990000002", "petr2@mail.ru", "1985-05-05")};
    runner.equal_int(static_cast<long long>(find_duplicates(case_names).size()), 1,
                     "регистр и буква ё не мешают совпадению ФИО");
}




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
