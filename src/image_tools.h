// Назначение: загрузка изображений позиций: проверка размера, приведение к 300×200 (ФТ-17).
// Автор: студент, 30.11.2026.

#pragma once

#include "config.h"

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
