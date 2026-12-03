// Назначение: общие объявления приложения (типы, классы и прототипы модулей).
// Автор: студент, 30.11.2026.

#pragma once

#include <string>
#include <vector>
#include <optional>
#include <deque>
#include <utility>
#include <atomic>
#include <mutex>
#include <thread>
#include <functional>

// Назначение: преобразование строк UTF-8/UTF-16 и нормализация данных.
// Автор: студент, 30.11.2026.


#include <string>
#include <vector>

std::wstring to_wide(const std::string& utf8);
std::string to_utf8(const std::wstring& wide);
std::string trim(const std::string& text);
std::string lower_ascii(std::string text);
bool iequals(const std::string& left, const std::string& right);
std::vector<std::string> split_words(const std::string& text);
std::string normalize_phone(const std::string& text);
std::string normalize_email(const std::string& text);

// Назначение: даты в форматах интерфейса и БД.
// Автор: студент, 30.11.2026.


#include <string>

bool parse_date_ddmmyyyy(const std::string& text, std::string& iso_date);
std::string iso_to_display(const std::string& iso_date);
std::string today_iso();
std::string timestamp_for_file();

// Назначение: денежные расчёты (копейки) и проценты скидки.
// Автор: студент, 30.11.2026.


#include <string>

long long parse_money(const std::string& text, bool& ok);
int parse_percent(const std::string& text, bool& ok);
std::string format_money(long long cents);
std::string format_percent(int hundredths);
long long final_price(long long price_cents, int discount_hundredths);
std::string money_to_sql(long long cents);
std::string percent_to_sql(int hundredths);
long long money_from_sql(const std::string& text);
int percent_from_sql(const std::string& text);

// Назначение: хэширование паролей средствами Windows (BCrypt/PBKDF2) и случайные коды.
// Автор: студент, 30.11.2026.


#include <string>

struct PasswordHash
{
    std::string salt_hex;
    std::string hash_hex;
};

bool make_password_hash(const std::string& password, PasswordHash& result);
bool verify_password(const std::string& password, const std::string& salt_hex, const std::string& hash_hex);
std::string random_code(int digits);
std::string hex_encode(const unsigned char* data, size_t length);

// Назначение: структуры предметной области.
// Автор: студент, 30.11.2026.


#include <string>
#include <vector>

struct User
{
    int id = 0;
    std::string login;
    std::string role;
    std::string full_name;

    bool is_guest() const
    {
        return role == "guest";
    }
};

struct RefItem
{
    int id = 0;
    std::string name;
};

struct Item
{
    int id = 0;
    std::string article;
    int category_id = 0;
    std::string category;
    std::string name;
    std::string description;
    int manufacturer_id = 0;
    std::string manufacturer;
    int supplier_id = 0;
    std::string supplier;
    long long price_cents = 0;
    int unit_id = 0;
    std::string unit;
    int stock_qty = 0;
    int discount_hundredths = 0;
    std::string image_path;
};

struct OrderLine
{
    int item_id = 0;
    std::string article;
    std::string name;
    int quantity = 0;
    long long unit_price_cents = 0;
    int discount_hundredths = 0;
    std::string unit;
};

struct Order
{
    int id = 0;
    std::string number;
    int status_id = 0;
    std::string status;
    int pickup_id = 0;
    std::string pickup_address;
    int customer_id = 0;
    std::string customer_name;
    std::string order_date;
    std::string delivery_date;
    std::string pickup_code;
    long long total_cents = 0;
    std::vector<OrderLine> lines;
};

// Назначение: чтение и запись config.ini, сборка строки подключения.
// Автор: студент, 30.11.2026.


#include <string>

struct Config
{
    std::string driver = "ODBC Driver 17 for SQL Server";
    std::string server = "localhost";
    std::string database = "Garmoniya";
    bool trusted = true;
    std::string user;
    std::string password;
    std::string base_dir;
    std::string export_dir = "export";
    std::string image_dir = "images";
    std::string log_dir = "logs";
    std::string backup_dir = "backup";
    std::string import_dir = "import";
    std::string temp_dir = "temp";
    int undo_depth = 6;

    int min_free_gb = 5;
    long long log_max_bytes = 5 * 1024 * 1024;
    int log_keep = 3;
    int backup_keep = 7;
    int backup_interval_min = 0;
    int tone_info_hz = 880;
    int tone_warn_hz = 523;
    int tone_error_hz = 440;
    int tone_duration_ms = 500;
    int tone_volume = 70;
    int import_timeout_sec = 120;

