// Назначение: звуковые и визуальные уведомления, журнал событий устройства (СМ-06..СМ-09).
// Автор: студент, 30.11.2026.

#pragma once

#include "config.h"
#include "db.h"

#include <string>

enum class Signal
{
    Info,
    Warning,
    Error
};

std::string signal_title(Signal signal);
int signal_frequency(const Config& config, Signal signal);

// Воспроизводит сигнал (если есть устройство), дублирует визуально,
// пишет событие в device_event, журнал действий и файл журнала.
void notify_event(Db& db, const Config& config, int user_id, Signal signal,
                  const std::string& event_name, const std::string& message);

// Фиксирует изменение громкости в журнале событий устройства (СМ-09).
void notify_volume_change(Db& db, const Config& config, int user_id, int old_volume, int new_volume);
