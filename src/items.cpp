// Назначение: позиции каталога и изображения.
// Автор: студент, 30.11.2026.

#include "app.h"

#include <windows.h>
#include <gdiplus.h>
#include <string>
#include <vector>




namespace
{
Params item_values(const Item& item)
{
    Params params;
    params.push_back(item.article);
    params.push_back(std::to_string(item.category_id));
    params.push_back(item.name);
    params.push_back(item.description.empty() ? Param() : Param(item.description));
    params.push_back(std::to_string(item.manufacturer_id));
    params.push_back(std::to_string(item.supplier_id));
    params.push_back(money_to_sql(item.price_cents));
    params.push_back(std::to_string(item.unit_id));
    params.push_back(std::to_string(item.stock_qty));
    params.push_back(percent_to_sql(item.discount_hundredths));
    params.push_back(item.image_path.empty() ? Param() : Param(item.image_path));
    return params;
}

std::vector<DbStatement> item_insert_statements(const Item& item, bool with_id)
{
    std::vector<DbStatement> statements;
    Params values = item_values(item);
    std::string columns = "article, id_category, name, description, id_manufacturer, id_supplier, price, id_unit, "
                          "stock_qty, discount_percent, image_path";
    std::string marks = "?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?";
    if (with_id)
    {
        columns = "id_item, " + columns;
        marks = "?, " + marks;
        values.insert(values.begin(), std::to_string(item.id));
        statements.push_back({"SET IDENTITY_INSERT item ON", Params()});
    }
    DbStatement insert;
    insert.sql = "INSERT INTO item (" + columns + ") VALUES (" + marks + ")";
    insert.params = values;
    statements.push_back(insert);
    if (with_id)
    {
        statements.push_back({"SET IDENTITY_INSERT item OFF", Params()});
    }
    return statements;
}

DbStatement item_update_statement(const Item& item)
{
    DbStatement statement;
    statement.sql = "UPDATE item SET article = ?, id_category = ?, name = ?, description = ?, id_manufacturer = ?, "
                    "id_supplier = ?, price = ?, id_unit = ?, stock_qty = ?, discount_percent = ?, image_path = ? "
                    "WHERE id_item = ?";
    statement.params = item_values(item);
    statement.params.push_back(std::to_string(item.id));
    return statement;
}

DbStatement item_delete_statement(int item_id)
{
    return {"DELETE FROM item WHERE id_item = ?", Params{std::to_string(item_id)}};
}

std::vector<DbStatement> item_insert_cleanup(const Item& item)
{
    std::vector<DbStatement> statements;
    statements.push_back(item_delete_statement(item.id));
    return statements;
}
} // namespace

bool validate_item(const Item& item, std::string& error)
{
    if (item.article.empty() || item.article.size() > 20)
    {
        error = "Артикул обязателен и не длиннее 20 символов.";
        return false;
    }
    if (item.category_id <= 0 || item.manufacturer_id <= 0 || item.supplier_id <= 0 || item.unit_id <= 0)
    {
        error = "Выберите категорию, производителя, поставщика и единицу измерения.";
        return false;
    }
    if (item.name.empty() || item.name.size() > 150)
    {
        error = "Наименование обязательно и не длиннее 150 символов.";
        return false;
    }
    if (item.description.size() > 500)
    {
        error = "Описание не длиннее 500 символов.";
        return false;
    }
    if (item.price_cents < 0)
    {
        error = "Цена не может быть отрицательной.";
        return false;
    }
    if (item.stock_qty < 0)
    {
        error = "Количество на складе не может быть отрицательным.";
        return false;
    }
    if (item.discount_hundredths < 0 || item.discount_hundredths > 10000)
    {
        error = "Скидка должна быть от 0 до 100 %.";
        return false;
    }
    return true;
}

bool item_article_exists(Db& db, const std::string& article, int exclude_id, bool& exists, std::string& error)
{
    Params params;
    params.push_back(article);
    params.push_back(std::to_string(exclude_id));
    Rows rows;
    if (!db.query_params("SELECT COUNT(*) FROM item WHERE article = ? AND id_item <> ?", params, rows, error))
    {
        return false;
    }
    exists = std::stoi(rows[0][0]) > 0;
    return true;
}