    bool load(const std::string& file_name);
    bool save(const std::string& file_name) const;
    std::string connection_string(const std::string& db_name) const;
    std::string path(const std::string& relative) const;
};

// Назначение: удобная обёртка над системным модулем C для основного приложения.
// Автор: студент, 30.11.2026.


#include <string>
#include <vector>

struct SysInfo
{
    std::string computer;
    std::string os;
    std::string cpu;
    int cores = 0;
};

struct DiskInfo
{
    std::string name;
    std::string fs;
    long long total_bytes = 0;
    long long free_bytes = 0;
};

struct PrinterEntry
{
    std::string name;
    bool is_default = false;
};

struct FileEntry
{
    std::string full_path;
    std::string name;
    std::string modified;
    long long size = 0;
    unsigned long attributes = 0;
    bool is_dir = false;
};

struct ProcessEntry
{
    unsigned long pid = 0;
    std::string name;
    unsigned long long memory_bytes = 0;
    unsigned long long cpu_ms = 0;
};

SysInfo platform_system_info();
std::vector<DiskInfo> platform_disks();
std::vector<PrinterEntry> platform_printers();

bool platform_print(const std::string& printer, const std::string& document, const std::vector<std::string>& lines,
                    std::string& error);
bool platform_print_pdf(const std::string& document, const std::string& path,
                        const std::vector<std::string>& lines, std::string& error);
bool platform_audio_available();
void platform_play_tone(int frequency_hz, int duration_ms, int volume_percent);

std::vector<FileEntry> platform_scan(const std::string& root);
bool platform_set_readonly(const std::string& path, bool readonly);
bool platform_delete_file(const std::string& path);
bool platform_delete_tree(const std::string& path);
bool platform_copy_file(const std::string& from, const std::string& to);
bool platform_make_dir(const std::string& path);
bool platform_path_exists(const std::string& path);
long long platform_free_bytes(const std::string& path);
long long platform_file_size(const std::string& path);
void platform_rotate_log(const std::string& path, long long max_bytes, int keep);

bool platform_single_instance();
void platform_bring_to_front(const std::string& title);

std::vector<ProcessEntry> platform_process_list();
bool platform_process_info(unsigned long pid, std::string& name, unsigned long long& memory_bytes,
                           unsigned long long& cpu_ms, bool& alive);
bool platform_terminate(unsigned long pid);

// Назначение: минимальная обёртка над ODBC для SQL Server.
// Автор: студент, 30.11.2026.


#include <optional>
#include <string>
#include <vector>

using Param = std::optional<std::string>;
using Params = std::vector<Param>;
using Rows = std::vector<std::vector<std::string>>;

class Db
{
public:
    Db();
    ~Db();

    Db(const Db&) = delete;
    Db& operator=(const Db&) = delete;

    bool connect(const std::string& connection_string, std::string& error);
    void disconnect();
    bool is_connected() const;

    bool exec(const std::string& sql, std::string& error);
    bool query(const std::string& sql, Rows& rows, std::string& error);
    bool exec_params(const std::string& sql, const Params& params, std::string& error);
    bool query_params(const std::string& sql, const Params& params, Rows& rows, std::string& error);

    long long affected_rows() const;
    bool begin(std::string& error);
    bool commit(std::string& error);
    bool rollback(std::string& error);

private:
    bool run(const std::string& sql, const Params* params, Rows* rows, std::string& error);
    bool set_autocommit(bool enabled, std::string& error);

    void* env_ = nullptr;
    void* dbc_ = nullptr;
    long long affected_ = 0;
};

// Назначение: стек отмены и повтора операций администратора.
// Автор: студент, 30.11.2026.



#include <deque>
#include <string>
#include <vector>

struct DbStatement
{
    std::string sql;
    Params params;
};

// Содержимое файла изображения до операции: отмена восстанавливает файл,
// повтор — снова удаляет восстановленный (ФТ-17, ФТ-23).
struct FileRestore
{
    std::string path;
    std::string bytes;
};

struct DbCommand
{
    std::string title;
    std::vector<DbStatement> undo;
    std::vector<DbStatement> redo;
    FileRestore undo_file;
};

bool run_statements(Db& db, const std::vector<DbStatement>& statements, std::string& error);

