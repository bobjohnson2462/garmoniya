// Назначение: резервное копирование по расписанию в фоне (СМ-21).
// Автор: студент, 30.11.2026.

#pragma once

#include "config.h"

#include <atomic>
#include <mutex>
#include <string>
#include <thread>

class BackupScheduler
{
public:
    explicit BackupScheduler(const Config& config);
    ~BackupScheduler();

    BackupScheduler(const BackupScheduler&) = delete;
    BackupScheduler& operator=(const BackupScheduler&) = delete;

    // Запускает поток, если интервал в настройках больше нуля.
    bool start();
    void stop();
    bool is_running() const;
    std::string last_message() const;

private:
    void loop();

    Config config_;
    std::thread thread_;
    std::atomic<bool> stop_requested_;
    std::atomic<bool> running_;
    mutable std::mutex message_mutex_;
    std::string last_message_;
};
