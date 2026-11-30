// Назначение: загрузка журнала эмулируемого аудиоустройства из Device_log_import.xlsx.
// Автор: студент, 30.11.2026.

#include "import_loaders.h"

#include "import_rules.h"
#include "text.h"

#include <set>

bool import_devices(ImportContext& context, const XlsxSheet& sheet, std::string& error)
{
    Db& db = context.db;
    if (sheet.rows.size() < 2)
    {
        error = "Файл не содержит строк данных.";
        return false;
    }
    if (!db.begin(error))
    {
        return false;
    }

    std::set<std::string> seen_in_file;
    for (size_t index = 1; index < sheet.rows.size(); ++index)
    {
        const std::vector<std::string>& row = sheet.rows[index];
        int row_no = static_cast<int>(index) + 1;
        std::string raw = join_row(row);
        if (raw.empty())
        {
            continue;
        }
        context.stats.total += 1;
        if (context.progress)
        {
            context.progress(context.stats.total, static_cast<int>(sheet.rows.size()) - 1);
        }
        bool changed = false;

        std::string event_time;
        if (!parse_datetime_any(cell(row, 0), event_time))
        {
            context.reject(row_no, "A", "некорректные дата и время события", raw);
            continue;
        }
        std::string device = clean_device(cell(row, 1));
        if (device.empty())
        {
            context.reject(row_no, "B", "пустое имя устройства", raw);
            continue;
        }
        std::string event = clean_event(cell(row, 2));
        if (event.empty())
        {
            context.reject(row_no, "C", "неизвестное событие", raw);
            continue;
        }

        std::string unit = utf8_lower(trim(cell(row, 4)));
        std::string value_raw = trim(cell(row, 3));
        Param tone;
        Param volume;
        if (unit.find("%") != std::string::npos)
        {
            int percent = 0;
            if (parse_int_any(value_raw, percent))
            {
                if (percent < 0 || percent > 100)
                {
                    percent = percent < 0 ? 0 : 100;
                    context.fix(row_no, "D", "громкость вне диапазона 0..100 ограничена");
                    changed = true;
                }
                volume = std::to_string(percent);
            }
            else if (!value_raw.empty())
            {
                context.fix(row_no, "D", "некорректная громкость «" + value_raw + "» заменена на пустое значение");
                changed = true;
            }
        }
        else if (unit.find("гц") != std::string::npos || unit.find("hz") != std::string::npos)
        {
            int hz = 0;
            if (parse_tone_hz(value_raw, hz))
            {
                tone = std::to_string(hz);
            }
            else if (!value_raw.empty())
            {
                context.fix(row_no, "D", "некорректная частота «" + value_raw + "» заменена на пустое значение");
                changed = true;
            }
        }

        std::string comment = collapse_spaces(cell(row, 5));
        int duration = extract_duration_ms(comment);

        std::string key = event_time + "|" + device + "|" + event;
        if (seen_in_file.find(key) != seen_in_file.end())
        {
            context.reject(row_no, "A", "повтор события в файле (строка пропущена)", raw);
            continue;
        }
        seen_in_file.insert(key);

        Params check;
        check.push_back(event_time);
        check.push_back(device);
        check.push_back(event);
        Rows found;
        if (!db.query_params("SELECT COUNT(*) FROM device_event WHERE event_time = ? AND device_name = ? AND "
                             "event_name = ?",
                             check, found, error))
        {
            db.rollback(error);
            return false;
        }
        if (!found.empty() && std::atoi(found[0][0].c_str()) > 0)
        {
            context.accept(false);
            continue;
        }

        Params insert;
        insert.push_back(event_time);
        insert.push_back(device);
        insert.push_back(event);
        insert.push_back(tone);
        insert.push_back(duration > 0 ? Param(std::to_string(duration)) : Param());
        insert.push_back(volume);
        insert.push_back(comment.empty() ? Param() : Param(comment));
        insert.push_back("импорт");
        if (!db.exec_params("INSERT INTO device_event (event_time, device_name, event_name, tone_hz, duration_ms, "
                            "volume_percent, message, source) VALUES (?, ?, ?, ?, ?, ?, ?, ?)",
                            insert, error))
        {
            db.rollback(error);
            return false;
        }
        context.accept(changed);
    }

    return db.commit(error);
}
