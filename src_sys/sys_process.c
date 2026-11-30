/* Назначение: системный модуль: единственный экземпляр, процессы Windows.
 * Автор: студент, 30.11.2026.
 */

#define _CRT_SECURE_NO_WARNINGS
#include "sys_api.h"
#include "sys_internal.h"

#include <windows.h>
#include <psapi.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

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
