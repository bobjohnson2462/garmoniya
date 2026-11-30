// Назначение: распаковка .xlsx (zip) системной утилитой tar.exe и разбор XML листа.
// Автор: студент, 30.11.2026.

#include "xlsx.h"

#include "text.h"

#include <windows.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;

namespace
{
bool read_all(const std::string& path, std::string& content)
{
    std::ifstream file(path.c_str(), std::ios::binary);
    if (!file.good())
    {
        return false;
    }
    std::ostringstream stream;
    stream << file.rdbuf();
    content = stream.str();
    return true;
}

std::string xml_unescape(const std::string& text)
{
    std::string result;
    for (size_t i = 0; i < text.size();)
    {
        if (text.compare(i, 5, "&amp;") == 0)
        {
            result += '&';
            i += 5;
        }
        else if (text.compare(i, 4, "&lt;") == 0)
        {
            result += '<';
            i += 4;
        }
        else if (text.compare(i, 4, "&gt;") == 0)
        {
            result += '>';
            i += 4;
        }
        else if (text.compare(i, 6, "&quot;") == 0)
        {
            result += '"';
            i += 6;
        }
        else if (text.compare(i, 6, "&apos;") == 0)
        {
            result += '\'';
            i += 6;
        }
        else if (text.compare(i, 2, "&#") == 0)
        {
            size_t end = text.find(';', i);
            if (end == std::string::npos)
            {
                result += text[i];
                ++i;
                continue;
            }
            std::string code = text.substr(i + 2, end - i - 2);
            unsigned long value = 0;
            if (!code.empty() && (code[0] == 'x' || code[0] == 'X'))
            {
                value = std::strtoul(code.c_str() + 1, nullptr, 16);
            }
            else
            {
                value = std::strtoul(code.c_str(), nullptr, 10);
            }
            if (value < 0x80)
            {
                result += static_cast<char>(value);
            }
            else if (value < 0x800)
            {
                result += static_cast<char>(0xC0 | (value >> 6));
                result += static_cast<char>(0x80 | (value & 0x3F));
            }
            else if (value < 0x10000)
            {
                result += static_cast<char>(0xE0 | (value >> 12));
                result += static_cast<char>(0x80 | ((value >> 6) & 0x3F));
                result += static_cast<char>(0x80 | (value & 0x3F));
            }
            i = end + 1;
        }
        else
        {
            result += text[i];
            ++i;
        }
    }
    return result;
}

std::string tag_text(const std::string& block, const std::string& tag)
{
    std::string open = "<" + tag;
    std::string close = "</" + tag + ">";
    std::string result;
    size_t pos = 0;
    for (;;)
    {
        size_t start = block.find(open, pos);
        if (start == std::string::npos)
        {
            break;
        }
        size_t text_start = block.find('>', start);
        if (text_start == std::string::npos)
        {
            break;
        }
        size_t end = block.find(close, text_start + 1);
        if (end == std::string::npos)
        {
            break;
        }
        result += xml_unescape(block.substr(text_start + 1, end - text_start - 1));
        pos = end + close.size();
    }
    return result;
}

int column_index(const std::string& ref)
{
    int value = 0;
    for (char ch : ref)
    {
        if (ch >= 'A' && ch <= 'Z')
        {
            value = value * 26 + (ch - 'A' + 1);
        }
        else
        {
            break;
        }
    }
    return value - 1;
}

void parse_shared_strings(const std::string& xml, std::vector<std::string>& strings)
{
    size_t pos = 0;
    for (;;)
    {
        size_t start = xml.find("<si", pos);
        if (start == std::string::npos)
        {
            break;
        }
        size_t end = xml.find("</si>", start);
        if (end == std::string::npos)
        {
            break;
        }
        strings.push_back(tag_text(xml.substr(start, end - start), "t"));
        pos = end + 5;
    }
}

void parse_sheet(const std::string& xml, const std::vector<std::string>& strings, XlsxSheet& sheet)
{
    size_t pos = 0;
    for (;;)
    {
        size_t row_start = xml.find("<row", pos);
        if (row_start == std::string::npos)
        {
            break;
        }
        size_t row_tag_end = xml.find('>', row_start);
        size_t row_end = xml.find("</row>", row_start);
        if (row_tag_end == std::string::npos || row_end == std::string::npos)
        {
            break;
        }
        std::vector<std::string> cells;
        size_t cell_pos = row_tag_end + 1;
        for (;;)
        {
            size_t cell_start = xml.find("<c ", cell_pos);
            if (cell_start == std::string::npos || cell_start > row_end)
            {
                break;
            }
            size_t cell_tag_end = xml.find('>', cell_start);
            if (cell_tag_end == std::string::npos)
            {
                break;
            }
            std::string cell_tag = xml.substr(cell_start, cell_tag_end - cell_start + 1);
            size_t ref_pos = cell_tag.find("r=\"");
            std::string ref = ref_pos == std::string::npos ? std::string() : cell_tag.substr(ref_pos + 3, 6);
            int column = column_index(ref);
            std::string value;
            if (cell_tag.find("/>") != std::string::npos && cell_tag[cell_tag.size() - 2] == '/')
            {
                cell_pos = cell_tag_end + 1;
            }
            else
            {
                size_t cell_close = xml.find("</c>", cell_tag_end);
                if (cell_close == std::string::npos)
                {
                    break;
                }
                std::string body = xml.substr(cell_tag_end + 1, cell_close - cell_tag_end - 1);
                if (body.find("<is>") != std::string::npos)
                {
                    value = tag_text(body, "t");
                }
                else if (body.find("<v>") != std::string::npos)
                {
                    value = tag_text(body, "v");
                    if (cell_tag.find("t=\"s\"") != std::string::npos)
                    {
                        int index = std::atoi(value.c_str());
                        value = index >= 0 && index < static_cast<int>(strings.size()) ? strings[index] : std::string();
                    }
                }
                cell_pos = cell_close + 4;
            }
            if (column < 0)
            {
                continue;
            }
            if (static_cast<int>(cells.size()) <= column)
            {
                cells.resize(static_cast<size_t>(column) + 1);
            }
            cells[static_cast<size_t>(column)] = value;
        }
        sheet.rows.push_back(cells);
        pos = row_end + 6;
    }
}

bool run_tar(const std::wstring& archive, const std::wstring& target, std::string& error)
{
    wchar_t system_dir[MAX_PATH] = {0};
    GetSystemDirectoryW(system_dir, MAX_PATH);
    std::wstring tar = std::wstring(system_dir) + L"\\tar.exe";
    std::wstring command = L"\"" + tar + L"\" -xf \"" + archive + L"\" -C \"" + target + L"\"";
    STARTUPINFOW startup = {};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESHOWWINDOW;
    startup.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION process = {};
    std::vector<wchar_t> buffer(command.begin(), command.end());
    buffer.push_back(0);
    if (!CreateProcessW(tar.c_str(), buffer.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr,
                        &startup, &process))
    {
        error = "Не удалось запустить tar.exe для распаковки архива.";
        return false;
    }
    DWORD code = 0;
    WaitForSingleObject(process.hProcess, 30000);
    GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    if (code != 0)
    {
        error = "Архив не распакован (код tar " + std::to_string(code) + ").";
        return false;
    }
    return true;
}
} // namespace

