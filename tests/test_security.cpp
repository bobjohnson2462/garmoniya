// Назначение: модульные тесты хэширования паролей и случайных кодов.
// Автор: студент, 30.11.2026.

#include "test_framework.h"

#include "security.h"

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
