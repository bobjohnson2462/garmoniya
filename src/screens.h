// Назначение: объявления экранов приложения.
// Автор: студент, 30.11.2026.

#pragma once

#include "config.h"
#include "db.h"
#include "history.h"
#include "models.h"

#include <optional>

class BackupScheduler;

std::optional<User> login_screen(Db& db);
void catalog_screen(Db& db, const User& user);
void items_screen(Db& db, const User& user, History& history, const Config& config);
void orders_screen(Db& db, const User& user, History& history);
void journal_screen(Db& db, const User& user, History& history);
void reports_screen(Db& db, const User& user, const Config& config);
void duplicates_screen(Db& db, const User& user);
void import_screen(Db& db, const User& user, const Config& config);
void files_screen(Db& db, const User& user, const Config& config);
void orphan_images_screen(Db& db, const User& user, const Config& config);
void backups_screen(Db& db, const User& user, const Config& config, BackupScheduler* scheduler);
void print_screen(Db& db, const User& user, const Config& config);
void system_screen(Db& db, const User& user, Config& config, BackupScheduler* scheduler);
