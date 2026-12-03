/* Назначение: системный модуль на C (WinAPI): буфер обмена, печать, файлы, процессы, звук.
 * Автор: студент, 30.11.2026.
 */

#include "sys_api.h"

#include <windows.h>
#include <winspool.h>
#include <mmsystem.h>
#include <psapi.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>


#define _CRT_SECURE_NO_WARNINGS




void sys_copy_wide(wchar_t* dst, int cap, const wchar_t* src)
{
    if (dst == NULL || cap <= 0)
    {
        return;
    }
    if (src == NULL)
    {
        dst[0] = 0;
        return;
    }
    wcsncpy(dst, src, (size_t)cap - 1);
    dst[cap - 1] = 0;
}

void sys_trim_wide(wchar_t* text)
{
    wchar_t* start = text;
    while (*start == L' ' || *start == L'\t' || *start == L'\r' || *start == L'\n')
    {
        ++start;
    }
    if (start != text)
    {
        memmove(text, start, (wcslen(start) + 1) * sizeof(wchar_t));
    }
    size_t length = wcslen(text);
    while (length > 0)
    {
        wchar_t ch = text[length - 1];
        if (ch == L' ' || ch == L'\t' || ch == L'\r' || ch == L'\n')
        {
            text[length - 1] = 0;
            --length;
        }
        else
        {
            break;
        }
    }
}

int sys_collect_system(wchar_t* computer, int computer_cap, wchar_t* os, int os_cap, wchar_t* cpu, int cpu_cap,
                       int* cores)
{
    wchar_t buffer[MAX_PATH] = {0};
    DWORD size = MAX_PATH;
    if (!GetComputerNameExW(ComputerNameDnsHostname, buffer, &size))
    {
        sys_copy_wide(buffer, MAX_PATH, L"не определено");
    }
    sys_copy_wide(computer, computer_cap, buffer);

    wchar_t product[256] = {0};
    DWORD product_size = sizeof(product);
    if (RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", L"ProductName",
                     RRF_RT_REG_SZ, NULL, product, &product_size) != ERROR_SUCCESS)
    {
        sys_copy_wide(product, 256, L"Windows");
    }
    wchar_t build[64] = {0};
    DWORD build_size = sizeof(build);
    if (RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", L"CurrentBuild",
                     RRF_RT_REG_SZ, NULL, build, &build_size) == ERROR_SUCCESS)
    {
        size_t length = wcslen(product);
        swprintf(product + length, 256 - length, L" (сборка %ls)", build);
    }
    sys_copy_wide(os, os_cap, product);

    wchar_t processor[256] = {0};
    DWORD processor_size = sizeof(processor);
    if (RegGetValueW(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", L"ProcessorNameString",
                     RRF_RT_REG_SZ, NULL, processor, &processor_size) != ERROR_SUCCESS)
    {
        sys_copy_wide(processor, 256, L"не определено");
    }
    sys_trim_wide(processor);
    sys_copy_wide(cpu, cpu_cap, processor);

    DWORD count = GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
    *cores = count > 0 ? (int)count : 1;
    return SYS_OK;
}

int sys_enum_disks(SysDisk* disks, int max_count)
{
    int count = 0;
    for (wchar_t letter = L'A'; letter <= L'Z' && count < max_count; ++letter)
    {
        wchar_t root[4] = {letter, L':', L'\\', 0};
        if (GetDriveTypeW(root) != DRIVE_FIXED)
        {
            continue;
        }
        wchar_t fs[32] = {0};
        if (!GetVolumeInformationW(root, NULL, 0, NULL, NULL, NULL, fs, 32))
        {
            sys_copy_wide(fs, 32, L"неизвестна");
        }
        ULARGE_INTEGER free_bytes;
        ULARGE_INTEGER total_bytes;
        if (!GetDiskFreeSpaceExW(root, &free_bytes, &total_bytes, NULL))
        {
            continue;
        }
        SysDisk* disk = &disks[count];
        memset(disk, 0, sizeof(*disk));
        sys_copy_wide(disk->name, 16, root);
        sys_copy_wide(disk->fs, 32, fs);
        disk->total_bytes = (long long)total_bytes.QuadPart;
        disk->free_bytes = (long long)free_bytes.QuadPart;
        ++count;
    }
    return count;
}

