// Назначение: экран отчётов и выгрузок в каталог экспорта.
// Автор: студент, 30.11.2026.

#include "screens.h"

#include "dates.h"
#include "reports.h"
#include "system_checks.h"
#include "ui.h"

#include <iostream>

namespace
{
void show_preview(const ReportData& report, size_t limit)
{
    std::cout << "  " << report.name << " (строк: " << report.rows.size() << ")\n";
    std::string header_line;
    for (size_t index = 0; index < report.headers.size(); ++index)
    {
        if (index > 0)
        {
            header_line += " | ";
        }
        header_line += report.headers[index];
    }
    set_color(ui::kBrown);
    std::cout << "  " << header_line << "\n";
    reset_color();
    size_t printed = 0;
    for (const auto& row : report.rows)
    {
        if (printed >= limit)
        {
            std::cout << "  ...\n";
            break;
        }
        std::string line;
        for (size_t index = 0; index < row.size(); ++index)
        {
            if (index > 0)
            {
                line += " | ";
            }
            line += row[index];
        }
        std::cout << "  " << line << "\n";
        ++printed;
    }
}

bool export_and_print(const Config& config, const ReportData& report, const std::string& file_base)
{
    std::string reason;
    if (!space_allows(config, reason))
    {
        print_warn(reason);
        return false;
    }
    std::string csv_path;
    std::string xml_path;
    std::string error;
    if (!export_report(config, report, file_base, csv_path, xml_path, error))
    {
        print_error(error);
        return false;
    }
    print_ok("CSV: " + csv_path);
    print_ok("XML: " + xml_path);
    return true;
}

void stock_report(Db& db, const Config& config)
{
    ReportData report;
    std::string error;
    if (!build_stock_report(db, report, error))
    {
        print_error(error);
        return;
    }
    show_preview(report, 15);
    export_and_print(config, report, "report_stock");
}

void orders_report(Db& db, const Config& config)
{
    std::string from_iso;
    std::string to_iso;
    std::string text = read_text("  Дата с (дд.мм.гггг, пусто — без ограничения): ");
    if (!text.empty())
    {
        if (!parse_date_ddmmyyyy(text, from_iso))
        {
            print_warn("Неверная дата, ограничение не применено.");
            from_iso.clear();
        }
    }
    text = read_text("  Дата по (дд.мм.гггг, пусто — без ограничения): ");
    if (!text.empty())
    {
        if (!parse_date_ddmmyyyy(text, to_iso))
        {
            print_warn("Неверная дата, ограничение не применено.");
            to_iso.clear();
        }
    }

    ReportData report;
    std::string error;
    if (!build_orders_report(db, from_iso, to_iso, report, error))
    {
        print_error(error);
        return;
    }
    show_preview(report, 15);
    export_and_print(config, report, "report_orders");
}

void users_report(Db& db, const Config& config)
{
    ReportData report;
    std::string error;
    if (!build_users_report(db, report, error))
    {
        print_error(error);
        return;
    }
    show_preview(report, 15);
    export_and_print(config, report, "report_users");
}

void pickup_report(Db& db, const Config& config)
{
    ReportData report;
    std::string error;
    if (!build_pickup_report(db, report, error))
    {
        print_error(error);
        return;
    }
    show_preview(report, 15);
    export_and_print(config, report, "report_pickup_points");
}
} // namespace

void reports_screen(Db& db, const User& user, const Config& config)
{
    for (;;)
    {
        clear_screen();
        print_app_header("Отчёты и выгрузки", user.full_name);
        std::cout << "  1 — остатки и позиции\n";
        std::cout << "  2 — заказы за период\n";
        std::cout << "  3 — пользователи\n";
        std::cout << "  4 — пункты выдачи\n";
        std::cout << "  0 — назад\n";
        std::cout << "  Каталог экспорта: " << config.path(config.export_dir) << "\n";

        int choice = read_int("  Выбор: ", 0, 4);
        if (choice <= 0)
        {
            return;
        }
        if (choice == 1)
        {
            stock_report(db, config);
        }
        else if (choice == 2)
        {
            orders_report(db, config);
        }
        else if (choice == 3)
        {
            users_report(db, config);
        }
        else
        {
            pickup_report(db, config);
        }
        pause_screen();
    }
}
