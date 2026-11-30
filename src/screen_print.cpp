// Назначение: экран печати талона получения заказа и PDF (СМ-03..СМ-05).
// Автор: студент, 30.11.2026.

#include "screens.h"

#include "applog.h"
#include "dates.h"
#include "journal.h"
#include "money.h"
#include "orders.h"
#include "platform.h"
#include "system_checks.h"
#include "ui.h"

#include <iostream>
#include <string>
#include <vector>

namespace
{
std::vector<std::string> receipt_lines(const Order& order)
{
    std::vector<std::string> lines;
    lines.push_back("Магазин музыкальных инструментов «Гармония»");
    lines.push_back("ТАЛОН ПОЛУЧЕНИЯ ЗАКАЗА");
    lines.push_back("--------------------------------------------------");
    lines.push_back("Заказ: " + order.number + "    Дата заказа: " + iso_to_display(order.order_date));
    lines.push_back("Дата доставки: " + iso_to_display(order.delivery_date));
    lines.push_back("Пункт выдачи: " + order.pickup_address);
    lines.push_back("Клиент: " + order.customer_name);
    lines.push_back("");
    lines.push_back("Состав заказа:");
    for (const auto& line : order.lines)
    {
        long long line_total = final_price(line.unit_price_cents, line.discount_hundredths) * line.quantity;
        lines.push_back("  " + line.article + " " + line.name);
        lines.push_back("     " + std::to_string(line.quantity) + " x " + format_money(line.unit_price_cents) +
                        " - " + format_percent(line.discount_hundredths) + " = " + format_money(line_total));
    }
    lines.push_back("");
    lines.push_back("Итог: " + format_money(order_total(order.lines)));
    lines.push_back("Код получения: " + order.pickup_code);
    lines.push_back("");
    lines.push_back("Спасибо за покупку!");
    return lines;
}
} // namespace

void print_screen(Db& db, const User& user, const Config& config)
{
    clear_screen();
    print_app_header("Печать талона получения", user.full_name);
    std::string number = read_text("  Номер заказа (0 — назад): ");
    if (number.empty() || number == "0")
    {
        return;
    }
    Order order;
    std::string error;
    if (!order_load_by_number(db, number, order, error))
    {
        print_error(error);
        pause_screen();
        return;
    }
    std::vector<std::string> lines = receipt_lines(order);
    std::cout << "\n  Предпросмотр:\n";
    for (const auto& line : lines)
    {
        std::cout << "    " << line << "\n";
    }

    std::vector<PrinterEntry> printers = platform_printers();
    std::cout << "\n  Принтеры:\n";
    for (size_t index = 0; index < printers.size(); ++index)
    {
        std::cout << "    " << (index + 1) << ". " << printers[index].name
                  << (printers[index].is_default ? " (по умолчанию)" : "") << "\n";
    }
    std::cout << "    " << (printers.size() + 1) << ". Сохранить в PDF (каталог экспорта)\n";

    int choice = read_int("  Выбор (0 — отмена): ", 0, static_cast<int>(printers.size()) + 1);
    if (choice == 0)
    {
        return;
    }
    std::string reason;
    if (!space_allows(config, reason))
    {
        print_warn(reason);
        pause_screen();
        return;
    }

    std::string document = "Талон заказа " + order.number;
    if (choice == static_cast<int>(printers.size()) + 1)
    {
        std::string path = config.export_dir + "\\receipt_" + order.number + "_" + timestamp_for_file() + ".pdf";
        std::cout << "  Печать в PDF...\n";
        if (platform_print_pdf(document, config.path(path), lines, error))
        {
            print_ok("PDF сохранён: " + path);
            journal_add(db, user.id, "Печать", "Заказ", order.number, "PDF: " + path);
            log_write("Талон заказа " + order.number + " сохранён в PDF: " + path);
        }
        else
        {
            print_error("Не удалось напечатать PDF: " + error);
        }
    }
    else
    {
        const std::string& printer = printers[static_cast<size_t>(choice - 1)].name;
        std::cout << "  Печать на '" << printer << "'...\n";
        if (platform_print(printer, document, lines, error))
        {
            print_ok("Документ отправлен на печать.");
            journal_add(db, user.id, "Печать", "Заказ", order.number, "Принтер: " + printer);
            log_write("Талон заказа " + order.number + " отправлен на принтер " + printer);
        }
        else
        {
            print_error("Ошибка печати: " + error);
        }
    }
    pause_screen();
}