bool read_xlsx(const std::string& path, XlsxSheet& sheet, std::string& error)
{
    sheet.rows.clear();
    std::error_code ec;
    fs::path archive = fs::absolute(fs::u8path(path), ec);
    if (ec || !fs::exists(archive))
    {
        error = "Файл не найден: " + path;
        return false;
    }

    wchar_t temp_buffer[MAX_PATH] = {0};
    GetTempPathW(MAX_PATH, temp_buffer);
    fs::path temp = fs::path(temp_buffer) / ("garmoniya_import_" + std::to_string(GetCurrentProcessId()));
    fs::remove_all(temp, ec);
    fs::create_directories(temp, ec);
    if (ec)
    {
        error = "Не удалось создать временный каталог.";
        return false;
    }

    bool ok = run_tar(archive.wstring(), temp.wstring(), error);
    std::string strings_xml;
    std::string sheet_xml;
    std::vector<std::string> strings;
    if (ok)
    {
        fs::path shared = temp / "xl" / "sharedStrings.xml";
        if (fs::exists(shared))
        {
            read_all(shared.u8string(), strings_xml);
            parse_shared_strings(strings_xml, strings);
        }
        fs::path sheet_path = temp / "xl" / "worksheets" / "sheet1.xml";
        if (!read_all(sheet_path.u8string(), sheet_xml))
        {
            error = "В книге нет листа xl/worksheets/sheet1.xml.";
            ok = false;
        }
        else
        {
            parse_sheet(sheet_xml, strings, sheet);
            if (sheet.rows.empty())
            {
                error = "Лист не содержит строк.";
                ok = false;
            }
        }
    }

    fs::remove_all(temp, ec);
    return ok;
}