class History
{
public:
    explicit History(int max_depth = 6);

    void remember(const DbCommand& command);
    bool can_undo() const;
    bool can_redo() const;
    std::vector<std::string> undo_titles() const;
    std::vector<std::string> redo_titles() const;
    bool undo(Db& db, int user_id, std::string& info);
    bool redo(Db& db, int user_id, std::string& info);

private:
    bool run(Db& db, const std::vector<DbStatement>& statements, std::string& error);

    int max_depth_;
    std::deque<DbCommand> undo_stack_;
    std::deque<DbCommand> redo_stack_;
};

// Назначение: журнал приложения с ротацией при достижении 5 МБ (СМ-16).
// Автор: студент, 30.11.2026.



#include <string>

void log_init(const Config& config);
void log_write(const std::string& message);
std::string log_file_path();

// Назначение: вспомогательные функции экранов файлов и копий (размеры, маски, пути).
// Автор: студент, 30.11.2026.



#include <string>
#include <vector>

std::string format_size(long long bytes);
std::string attributes_text(unsigned long attributes);
bool wildcard_match(const std::string& text, const std::string& mask);
std::vector<std::string> working_dirs(const Config& config);
std::string relative_to_base(const std::string& base, const std::string& full);

// Назначение: загрузка изображений позиций: проверка размера, приведение к 300×200 (ФТ-17).
// Автор: студент, 30.11.2026.



#include <string>

// Проверяет расширение файла.
bool image_extension_ok(const std::string& path);

// Копирует изображение в каталог приложения, приводит к 300×200 без искажения пропорций.
// Возвращает имя файла относительно каталога изображений (его и сохраняем в БД).
bool image_upload(const Config& config, const std::string& source_path, std::string& stored_name, std::string& error);

// Полный путь к файлу изображения по значению из БД.
std::string image_full_path(const Config& config, const std::string& stored_name);

// Удаляет файл изображения (используется при замене и откате).
void image_remove(const Config& config, const std::string& stored_name);

// Назначение: первичная настройка базы данных и выполнение sql-скрипта.
// Автор: студент, 30.11.2026.



#include <string>

bool schema_present(Db& db);
bool init_database(const Config& config, std::string& message);

// Назначение: демонстрационные пользователи и заказы для первого запуска.
// Автор: студент, 30.11.2026.



#include <string>

bool seed_demo_users(Db& db, std::string& error);
bool seed_demo_orders(Db& db, std::string& error);

// Назначение: загрузка справочников и выбор значения в консоли.
// Автор: студент, 30.11.2026.



#include <string>
#include <vector>

bool load_refs(Db& db, const std::string& sql, std::vector<RefItem>& items, std::string& error);
bool load_categories(Db& db, std::vector<RefItem>& items, std::string& error);
bool load_manufacturers(Db& db, std::vector<RefItem>& items, std::string& error);
bool load_suppliers(Db& db, std::vector<RefItem>& items, std::string& error);
bool load_units(Db& db, std::vector<RefItem>& items, std::string& error);
bool load_statuses(Db& db, std::vector<RefItem>& items, std::string& error);
bool load_pickup_points(Db& db, std::vector<RefItem>& items, std::string& error);
bool load_clients(Db& db, std::vector<RefItem>& items, std::string& error);

void print_refs(const std::vector<RefItem>& items, const std::string& title);
int choose_ref(const std::vector<RefItem>& items, const std::string& title, bool allow_zero,
               const std::string& zero_label = "— без ограничения");

// Назначение: выборка каталога с поиском, фильтрами и сортировкой.
// Автор: студент, 30.11.2026.



#include <string>
#include <vector>

struct CatalogFilter
{
    std::string search;
    int supplier_id = 0;
    int discount_mode = 0;
    int sort_mode = 0;
    int limit = 10;
    int offset = 0;
};

bool load_items(Db& db, const CatalogFilter& filter, std::vector<Item>& items, int& total, std::string& error);
Item item_from_row(const std::vector<std::string>& row);
bool item_load(Db& db, int item_id, Item& item, std::string& error);
bool item_load_by_article(Db& db, const std::string& article, Item& item, std::string& error);

// Назначение: добавление, изменение и удаление позиций каталога.
// Автор: студент, 30.11.2026.



#include <string>
#include <vector>

