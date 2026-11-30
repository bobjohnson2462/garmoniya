// Назначение: хэширование паролей средствами Windows (BCrypt/PBKDF2) и случайные коды.
// Автор: студент, 30.11.2026.

#include "security.h"

#include <windows.h>
#include <bcrypt.h>

namespace
{
const int kSaltSize = 16;
const int kHashSize = 32;
const int kIterations = 12000;

bool derive_key(const std::string& password, const unsigned char* salt, size_t salt_length, unsigned char* key,
                size_t key_length)
{
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    if (!BCRYPT_SUCCESS(
            BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, BCRYPT_ALG_HANDLE_HMAC_FLAG)))
    {
        return false;
    }
    NTSTATUS status = BCryptDeriveKeyPBKDF2(algorithm, reinterpret_cast<PUCHAR>(const_cast<char*>(password.data())),
                                            static_cast<ULONG>(password.size()),
                                            const_cast<PUCHAR>(salt), static_cast<ULONG>(salt_length),
                                            static_cast<ULONGLONG>(kIterations), key, static_cast<ULONG>(key_length),
                                            0);
    BCryptCloseAlgorithmProvider(algorithm, 0);
    return BCRYPT_SUCCESS(status);
}

int hex_digit(char ch)
{
    if (ch >= '0' && ch <= '9')
    {
        return ch - '0';
    }
    if (ch >= 'a' && ch <= 'f')
    {
        return ch - 'a' + 10;
    }
    if (ch >= 'A' && ch <= 'F')
    {
        return ch - 'A' + 10;
    }
    return -1;
}

bool hex_decode(const std::string& text, unsigned char* output, size_t output_length)
{
    if (text.size() != output_length * 2)
    {
        return false;
    }
    for (size_t index = 0; index < output_length; ++index)
    {
        int high = hex_digit(text[index * 2]);
        int low = hex_digit(text[index * 2 + 1]);
        if (high < 0 || low < 0)
        {
            return false;
        }
        output[index] = static_cast<unsigned char>(high * 16 + low);
    }
    return true;
}
} // namespace

std::string hex_encode(const unsigned char* data, size_t length)
{
    static const char digits[] = "0123456789abcdef";
    std::string result;
    result.reserve(length * 2);
    for (size_t index = 0; index < length; ++index)
    {
        result += digits[data[index] >> 4];
        result += digits[data[index] & 0x0F];
    }
    return result;
}

bool make_password_hash(const std::string& password, PasswordHash& result)
{
    unsigned char salt[kSaltSize] = {0};
    unsigned char key[kHashSize] = {0};
    if (!BCRYPT_SUCCESS(BCryptGenRandom(nullptr, salt, kSaltSize, BCRYPT_USE_SYSTEM_PREFERRED_RNG)))
    {
        return false;
    }
    if (!derive_key(password, salt, kSaltSize, key, kHashSize))
    {
        return false;
    }
    result.salt_hex = hex_encode(salt, kSaltSize);
    result.hash_hex = hex_encode(key, kHashSize);
    return true;
}

bool verify_password(const std::string& password, const std::string& salt_hex, const std::string& hash_hex)
{
    unsigned char salt[kSaltSize] = {0};
    unsigned char expected[kHashSize] = {0};
    if (!hex_decode(salt_hex, salt, kSaltSize) || !hex_decode(hash_hex, expected, kHashSize))
    {
        return false;
    }
    unsigned char actual[kHashSize] = {0};
    if (!derive_key(password, salt, kSaltSize, actual, kHashSize))
    {
        return false;
    }
    unsigned char difference = 0;
    for (int index = 0; index < kHashSize; ++index)
    {
        difference |= static_cast<unsigned char>(expected[index] ^ actual[index]);
    }
    return difference == 0;
}

std::string random_code(int digits)
{
    std::string code;
    for (int index = 0; index < digits; ++index)
    {
        unsigned int value = 0;
        BCryptGenRandom(nullptr, reinterpret_cast<PUCHAR>(&value), sizeof(value), BCRYPT_USE_SYSTEM_PREFERRED_RNG);
        code += static_cast<char>('0' + value % 10);
    }
    return code;
}
