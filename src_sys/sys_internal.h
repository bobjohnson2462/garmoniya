/* Назначение: внутренние помощники системного модуля (C), общие для его файлов.
 * Автор: студент, 30.11.2026.
 */
#ifndef SYS_INTERNAL_H
#define SYS_INTERNAL_H

#include <wchar.h>

/* Копирование строки с ограничением буфера; при переполнении обрезает. */
void sys_copy_wide(wchar_t* dst, int cap, const wchar_t* src);

/* Удаление пробелов, табуляции и переводов строк в начале и конце строки. */
void sys_trim_wide(wchar_t* text);

#endif /* SYS_INTERNAL_H */