bool item_create(Db& db, Item& item, int user_id, History& history, std::string& error)
{
    if (!validate_item(item, error))
    {
        return false;
    }
    bool exists = false;
    if (!item_article_exists(db, item.article, 0, exists, error))
    {
        return false;
    }
    if (exists)
    {
        error = "Артикул " + item.article + " уже используется.";
        return false;
    }

    Params params = item_values(item);
    Rows rows;
    const char* sql =
        "INSERT INTO item (article, id_category, name, description, id_manufacturer, id_supplier, price, id_unit, "
        "stock_qty, discount_percent, image_path) OUTPUT INSERTED.id_item VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)";
    if (!db.query_params(sql, params, rows, error))
    {
        return false;
    }
    item.id = std::stoi(rows[0][0]);

    DbCommand command;
    command.title = "Добавление позиции " + item.article;
    command.undo = item_insert_cleanup(item);
    command.redo = item_insert_statements(item, true);
    history.remember(command);
    journal_add(db, user_id, "Добавление", "Позиция", item.article, item.name);
    return true;
}

bool item_update(Db& db, const Item& original, const Item& updated, const FileRestore& image_restore,
                 int user_id, History& history, std::string& error)
{
    if (!validate_item(updated, error))
    {
        return false;
    }
    bool exists = false;
    if (!item_article_exists(db, updated.article, original.id, exists, error))
    {
        return false;
    }
    if (exists)
    {
        error = "Артикул " + updated.article + " уже используется.";
        return false;
    }

    std::vector<DbStatement> statements;
    statements.push_back(item_update_statement(updated));
    if (!run_statements(db, statements, error))
    {
        return false;
    }

    DbCommand command;
    command.title = "Изменение позиции " + updated.article;
    command.undo.push_back(item_update_statement(original));
    command.redo.push_back(item_update_statement(updated));
    command.undo_file = image_restore;
    history.remember(command);
    journal_add(db, user_id, "Редактирование", "Позиция", updated.article, updated.name);
    return true;
}

bool item_delete(Db& db, int item_id, int user_id, History& history, std::string& error)
{
    Item item;
    if (!item_load(db, item_id, item, error))
    {
        return false;
    }

    Params params;
    params.push_back(std::to_string(item_id));
    Rows rows;
    if (!db.query_params("SELECT TOP 1 o.order_number FROM order_item oi "
                         "JOIN shop_order o ON o.id_order = oi.id_order WHERE oi.id_item = ?",
                         params, rows, error))
    {
        return false;
    }
    if (!rows.empty())
    {
        error = "Позиция «" + item.name + "» входит в заказ " + rows[0][0] + " и не может быть удалена.";
        return false;
    }

    std::vector<DbStatement> statements;
    statements.push_back(item_delete_statement(item_id));
    if (!run_statements(db, statements, error))
    {
        return false;
    }

    DbCommand command;
    command.title = "Удаление позиции " + item.article;
    command.undo = item_insert_statements(item, true);
    command.redo = item_insert_cleanup(item);
    history.remember(command);
    journal_add(db, user_id, "Удаление", "Позиция", item.article, item.name);
    return true;
}




#include <windows.h>
#include <gdiplus.h>

#include <string>
#include <vector>

