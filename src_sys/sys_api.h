/* Назначение: интерфейс системного модуля (C) для основного приложения (C++).
 * Автор: студент, 30.11.2026.
 * Модуль работает с оборудованием, файловой системой и процессами Windows.
 * Все строки — UTF-16 (wchar_t); преобразование выполняет вызывающая сторона.
 */
#ifndef SYS_API_H
#define SYS_API_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SYS_OK 0
#define SYS_ERROR 1
#define SYS_ALREADY_RUNNING 1

typedef struct SysDisk
{
    wchar_t name[16];
    wchar_t fs[32];
    long long total_bytes;
    long long free_bytes;
} SysDisk;

typedef struct SysPrinter
{
    wchar_t name[256];
    int is_default;
} SysPrinter;

typedef struct SysProcess
{
    unsigned long pid;
    wchar_t name[260];
    unsigned long long memory_bytes;
    unsigned long long cpu_ms;
} SysProcess;

/* Сведения о компьютере: имя, версия ОС, модель процессора, число ядер. */
int sys_collect_system(wchar_t* computer, int computer_cap, wchar_t* os, int os_cap, wchar_t* cpu, int cpu_cap,
                       int* cores);

/* Список локальных дисков. Возвращает число записей или -1. */
int sys_enum_disks(SysDisk* disks, int max_count);

/* Список принтеров и признак принтера по умолчанию. */
int sys_enum_printers(SysPrinter* printers, int max_count);

/* Печать простого текстового документа на выбранном принтере. */
int sys_print_lines(const wchar_t* printer, const wchar_t* document, const wchar_t* const* lines, int count);

/* Печать в PDF-файл через виртуальный принтер Microsoft Print to PDF. */
int sys_print_pdf(const wchar_t* document, const wchar_t* pdf_path, const wchar_t* const* lines, int count);

/* Эмуляция аудиоустройства вывода. */
int sys_audio_available(void);
int sys_play_tone(int frequency_hz, int duration_ms, int volume_percent);

/* Рекурсивный обход каталога. is_dir = 1 для каталогов. */
typedef int (*SysFileCallback)(const wchar_t* full_path, const wchar_t* name, int is_dir, long long size,
                               unsigned long attributes, const wchar_t* modified, void* user);
int sys_scan_dir(const wchar_t* root, SysFileCallback callback, void* user);

int sys_set_readonly(const wchar_t* path, int readonly);
int sys_copy_file(const wchar_t* from, const wchar_t* to);
int sys_delete_file(const wchar_t* path);
int sys_delete_tree(const wchar_t* path);
int sys_make_dir(const wchar_t* path);
int sys_path_exists(const wchar_t* path);
unsigned long long sys_file_size(const wchar_t* path);
long long sys_free_bytes(const wchar_t* path);

/* Ротация журнала: файл > max_bytes переименовывается, хранится не более keep архивов. */
int sys_rotate_log(const wchar_t* path, long long max_bytes, int keep);

/* Единственный экземпляр: 1 — уже запущен, 0 — этот экземпляр первый. */
int sys_single_instance(const wchar_t* name);
void sys_bring_to_front(const wchar_t* title);

int sys_process_list(SysProcess* processes, int max_count);
int sys_process_info(unsigned long pid, wchar_t* name, int name_cap, unsigned long long* memory_bytes,
                     unsigned long long* cpu_ms, int* alive);
int sys_terminate_process(unsigned long pid);

#ifdef __cplusplus
}
#endif

#endif /* SYS_API_H */
