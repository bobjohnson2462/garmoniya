// Назначение: хэширование паролей средствами Windows (BCrypt/PBKDF2) и случайные коды.
// Автор: студент, 30.11.2026.

#pragma once

#include <string>

struct PasswordHash
{
    std::string salt_hex;
    std::string hash_hex;
};

bool make_password_hash(const std::string& password, PasswordHash& result);
bool verify_password(const std::string& password, const std::string& salt_hex, const std::string& hash_hex);
std::string random_code(int digits);
std::string hex_encode(const unsigned char* data, size_t length);
