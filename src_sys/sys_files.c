/* Назначение: системный модуль: операции с файлами и каталогами, ротация журнала.
 * Автор: студент, 30.11.2026.
 */

#define _CRT_SECURE_NO_WARNINGS
#include "sys_api.h"
#include "sys_internal.h"

#include <windows.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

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