int sys_enum_printers(SysPrinter* printers, int max_count)
{
    DWORD needed = 0;
    DWORD returned = 0;
    if (EnumPrintersW(PRINTER_ENUM_LOCAL | PRINTER_ENUM_CONNECTIONS, NULL, 4, NULL, 0, &needed, &returned) ||
        GetLastError() != ERROR_INSUFFICIENT_BUFFER)
    {
        return 0;
    }
    BYTE* buffer = (BYTE*)malloc(needed);
    if (buffer == NULL)
    {
        return -1;
    }
    if (!EnumPrintersW(PRINTER_ENUM_LOCAL | PRINTER_ENUM_CONNECTIONS, NULL, 4, buffer, needed, &needed, &returned))
    {
        free(buffer);
        return -1;
    }
    wchar_t default_name[256] = {0};
    DWORD default_size = 256;
    BOOL has_default = GetDefaultPrinterW(default_name, &default_size);

    int count = 0;
    PRINTER_INFO_4W* info = (PRINTER_INFO_4W*)buffer;
    for (DWORD index = 0; index < returned && count < max_count; ++index)
    {
        memset(&printers[count], 0, sizeof(printers[count]));
        sys_copy_wide(printers[count].name, 256, info[index].pPrinterName);
        printers[count].is_default = has_default && wcscmp(default_name, info[index].pPrinterName) == 0 ? 1 : 0;
        ++count;
    }
    free(buffer);
    return count;
}



#define _CRT_SECURE_NO_WARNINGS



#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static int print_core(const wchar_t* printer, const wchar_t* document, const wchar_t* output,
                      const wchar_t* const* lines, int count)
{
    HDC dc = CreateDCW(L"WINSPOOL", printer, NULL, NULL);
    if (dc == NULL)
    {
        return 2;
    }
    DOCINFOW doc_info;
    memset(&doc_info, 0, sizeof(doc_info));
    doc_info.cbSize = sizeof(doc_info);
    doc_info.lpszDocName = document;
    doc_info.lpszOutput = output;

    if (StartDocW(dc, &doc_info) <= 0)
    {
        DeleteDC(dc);
        return 3;
    }
    if (StartPage(dc) <= 0)
    {
        AbortDoc(dc);
        DeleteDC(dc);
        return 4;
    }

    int dpi_y = GetDeviceCaps(dc, LOGPIXELSY);
    int dpi_x = GetDeviceCaps(dc, LOGPIXELSX);
    int font_height = -MulDiv(11, dpi_y, 72);
    int line_height = MulDiv(14, dpi_y, 72);
    int margin_x = MulDiv(15, dpi_x, 25);
    int margin_y = MulDiv(15, dpi_y, 25);
    int bottom = GetDeviceCaps(dc, VERTRES) - margin_y;
    int y = margin_y;

    HFONT font = CreateFontW(font_height, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                             CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, FIXED_PITCH | FF_MODERN, L"Courier New");
    HGDIOBJ old_font = SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);

    for (int index = 0; index < count; ++index)
    {
        if (y + line_height > bottom)
        {
            EndPage(dc);
            if (StartPage(dc) <= 0)
            {
                SelectObject(dc, old_font);
                DeleteObject(font);
                AbortDoc(dc);
                DeleteDC(dc);
                return 4;
            }
            y = margin_y;
        }
        TextOutW(dc, margin_x, y, lines[index], (int)wcslen(lines[index]));
        y += line_height;
    }

    SelectObject(dc, old_font);
    DeleteObject(font);
    if (EndPage(dc) <= 0)
    {
        AbortDoc(dc);
        DeleteDC(dc);
        return 5;
    }
    if (EndDoc(dc) <= 0)
    {
        DeleteDC(dc);
        return 6;
    }
    DeleteDC(dc);
    return SYS_OK;
}

