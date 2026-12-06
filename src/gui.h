#pragma once

#include "app.h"

#include <windows.h>
#include <commctrl.h>
#include <functional>
#include <string>
#include <utility>
#include <vector>

struct GuiApp
{
    HINSTANCE instance = nullptr;
    Config config;
    Db* db = nullptr;
    User user;
    History* history = nullptr;
    BackupScheduler* scheduler = nullptr;
    HWND main_window = nullptr;
    bool quit = false;
};

GuiApp& app();

int gui_run(HINSTANCE instance);

using GuiProc = std::function<LRESULT(HWND, UINT, WPARAM, LPARAM)>;

HWND gui_window(const std::wstring& title, int width, int height, GuiProc proc, HWND owner = nullptr);
void gui_modal(HWND window);
void gui_focus(HWND control);

HFONT gui_font();
std::wstring gui_screen_title(const wchar_t* screen);

HWND gui_text(HWND parent, const std::wstring& text, int x, int y, int width, int height, DWORD style = SS_LEFT);
HWND gui_edit(HWND parent, int id, const std::wstring& text, int x, int y, int width, int height,
              DWORD style = ES_AUTOHSCROLL);
HWND gui_button(HWND parent, int id, const std::wstring& text, int x, int y, int width, int height,
                bool default_button = false);
HWND gui_combo(HWND parent, int id, int x, int y, int width, int height);
HWND gui_list(HWND parent, int id, int x, int y, int width, int height);

void gui_list_columns(HWND list, const std::vector<std::pair<std::wstring, int>>& columns);
void gui_list_reset(HWND list, const std::vector<std::wstring>& headers);
void gui_list_clear(HWND list);
void gui_list_add(HWND list, const std::vector<std::wstring>& cells, LPARAM data = 0);
int gui_list_selected(HWND list);
LPARAM gui_list_selected_data(HWND list);

std::wstring gui_text_of(HWND control);
std::string gui_utf8_of(HWND control);
void gui_set_text(HWND control, const std::wstring& text);

void gui_combo_add(HWND combo, const std::wstring& text, LPARAM data);
void gui_combo_fill(HWND combo, const std::vector<RefItem>& items, const std::wstring& empty_label);
int gui_combo_data(HWND combo);
void gui_combo_select(HWND combo, LPARAM data);

void gui_info(HWND owner, const std::string& text);
void gui_warn(HWND owner, const std::string& text);
void gui_error(HWND owner, const std::string& text);
bool gui_confirm(HWND owner, const std::string& text);
bool gui_input(HWND owner, const std::wstring& title, const std::wstring& label, std::wstring& value);

bool gui_open_file(HWND owner, std::string& path, const wchar_t* filter);

std::wstring price_text(long long cents);
std::wstring percent_text(int hundredths);

void gui_login();
void gui_main_menu();
void gui_catalog();
void gui_items();
void gui_orders();
void gui_journal();
void gui_reports();
void gui_duplicates();
void gui_import();
void gui_system();
