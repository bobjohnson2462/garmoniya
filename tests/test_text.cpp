// Назначение: модульные тесты строковых функций.
// Автор: студент, 30.11.2026.

#include "test_framework.h"

#include "text.h"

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
