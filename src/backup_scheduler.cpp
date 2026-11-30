// Назначение: резервное копирование по расписанию в фоне (СМ-21).
// Автор: студент, 30.11.2026.

#include "backup_scheduler.h"

#include "applog.h"
#include "backup.h"
#include "db.h"

#include <chrono>

BackupScheduler::BackupScheduler(const Config& config)
    : config_(config), stop_requested_(false), running_(false)
{
}

BackupScheduler::~BackupScheduler()
{
    stop();
}

bool BackupScheduler::start()
{
    if (config_.backup_interval_min <= 0)
    {
        std::lock_guard<std::mutex> lock(message_mutex_);
        last_message_ = "Расписание отключено (backup_interval_min = 0).";
        return false;
    }
    if (running_)
    {
        return true;
    }
    stop_requested_ = false;
    thread_ = std::thread(&BackupScheduler::loop, this);
    running_ = true;
    log_write("Запущено резервное копирование по расписанию: каждые " +
              std::to_string(config_.backup_interval_min) + " мин.");
    return true;
}

void BackupScheduler::stop()
{
    stop_requested_ = true;
    if (thread_.joinable())
    {
        thread_.join();
    }
    running_ = false;
}

bool BackupScheduler::is_running() const
{
    return running_;
}

std::string BackupScheduler::last_message() const
{
    std::lock_guard<std::mutex> lock(message_mutex_);
    return last_message_;
}

void BackupScheduler::loop()
{
    const int step_seconds = 5;
    int elapsed_seconds = 0;
    int interval_seconds = config_.backup_interval_min * 60;

    while (!stop_requested_)
    {
        for (int tick = 0; tick < step_seconds && !stop_requested_; ++tick)
        {
            std::this_thread::sleep_for(std::chrono::seconds(1));
        }
        if (stop_requested_)
        {
            break;
        }
        elapsed_seconds += step_seconds;
        if (elapsed_seconds < interval_seconds)
        {
            continue;
        }
        elapsed_seconds = 0;

        Db db;
        std::string error;
        if (!db.connect(config_.connection_string(config_.database), error))
        {
            std::lock_guard<std::mutex> lock(message_mutex_);
            last_message_ = "Резервная копия не создана: " + error;
            log_write(last_message_);
            continue;
        }

        BackupInfo info;
        bool ok = create_backup(db, config_, info, error);
        db.disconnect();

        std::lock_guard<std::mutex> lock(message_mutex_);
        last_message_ = ok ? "Создана резервная копия " + info.name : "Ошибка резервного копирования: " + error;
        log_write(last_message_);
    }
    running_ = false;
}