namespace
{
const int kTargetWidth = 300;
const int kTargetHeight = 200;
const long long kMaxBytes = 300 * 1024;

bool get_encoder(const wchar_t* mime, CLSID& clsid)
{
    UINT count = 0;
    UINT size = 0;
    Gdiplus::GetImageEncodersSize(&count, &size);
    if (size == 0)
    {
        return false;
    }
    std::vector<BYTE> buffer(size);
    Gdiplus::ImageCodecInfo* codecs = reinterpret_cast<Gdiplus::ImageCodecInfo*>(buffer.data());
    if (Gdiplus::GetImageEncoders(count, size, codecs) != Gdiplus::Ok)
    {
        return false;
    }
    for (UINT index = 0; index < count; ++index)
    {
        if (wcscmp(codecs[index].MimeType, mime) == 0)
        {
            clsid = codecs[index].Clsid;
            return true;
        }
    }
    return false;
}

bool resize_image(const std::string& source, const std::string& target, std::string& error)
{
    Gdiplus::GdiplusStartupInput input;
    ULONG_PTR token = 0;
    if (Gdiplus::GdiplusStartup(&token, &input, NULL) != Gdiplus::Ok)
    {
        error = "Не удалось запустить графическую подсистему GDI+.";
        return false;
    }

    bool ok = false;
    {
        Gdiplus::Bitmap image(to_wide(source).c_str());
        if (image.GetLastStatus() != Gdiplus::Ok)
        {
            error = "Файл не является поддерживаемым изображением.";
        }
        else
        {
            int width = static_cast<int>(image.GetWidth());
            int height = static_cast<int>(image.GetHeight());
            if (width <= 0 || height <= 0)
            {
                error = "У изображения нулевой размер.";
            }
            else
            {
                double scale_x = static_cast<double>(kTargetWidth) / width;
                double scale_y = static_cast<double>(kTargetHeight) / height;
                double scale = scale_x < scale_y ? scale_x : scale_y;
                int draw_width = static_cast<int>(width * scale + 0.5);
                int draw_height = static_cast<int>(height * scale + 0.5);
                if (draw_width < 1)
                {
                    draw_width = 1;
                }
                if (draw_height < 1)
                {
                    draw_height = 1;
                }
                int left = (kTargetWidth - draw_width) / 2;
                int top = (kTargetHeight - draw_height) / 2;

                Gdiplus::Bitmap canvas(kTargetWidth, kTargetHeight, PixelFormat32bppARGB);
                Gdiplus::Graphics graphics(&canvas);
                graphics.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
                graphics.SetSmoothingMode(Gdiplus::SmoothingModeHighQuality);
                graphics.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
                graphics.Clear(Gdiplus::Color(255, 255, 255));
                graphics.DrawImage(&image, Gdiplus::Rect(left, top, draw_width, draw_height));

                CLSID png;
                if (!get_encoder(L"image/png", png))
                {
                    error = "Кодировщик PNG недоступен.";
                }
                else if (canvas.Save(to_wide(target).c_str(), &png, NULL) != Gdiplus::Ok)
                {
                    error = "Не удалось сохранить изображение 300×200.";
                }
                else
                {
                    ok = true;
                }
            }
        }
    }

    Gdiplus::GdiplusShutdown(token);
    return ok;
}
} // namespace

bool image_extension_ok(const std::string& path)
{
    std::string lower = lower_ascii(path);
    return lower.size() > 4 &&
           (lower.substr(lower.size() - 4) == ".png" || lower.substr(lower.size() - 4) == ".jpg" ||
            lower.substr(lower.size() - 4) == ".bmp" || lower.substr(lower.size() - 5) == ".jpeg" ||
            lower.substr(lower.size() - 4) == ".gif");
}

bool image_upload(const Config& config, const std::string& source_path, std::string& stored_name, std::string& error)
{
    if (!platform_path_exists(source_path))
    {
        error = "Файл изображения не найден: " + source_path;
        return false;
    }
    if (!image_extension_ok(source_path))
    {
        error = "Поддерживаются файлы PNG, JPG, JPEG, BMP, GIF.";
        return false;
    }
    long long size = platform_file_size(source_path);
    if (size > kMaxBytes)
    {
        error = "Размер файла " + std::to_string(size / 1024) + " КБ превышает 300 КБ.";
        return false;
    }

    std::string images_dir = config.path(config.image_dir);
    if (!platform_path_exists(images_dir) && !platform_make_dir(images_dir))
    {
        error = "Не удалось создать каталог изображений: " + images_dir;
        return false;
    }

    static int counter = 0;
    ++counter;
    stored_name = "img_" + timestamp_for_file() + "_" + std::to_string(counter) + ".png";
    std::string target = images_dir + "\\" + stored_name;
    if (!resize_image(source_path, target, error))
    {
        return false;
    }
    if (!platform_path_exists(target))
    {
        error = "Изображение не сохранено.";
        return false;
    }
    return true;
}

std::string image_full_path(const Config& config, const std::string& stored_name)
{
    if (stored_name.size() > 1 && stored_name[1] == ':')
    {
        return stored_name;
    }
    return config.path(config.image_dir) + "\\" + stored_name;
}

void image_remove(const Config& config, const std::string& stored_name)
{
    if (stored_name.empty())
    {
        return;
    }
    std::string full = image_full_path(config, stored_name);
    if (platform_path_exists(full))
    {
        platform_set_readonly(full, false);
        platform_delete_file(full);
    }
}
