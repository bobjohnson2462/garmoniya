// Назначение: звуковые и визуальные уведомления, журнал событий устройства (СМ-06..СМ-09).
// Автор: студент, 30.11.2026.

#include "notify.h"

#include "applog.h"
#include "journal.h"
#include "platform.h"
#include "ui.h"

namespace
{
bool write_device_event(Db& db, const std::string& event_name, int tone_hz, int duration_ms,
                        int volume_percent, const std::string& message, std::string& error)
{
    Params params;
    params.push_back(event_name);
    params.push_back(tone_hz > 0 ? Param(std::to_string(tone_hz)) : Param());
    params.push_back(duration_ms > 0 ? Param(std::to_string(duration_ms)) : Param());
    params.push_back(Param(std::to_string(volume_percent)));
    params.push_back(message.empty() ? Param() : Param(message));
    return db.exec_params(
        "INSERT INTO device_event (event_time, device_name, event_name, tone_hz, duration_ms, "
        "volume_percent, message, source) "
        "VALUES (SYSDATETIME(), N'аудиоустройство вывода', ?, ?, ?, ?, ?, N'приложение')",
        params, error);
}
} // namespace

std::string signal_title(Signal signal)
{
    if (signal == Signal::Warning)
    {
        return "предупреждение";
    }
    if (signal == Signal::Error)
    {
        return "ошибка";
    }
    return "информация";
}

int signal_frequency(const Config& config, Signal signal)
{
    if (signal == Signal::Warning)
    {
        return config.tone_warn_hz;
    }
    if (signal == Signal::Error)
    {
        return config.tone_error_hz;
    }
    return config.tone_info_hz;
}

void notify_event(Db& db, const Config& config, int user_id, Signal signal,
                  const std::string& event_name, const std::string& message)
{
    bool has_audio = platform_audio_available();
    int frequency = signal_frequency(config, signal);
    int duration = config.tone_duration_ms;
    int volume = config.tone_volume;

    std::string full_message = message;
    if (!has_audio)
    {
        full_message += " (устройство вывода звука не найдено, показано визуально)";
    }
    else
    {
        platform_play_tone(frequency, duration, volume);
    }

    // СМ-08: визуальное дублирование выполняется всегда, при отсутствии звука — обязательно.
    if (signal == Signal::Error)
    {
        print_error(full_message);
    }
    else if (signal == Signal::Warning)
    {
        print_warn(full_message);
    }
    else
    {
        print_info(full_message);
    }

    std::string error;
    if (!write_device_event(db, event_name, has_audio ? frequency : 0, has_audio ? duration : 0, volume,
                            full_message, error))
    {
        log_write("Не удалось записать событие устройства: " + error);
    }

    log_write("Сигнал (" + signal_title(signal) + "): " + event_name + " — " + message);

    if (user_id > 0)
    {
        journal_add(db, user_id, "Уведомление", "Устройство", event_name, message);
    }
}

void notify_volume_change(Db& db, const Config&, int user_id, int old_volume, int new_volume)
{
    std::string message = "Громкость изменена с " + std::to_string(old_volume) + "% на " +
                          std::to_string(new_volume) + "%";
    std::string error;
    if (!write_device_event(db, "Изменение громкости", 0, 0, new_volume, message, error))
    {
        log_write("Не удалось записать изменение громкости: " + error);
    }
    log_write(message);
    if (user_id > 0)
    {
        journal_add(db, user_id, "Изменение громкости", "Устройство", "аудиоустройство вывода", message);
    }
}
