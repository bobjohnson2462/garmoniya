// Назначение: правила очистки журнала устройства вывода звука (ДН-04).
// Автор: студент, 30.11.2026.

#include "import_rules.h"

#include "text.h"

#include <cstdlib>

std::string clean_device(const std::string& text)
{
    std::string t = norm_name(text);
    if (t.find("аудио") != std::string::npos)
    {
        return "Аудио-вывод";
    }
    return collapse_spaces(trim(text));
}

std::string clean_event(const std::string& text)
{
    std::string t = norm_name(text);
    if (t.find("сигнал") != std::string::npos)
    {
        return "Сигнал воспроизведён";
    }
    if (t.find("громк") != std::string::npos)
    {
        return "Громкость изменена";
    }
    if (t.find("не найден") != std::string::npos || t.find("отсутств") != std::string::npos)
    {
        return "Устройство вывода не найдено";
    }
    if (t.find("отключ") != std::string::npos)
    {
        return "Устройство отключено";
    }
    if (t.find("подключ") != std::string::npos)
    {
        return "Устройство подключено";
    }
    if (t.find("потеря") != std::string::npos || t.find("обрыв") != std::string::npos)
    {
        return "Потеря связи с устройством";
    }
    return std::string();
}

bool parse_tone_hz(const std::string& text, int& hz)
{
    std::string t = utf8_lower(trim(text));
    std::string digits;
    for (char ch : t)
    {
        if (ch >= '0' && ch <= '9')
        {
            digits += ch;
        }
    }
    if (digits.empty() || digits.size() > 5)
    {
        return false;
    }
    int value = std::atoi(digits.c_str());
    if (value < 20 || value > 20000)
    {
        return false;
    }
    hz = value;
    return true;
}

int extract_duration_ms(const std::string& comment)
{
    std::string digits;
    for (char ch : comment)
    {
        if (ch >= '0' && ch <= '9')
        {
            digits += ch;
        }
        else if (!digits.empty())
        {
            break;
        }
    }
    if (digits.empty() || digits.size() > 5)
    {
        return 0;
    }
    int value = std::atoi(digits.c_str());
    return value >= 10 && value <= 60000 ? value : 0;
}