int sys_print_lines(const wchar_t* printer, const wchar_t* document, const wchar_t* const* lines, int count)
{
    return print_core(printer, document, NULL, lines, count);
}

int sys_print_pdf(const wchar_t* document, const wchar_t* pdf_path, const wchar_t* const* lines, int count)
{
    return print_core(L"Microsoft Print to PDF", document, pdf_path, lines, count);
}

int sys_audio_available(void)
{
    return waveOutGetNumDevs() > 0 ? 1 : 0;
}

typedef struct ToneArgs
{
    int frequency;
    int duration_ms;
    int volume;
} ToneArgs;

static void write_le32(unsigned char* target, unsigned int value)
{
    target[0] = (unsigned char)(value & 0xFF);
    target[1] = (unsigned char)((value >> 8) & 0xFF);
    target[2] = (unsigned char)((value >> 16) & 0xFF);
    target[3] = (unsigned char)((value >> 24) & 0xFF);
}

static void write_le16(unsigned char* target, unsigned int value)
{
    target[0] = (unsigned char)(value & 0xFF);
    target[1] = (unsigned char)((value >> 8) & 0xFF);
}

static DWORD WINAPI tone_thread(LPVOID parameter)
{
    ToneArgs* args = (ToneArgs*)parameter;
    const int sample_rate = 22050;
    int samples = sample_rate * args->duration_ms / 1000;
    int data_size = samples * 2;
    unsigned char* wav = (unsigned char*)malloc(44 + (size_t)data_size);
    if (wav == NULL)
    {
        free(args);
        return 0;
    }
    memcpy(wav, "RIFF", 4);
    write_le32(wav + 4, (unsigned int)(36 + data_size));
    memcpy(wav + 8, "WAVEfmt ", 8);
    write_le32(wav + 16, 16);
    write_le16(wav + 20, 1);
    write_le16(wav + 22, 1);
    write_le32(wav + 24, sample_rate);
    write_le32(wav + 28, sample_rate * 2);
    write_le16(wav + 32, 2);
    write_le16(wav + 34, 16);
    memcpy(wav + 36, "data", 4);
    write_le32(wav + 40, (unsigned int)data_size);

    int amplitude = (int)(12000.0 * args->volume / 100.0);
    for (int index = 0; index < samples; ++index)
    {
        double time = (double)index / sample_rate;
        short value = (short)(amplitude * sin(2.0 * M_PI * args->frequency * time));
        memcpy(wav + 44 + index * 2, &value, 2);
    }
    PlaySoundW((LPCWSTR)wav, NULL, SND_MEMORY | SND_NODEFAULT | SND_SYNC);
    free(wav);
    free(args);
    return 0;
}

int sys_play_tone(int frequency_hz, int duration_ms, int volume_percent)
{
    if (frequency_hz < 20 || frequency_hz > 20000 || duration_ms < 10 || duration_ms > 5000)
    {
        return 1;
    }
    if (volume_percent < 0)
    {
        volume_percent = 0;
    }
    if (volume_percent > 100)
    {
        volume_percent = 100;
    }
    ToneArgs* args = (ToneArgs*)malloc(sizeof(ToneArgs));
    if (args == NULL)
    {
        return 2;
    }
    args->frequency = frequency_hz;
    args->duration_ms = duration_ms;
    args->volume = volume_percent;
    HANDLE thread = CreateThread(NULL, 0, tone_thread, args, 0, NULL);
    if (thread == NULL)
    {
        free(args);
        return 3;
    }
    CloseHandle(thread);
    return SYS_OK;
}



#define _CRT_SECURE_NO_WARNINGS