bool validate_item(const Item& item, std::string& error);
bool item_article_exists(Db& db, const std::string& article, int exclude_id, bool& exists, std::string& error);
bool item_create(Db& db, Item& item, int user_id, History& history, std::string& error);
bool item_update(Db& db, const Item& original, const Item& updated, const FileRestore& image_restore,
                 int user_id, History& history, std::string& error);
bool item_delete(Db& db, int item_id, int user_id, History& history, std::string& error);

// Назначение: внутренние помощники модуля заказов (транзакции и остатки).
// Автор: студент, 30.11.2026.



#include <string>
#include <vector>

bool exec_statement(Db& db, const DbStatement& statement, std::string& error);
DbStatement line_insert_statement(int order_id, const OrderLine& line);
void append_stock(std::vector<DbStatement>& statements, const std::vector<OrderLine>& lines, int sign);
std::vector<DbStatement> restore_order_statements(const Order& order);
bool order_number_exists(Db& db, const std::string& number, int exclude_id, bool& exists, std::string& error);
bool validate_order(Order& order, std::string& error);

// Назначение: заказы, состав заказов и согласованное изменение остатков.
// Автор: студент, 30.11.2026.



#include <string>
#include <vector>

bool order_load(Db& db, int order_id, Order& order, std::string& error);
bool order_load_by_number(Db& db, const std::string& number, Order& order, std::string& error);
bool orders_load(Db& db, std::vector<Order>& orders, int& total, int offset, int limit, std::string& error);
std::string order_suggest_number(Db& db);
long long order_total(const std::vector<OrderLine>& lines);
bool order_check_stock(Db& db, const Order& order, const Order* old_order, std::string& error);
bool order_create(Db& db, Order& order, int user_id, History& history, std::string& error);
bool order_update(Db& db, const Order& original, const Order& updated, int user_id, History& history,
                  std::string& error);
bool order_delete(Db& db, int order_id, int user_id, History& history, std::string& error);
bool order_status_is_final(const Order& order);

// Назначение: журнал действий пользователей.
// Автор: студент, 30.11.2026.



#include <string>
#include <vector>

struct JournalEntry
{
    std::string created_at;
    std::string user_name;
    std::string action;
    std::string entity;
    std::string entity_id;
    std::string details;
};

struct JournalFilter
{
    int user_id = 0;
    std::string action;
    std::string date_from;
    std::string date_to;
};

void journal_add(Db& db, int user_id, const std::string& action, const std::string& entity,
                 const std::string& entity_id, const std::string& details);
bool journal_load(Db& db, const JournalFilter& filter, int limit, std::vector<JournalEntry>& entries,
                  std::string& error);
bool journal_users(Db& db, std::vector<RefItem>& users, std::string& error);

// Назначение: отчёты и выгрузка в CSV и XML.
// Автор: студент, 30.11.2026.



#include <string>
#include <vector>

struct ReportData
{
    std::string name;
    std::vector<std::string> headers;
    Rows rows;
};

bool build_stock_report(Db& db, ReportData& report, std::string& error);
bool build_orders_report(Db& db, const std::string& date_from, const std::string& date_to, ReportData& report,
                         std::string& error);
bool build_users_report(Db& db, ReportData& report, std::string& error);
bool build_pickup_report(Db& db, ReportData& report, std::string& error);

bool export_report(const Config& config, const ReportData& report, const std::string& file_base, std::string& csv_path,
                   std::string& xml_path, std::string& error);

// Назначение: резервные копии БД и изображений, хранение 7 последних (СМ-15).
// Автор: студент, 30.11.2026.



#include <string>
#include <vector>

struct BackupInfo
{
    std::string name;
    std::string path;
    long long size_bytes = 0;
    bool db_ok = false;
    bool images_ok = false;
};

bool create_backup(Db& db, const Config& config, BackupInfo& info, std::string& error);
std::vector<BackupInfo> list_backups(const Config& config);
bool cleanup_backups(const Config& config, int keep, std::string& error);

// Назначение: резервное копирование по расписанию в фоне (СМ-21).
// Автор: студент, 30.11.2026.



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

// Назначение: рабочие каталоги, опрос компьютера и контроль свободного места (СМ-01, СМ-02, СМ-12).
// Автор: студент, 30.11.2026.



#include <string>
#include <vector>

