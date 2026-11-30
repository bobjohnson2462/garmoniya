/* Назначение: системный модуль: сведения о компьютере, диски и принтеры.
 * Автор: студент, 30.11.2026.
 */

#define _CRT_SECURE_NO_WARNINGS
#include "sys_api.h"
#include "sys_internal.h"

#include <windows.h>
#include <winspool.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>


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