static void format_file_time(const FILETIME* file_time, wchar_t* buffer, int cap)
{
    SYSTEMTIME system_time;
    if (FileTimeToSystemTime(file_time, &system_time))
    {
        swprintf(buffer, (size_t)cap, L"%.2d.%.2d.%4d %.2d:%.2d", system_time.wDay, system_time.wMonth,
                 system_time.wYear, system_time.wHour, system_time.wMinute);
    }
    else
    {
        sys_copy_wide(buffer, cap, L"?");
    }
}

static void scan_recursive(const wchar_t* root, SysFileCallback callback, void* user, int* count)
{
    wchar_t mask[MAX_PATH];
    swprintf(mask, MAX_PATH, L"%ls\\*", root);
    WIN32_FIND_DATAW data;
    HANDLE find = FindFirstFileW(mask, &data);
    if (find == INVALID_HANDLE_VALUE)
    {
        return;
    }
    do
    {
        if (wcscmp(data.cFileName, L".") == 0 || wcscmp(data.cFileName, L"..") == 0)
        {
            continue;
        }
        wchar_t full[MAX_PATH * 2];
        swprintf(full, MAX_PATH * 2, L"%ls\\%ls", root, data.cFileName);
        int is_dir = (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ? 1 : 0;
        long long size = ((long long)data.nFileSizeHigh << 32) | data.nFileSizeLow;
        wchar_t modified[40];
        format_file_time(&data.ftLastWriteTime, modified, 40);
        if (callback != NULL)
        {
            if (callback(full, data.cFileName, is_dir, is_dir ? 0 : size, (unsigned long)data.dwFileAttributes,
                         modified, user) != 0)
            {
                break;
            }
        }
        if (count != NULL)
        {
            *count += 1;
        }
        if (is_dir && !(data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT))
        {
            scan_recursive(full, callback, user, count);
        }
    } while (FindNextFileW(find, &data));
    FindClose(find);
}

int sys_scan_dir(const wchar_t* root, SysFileCallback callback, void* user)
{
    DWORD attributes = GetFileAttributesW(root);
    if (attributes == INVALID_FILE_ATTRIBUTES || !(attributes & FILE_ATTRIBUTE_DIRECTORY))
    {
        return -1;
    }
    int count = 0;
    scan_recursive(root, callback, user, &count);
    return count;
}

int sys_set_readonly(const wchar_t* path, int readonly)
{
    DWORD attributes = GetFileAttributesW(path);
    if (attributes == INVALID_FILE_ATTRIBUTES)
    {
        return 1;
    }
    if (readonly)
    {
        attributes |= FILE_ATTRIBUTE_READONLY;
    }
    else
    {
        attributes &= ~FILE_ATTRIBUTE_READONLY;
    }
    return SetFileAttributesW(path, attributes) ? SYS_OK : 1;
}

int sys_copy_file(const wchar_t* from, const wchar_t* to)
{
    DWORD attributes = GetFileAttributesW(to);
    if (attributes != INVALID_FILE_ATTRIBUTES)
    {
        SetFileAttributesW(to, attributes & ~FILE_ATTRIBUTE_READONLY);
        DeleteFileW(to);
    }
    return CopyFileW(from, to, FALSE) ? SYS_OK : 1;
}

int sys_delete_file(const wchar_t* path)
{
    DWORD attributes = GetFileAttributesW(path);
    if (attributes == INVALID_FILE_ATTRIBUTES)
    {
        return 1;
    }
    SetFileAttributesW(path, attributes & ~FILE_ATTRIBUTE_READONLY);
    return DeleteFileW(path) ? SYS_OK : 1;
}

int sys_delete_tree(const wchar_t* path)
{
    DWORD attributes = GetFileAttributesW(path);
    if (attributes == INVALID_FILE_ATTRIBUTES)
    {
        return 1;
    }
    if (attributes & FILE_ATTRIBUTE_DIRECTORY)
    {
        wchar_t mask[MAX_PATH];
        swprintf(mask, MAX_PATH, L"%ls\\*", path);
        WIN32_FIND_DATAW data;
        HANDLE find = FindFirstFileW(mask, &data);
        if (find != INVALID_HANDLE_VALUE)
        {
            do
            {
                if (wcscmp(data.cFileName, L".") == 0 || wcscmp(data.cFileName, L"..") == 0)
                {
                    continue;
                }
                wchar_t child[MAX_PATH * 2];
                swprintf(child, MAX_PATH * 2, L"%ls\\%ls", path, data.cFileName);
                if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                {
                    sys_delete_tree(child);
                }
                else
                {
                    sys_delete_file(child);
                }
            } while (FindNextFileW(find, &data));
            FindClose(find);
        }
        SetFileAttributesW(path, attributes & ~FILE_ATTRIBUTE_READONLY);
        return RemoveDirectoryW(path) ? SYS_OK : 1;
    }
    return sys_delete_file(path);
}

int sys_make_dir(const wchar_t* path)
{
    wchar_t buffer[MAX_PATH * 2];
    sys_copy_wide(buffer, MAX_PATH * 2, path);
    for (wchar_t* p = buffer + 1; *p != 0; ++p)
    {
        if (*p == L'\\' || *p == L'/')
        {
            wchar_t saved = *p;
            *p = 0;
            CreateDirectoryW(buffer, NULL);
            *p = saved;
        }
    }
    if (!CreateDirectoryW(buffer, NULL) && GetLastError() != ERROR_ALREADY_EXISTS)
    {
        return 1;
    }
    return SYS_OK;
}

int sys_path_exists(const wchar_t* path)
{
    return GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES ? 1 : 0;
}

unsigned long long sys_file_size(const wchar_t* path)
{
    WIN32_FILE_ATTRIBUTE_DATA data;
    if (!GetFileAttributesExW(path, GetFileExInfoStandard, &data))
    {
        return 0;
    }
    return ((unsigned long long)data.nFileSizeHigh << 32) | data.nFileSizeLow;
}

long long sys_free_bytes(const wchar_t* path)
{
    ULARGE_INTEGER free_bytes;
    if (!GetDiskFreeSpaceExW(path, &free_bytes, NULL, NULL))
    {
        return -1;
    }
    return (long long)free_bytes.QuadPart;
}

int sys_rotate_log(const wchar_t* path, long long max_bytes, int keep)
{
    if (sys_file_size(path) < (unsigned long long)max_bytes)
    {
        return SYS_OK;
    }
    wchar_t old_name[MAX_PATH * 2];
    wchar_t new_name[MAX_PATH * 2];
    if (keep < 1)
    {
        keep = 1;
    }
    swprintf(old_name, MAX_PATH * 2, L"%ls.%d", path, keep);
    sys_delete_file(old_name);
    for (int index = keep - 1; index >= 1; --index)
    {
        swprintf(old_name, MAX_PATH * 2, L"%ls.%d", path, index);
        swprintf(new_name, MAX_PATH * 2, L"%ls.%d", path, index + 1);
        if (sys_path_exists(old_name))
        {
            MoveFileExW(old_name, new_name, MOVEFILE_REPLACE_EXISTING);
        }
    }
    swprintf(new_name, MAX_PATH * 2, L"%ls.1", path);
    return MoveFileExW(path, new_name, MOVEFILE_REPLACE_EXISTING) ? SYS_OK : 1;
}


#define _CRT_SECURE_NO_WARNINGS



static HANDLE g_instance_mutex = NULL;

int sys_single_instance(const wchar_t* name)
{
    if (g_instance_mutex != NULL)
    {
        return 1;
    }
    g_instance_mutex = CreateMutexW(NULL, FALSE, name);
    if (g_instance_mutex == NULL)
    {
        return 0;
    }
    return GetLastError() == ERROR_ALREADY_EXISTS ? 1 : 0;
}

void sys_bring_to_front(const wchar_t* title)
{
    HWND window = FindWindowW(NULL, title);
    if (window != NULL)
    {
        ShowWindow(window, SW_RESTORE);
        SetForegroundWindow(window);
    }
}

int sys_process_list(SysProcess* processes, int max_count)
{
    DWORD ids[1024];
    DWORD needed = 0;
    if (!EnumProcesses(ids, sizeof(ids), &needed))
    {
        return -1;
    }
    DWORD count = needed / sizeof(DWORD);
    int result = 0;
    for (DWORD index = 0; index < count && result < max_count; ++index)
    {
        HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, ids[index]);
        if (process == NULL)
        {
            continue;
        }
        wchar_t path[MAX_PATH] = {0};
        DWORD path_size = MAX_PATH;
        if (!QueryFullProcessImageNameW(process, 0, path, &path_size))
        {
            CloseHandle(process);
            continue;
        }
        wchar_t* base = wcsrchr(path, L'\\');
        SysProcess* item = &processes[result];
        memset(item, 0, sizeof(*item));
        item->pid = ids[index];
        sys_copy_wide(item->name, 260, base != NULL ? base + 1 : path);

        PROCESS_MEMORY_COUNTERS counters;
        memset(&counters, 0, sizeof(counters));
        if (GetProcessMemoryInfo(process, &counters, sizeof(counters)))
        {
            item->memory_bytes = (unsigned long long)counters.WorkingSetSize;
        }
        FILETIME created;
        FILETIME exited;
        FILETIME kernel;
        FILETIME user;
        if (GetProcessTimes(process, &created, &exited, &kernel, &user))
        {
            ULARGE_INTEGER k;
            ULARGE_INTEGER u;
            k.LowPart = kernel.dwLowDateTime;
            k.HighPart = kernel.dwHighDateTime;
            u.LowPart = user.dwLowDateTime;
            u.HighPart = user.dwHighDateTime;
            item->cpu_ms = (k.QuadPart + u.QuadPart) / 10000ULL;
        }
        ++result;
        CloseHandle(process);
    }
    return result;
}