struct SystemStatus
{
    SysInfo info;
    std::vector<DiskInfo> disks;
    std::vector<PrinterEntry> printers;
    bool low_space = false;
    long long app_free_bytes = 0;
};

bool ensure_working_dirs(const Config& config, std::string& error);
bool collect_system(Db& db, const Config& config, SystemStatus& status, std::string& error);
bool space_allows(const Config& config, std::string& reason);
std::string format_gb(long long bytes);

// Назначение: звуковые и визуальные уведомления, журнал событий устройства (СМ-06..СМ-09).
// Автор: студент, 30.11.2026.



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

// Назначение: вход в систему с блокировкой после неудачных попыток.
// Автор: студент, 30.11.2026.



#include <string>

bool auth_login(Db& db, const std::string& login, const std::string& password, User& user, std::string& error);

// Назначение: правила очистки данных заказчика (ДН-04). Чистые функции без БД.
// Автор: студент, 30.11.2026.


#include <string>
#include <utility>
#include <vector>

std::string collapse_spaces(const std::string& text);
std::string utf8_lower(const std::string& text);
std::string norm_name(const std::string& text);
std::string norm_address(const std::string& text);
std::string clean_article(const std::string& text);

bool parse_rub(const std::string& text, long long& cents);
bool parse_int_any(const std::string& text, int& value);
bool parse_percent_any(const std::string& text, int& hundredths, bool& clamped);

std::string clean_role(const std::string& text);
std::string clean_gender(const std::string& text);
std::string clean_phone(const std::string& text);
std::string clean_email(const std::string& text);
bool parse_date_any(const std::string& text, std::string& iso);
bool parse_datetime_any(const std::string& text, std::string& iso_datetime);
std::string clean_order_number(const std::string& text);
bool parse_composition(const std::string& text, std::vector<std::pair<std::string, int>>& lines);

std::string clean_device(const std::string& text);
std::string clean_event(const std::string& text);
bool parse_tone_hz(const std::string& text, int& hz);
int extract_duration_ms(const std::string& comment);

// Назначение: поиск дублей клиентов (телефон, email, ФИО + дата рождения; транзитивно).
// Автор: студент, 30.11.2026.


#include <string>
#include <vector>

struct ClientRecord
{
    int id = 0;
    std::string full_name;
    std::string phone_norm;
    std::string email_norm;
    std::string birth_date;
};

struct DuplicateGroup
{
    std::vector<int> member_ids;
    std::vector<std::string> reasons;
};

// Группы из двух и более записей. Порядок устойчивый: по первому идентификатору группы.
std::vector<DuplicateGroup> find_duplicates(const std::vector<ClientRecord>& clients);

// Назначение: консольный интерфейс: цвета, заголовки, ввод и сообщения.
// Автор: студент, 30.11.2026.


#include <string>

namespace ui
{
const int kDefault = 7;
const int kGray = 8;
const int kCyan = 11;
const int kRed = 12;
const int kYellow = 14;
const int kGreen = 10;
const int kBrown = 6;
const int kBlack = 0;
const int kDiscountBackground = 3;
const int kEmptyBackground = 11;
} // namespace ui

void console_setup();
void clear_screen();
void set_color(int foreground, int background = 0);
void reset_color();
int console_width();
void print_app_header(const std::string& screen, const std::string& user_name);
void print_separator(char symbol, int width);
void print_ok(const std::string& text);
void print_info(const std::string& text);
void print_warn(const std::string& text);
void print_error(const std::string& text);
void pause_screen();
std::string read_text(const std::string& prompt);
int read_int(const std::string& prompt, int min_value, int max_value);
std::string read_password(const std::string& prompt);
bool ask_yes_no(const std::string& question);

// Назначение: объявления экранов приложения.
// Автор: студент, 30.11.2026.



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

// Назначение: внутренние помощники экранов заказов (просмотр, ввод полей, формы).
// Автор: студент, 30.11.2026.



#include <string>
#include <vector>

std::string ref_name(const std::vector<RefItem>& items, int id);
void print_lines(const Order& order);
void print_order(const Order& order);

bool choose_status(Db& db, Order& order);
bool choose_customer(Db& db, Order& order);
bool choose_pickup(Db& db, Order& order);
void edit_dates(Order& order);

void view_order(Db& db, const User& user, History& history, const Order& original);
void create_order_flow(Db& db, const User& user, History& history);
void delete_order_flow(Db& db, const User& user, History& history);

