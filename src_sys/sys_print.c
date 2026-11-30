/* Назначение: системный модуль: печать документа и звуковые сигналы.
 * Автор: студент, 30.11.2026.
 */

#define _CRT_SECURE_NO_WARNINGS
#include "sys_api.h"

#include <windows.h>
#include <winspool.h>
#include <mmsystem.h>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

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

