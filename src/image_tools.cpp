// Назначение: загрузка изображений позиций: проверка размера, приведение к 300×200 (ФТ-17).
// Автор: студент, 30.11.2026.

#include "image_tools.h"

#include "dates.h"
#include "platform.h"
#include "text.h"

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
