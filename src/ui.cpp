// Назначение: консольный интерфейс: цвета, заголовки, ввод и сообщения.
// Автор: студент, 30.11.2026.

#include "ui.h"

#include "text.h"

#include <windows.h>

#include <conio.h>
#include <io.h>

#include <cstdlib>
#include <iostream>

namespace
{
HANDLE output_handle()
{
    return GetStdHandle(STD_OUTPUT_HANDLE);
}

int display_length(const std::string& text)
{
    int count = 0;
    for (unsigned char ch : text)
    {
        if ((ch & 0xC0) != 0x80)
        {
            ++count;
        }
    }
    return count;
}
} // namespace

void console_setup()
{
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
    SetConsoleTitleW(L"Магазин музыкальных инструментов");
    reset_color();
}

void clear_screen()
{
    HANDLE handle = output_handle();
    CONSOLE_SCREEN_BUFFER_INFO info = {};
    if (!GetConsoleScreenBufferInfo(handle, &info))
    {
        return;
    }
    DWORD size = static_cast<DWORD>(info.dwSize.X) * info.dwSize.Y;
    DWORD written = 0;
    COORD start = {0, 0};
    FillConsoleOutputCharacterA(handle, ' ', size, start, &written);
    FillConsoleOutputAttribute(handle, static_cast<WORD>(ui::kDefault), size, start, &written);
    SetConsoleCursorPosition(handle, start);
}

void set_color(int foreground, int background)
{
    SetConsoleTextAttribute(output_handle(), static_cast<WORD>(foreground | (background << 4)));
}

void reset_color()
{
    set_color(ui::kDefault);
}

int console_width()
{
    CONSOLE_SCREEN_BUFFER_INFO info = {};
    if (!GetConsoleScreenBufferInfo(output_handle(), &info))
    {
        return 80;
    }
    int width = static_cast<int>(info.srWindow.Right - info.srWindow.Left + 1);
    return width < 60 ? 80 : width;
}

void print_app_header(const std::string& screen, const std::string& user_name)
{
    std::wstring title = L"Магазин музыкальных инструментов — " + to_wide(screen);
    SetConsoleTitleW(title.c_str());

    std::string left = "Магазин музыкальных инструментов — " + screen;
    std::string right = user_name.empty() ? std::string() : "Пользователь: " + user_name;
    int width = console_width();
    set_color(ui::kBrown);
    std::cout << left;
    int spaces = width - display_length(left) - display_length(right) - 1;
    if (spaces > 0 && !right.empty())
    {
        std::cout << std::string(static_cast<size_t>(spaces), ' ') << right;
    }
    std::cout << "\n";
    reset_color();
    print_separator('=', width);
}

void print_separator(char symbol, int width)
{
    set_color(ui::kGray);
    std::cout << std::string(static_cast<size_t>(width - 1), symbol) << "\n";
    reset_color();
}

void print_ok(const std::string& text)
{
    set_color(ui::kGreen);
    std::cout << "  " << text << "\n";
    reset_color();
}

void print_info(const std::string& text)
{
    set_color(ui::kCyan);
    std::cout << "  " << text << "\n";
    reset_color();
}

void print_warn(const std::string& text)
{
    set_color(ui::kYellow);
    std::cout << "  " << text << "\n";
    reset_color();
}

void print_error(const std::string& text)
{
    set_color(ui::kRed);
    std::cout << "  Ошибка: " << text << "\n";
    reset_color();
}

void pause_screen()
{
    std::cout << "\n  Нажмите Enter, чтобы продолжить...";
    std::string line;
    std::getline(std::cin, line);
}

std::string read_text(const std::string& prompt)
{
    std::cout << prompt;
    std::string line;
    if (!std::getline(std::cin, line))
    {
        std::cout << "\n";
        std::exit(0);
    }
    return trim(line);
}

int read_int(const std::string& prompt, int min_value, int max_value)
{
    for (;;)
    {
        std::string text = read_text(prompt);
        if (text.empty())
        {
            return -1;
        }
        bool digits = !text.empty() && text.size() <= 9;
        for (char ch : text)
        {
            if (ch < '0' || ch > '9')
            {
                digits = false;
            }
        }
        if (!digits)
        {
            print_warn("Введите число от " + std::to_string(min_value) + " до " + std::to_string(max_value) + ".");
            continue;
        }
        int value = std::atoi(text.c_str());
        if (value < min_value || value > max_value)
        {
            print_warn("Введите число от " + std::to_string(min_value) + " до " + std::to_string(max_value) + ".");
            continue;
        }
        return value;
    }
}

std::string read_password(const std::string& prompt)
{
    if (!_isatty(_fileno(stdin)))
    {
        return read_text(prompt);
    }
    std::cout << prompt;
    std::string password;
    for (;;)
    {
        int ch = _getch();
        if (ch == 13)
        {
            break;
        }
        if (ch == 8)
        {
            if (!password.empty())
            {
                password.pop_back();
                std::cout << "\b \b";
            }
            continue;
        }
        if (ch == 0 || ch == 224)
        {
            _getch();
            continue;
        }
        if (ch >= 32 && ch < 127)
        {
            password += static_cast<char>(ch);
            std::cout << '*';
        }
    }
    std::cout << "\n";
    return password;
}

bool ask_yes_no(const std::string& question)
{
    std::string answer = lower_ascii(read_text(question + " (д/н): "));
    return answer == "д" || answer == "да" || answer == "y" || answer == "yes" || answer == "1";
}