int sys_process_info(unsigned long pid, wchar_t* name, int name_cap, unsigned long long* memory_bytes,
                     unsigned long long* cpu_ms, int* alive)
{
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (process == NULL)
    {
        *alive = 0;
        return 1;
    }
    DWORD code = 0;
    if (GetExitCodeProcess(process, &code) && code != STILL_ACTIVE)
    {
        *alive = 0;
        CloseHandle(process);
        return 1;
    }
    *alive = 1;
    wchar_t path[MAX_PATH] = {0};
    DWORD path_size = MAX_PATH;
    if (QueryFullProcessImageNameW(process, 0, path, &path_size))
    {
        wchar_t* base = wcsrchr(path, L'\\');
        sys_copy_wide(name, name_cap, base != NULL ? base + 1 : path);
    }
    PROCESS_MEMORY_COUNTERS counters;
    memset(&counters, 0, sizeof(counters));
    if (GetProcessMemoryInfo(process, &counters, sizeof(counters)) && memory_bytes != NULL)
    {
        *memory_bytes = (unsigned long long)counters.WorkingSetSize;
    }
    FILETIME created;
    FILETIME exited;
    FILETIME kernel;
    FILETIME user;
    if (GetProcessTimes(process, &created, &exited, &kernel, &user) && cpu_ms != NULL)
    {
        ULARGE_INTEGER k;
        ULARGE_INTEGER u;
        k.LowPart = kernel.dwLowDateTime;
        k.HighPart = kernel.dwHighDateTime;
        u.LowPart = user.dwLowDateTime;
        u.HighPart = user.dwHighDateTime;
        *cpu_ms = (k.QuadPart + u.QuadPart) / 10000ULL;
    }
    CloseHandle(process);
    return SYS_OK;
}

int sys_terminate_process(unsigned long pid)
{
    HANDLE process = OpenProcess(PROCESS_TERMINATE, FALSE, pid);
    if (process == NULL)
    {
        return 1;
    }
    BOOL ok = TerminateProcess(process, 1);
    CloseHandle(process);
    return ok ? SYS_OK : 2;
}
