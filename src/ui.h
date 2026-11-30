// Назначение: консольный интерфейс: цвета, заголовки, ввод и сообщения.
// Автор: студент, 30.11.2026.

#pragma once

#include <string>

namespace ui
{
const int kDefault = 7;
const int kGray = 8;
const int kCyan = 11;
const int kRed = 12;
const int kYellow = 14;
const int kGreen = 10;
const int kBrown = 6;
const int kBlack = 0;
const int kDiscountBackground = 3;
const int kEmptyBackground = 11;
} // namespace ui

void console_setup();
void clear_screen();
void set_color(int foreground, int background = 0);
void reset_color();
int console_width();
void print_app_header(const std::string& screen, const std::string& user_name);
void print_separator(char symbol, int width);
void print_ok(const std::string& text);
void print_info(const std::string& text);
void print_warn(const std::string& text);
void print_error(const std::string& text);
void pause_screen();
std::string read_text(const std::string& prompt);
int read_int(const std::string& prompt, int min_value, int max_value);
std::string read_password(const std::string& prompt);
bool ask_yes_no(const std::string& question);
