# ПД-06. Словарь данных

База данных `Garmoniya` (SQL Server). Схема `dbo`, имена объектов —
`snake_case`, первичный ключ — `id_<таблица>`, внешний ключ — `fk_<дочерняя>_<родительская>`,
индекс — `ix_<таблица>_<поля>`, ограничения — `pk_`, `uq_`, `ck_`, `df_`.
Скрипты: [`sql/schema.sql`](../sql/schema.sql), [`sql/schema_extra.sql`](../sql/schema_extra.sql).

## 1. Справочные таблицы

### role — роли доступа

| Поле | Тип | Обяз. | Ограничения | Описание |
|---|---|:-:|---|---|
| id_role | INT IDENTITY | да | PK | Идентификатор роли |
| name | NVARCHAR(40) | да | UQ; CHECK `guest/client/manager/admin` | Код роли |

### category — категории позиций

| Поле | Тип | Обяз. | Ограничения | Описание |
|---|---|:-:|---|---|
| id_category | INT IDENTITY | да | PK | Идентификатор |
| name | NVARCHAR(80) | да | UQ | Название категории |

### manufacturer — производители

| Поле | Тип | Обяз. | Ограничения | Описание |
|---|---|:-:|---|---|
| id_manufacturer | INT IDENTITY | да | PK | Идентификатор |
| name | NVARCHAR(80) | да | UQ | Название производителя |

### supplier — поставщики

| Поле | Тип | Обяз. | Ограничения | Описание |
|---|---|:-:|---|---|
| id_supplier | INT IDENTITY | да | PK | Идентификатор |
| name | NVARCHAR(120) | да | UQ | Название поставщика |

### unit — единицы измерения

| Поле | Тип | Обяз. | Ограничения | Описание |
|---|---|:-:|---|---|
| id_unit | INT IDENTITY | да | PK | Идентификатор |
| name | NVARCHAR(30) | да | UQ | Единица (шт., компл., набор) |

### order_status — статусы заказов

| Поле | Тип | Обяз. | Ограничения | Описание |
|---|---|:-:|---|---|
| id_order_status | INT IDENTITY | да | PK | Идентификатор |
| name | NVARCHAR(40) | да | UQ | Название статуса |
| is_final | BIT | да | DF 0 | 1 — конечный статус (Завершён, Отменён) |

### pickup_point — пункты выдачи

| Поле | Тип | Обяз. | Ограничения | Описание |
|---|---|:-:|---|---|
| id_pickup_point | INT IDENTITY | да | PK | Идентификатор |
| address | NVARCHAR(200) | да | | Адрес пункта |
| work_hours | NVARCHAR(60) | да | | Режим работы |
| phone | NVARCHAR(30) | да | | Телефон |
| address_norm | NVARCHAR(200) | нет | IX `ix_pickup_point_norm` | Нормализованный адрес для идемпотентного импорта |
| import_no | INT | нет | | Номер пункта в файле заказчика |

## 2. Пользователи и журнал

### app_user — пользователи

| Поле | Тип | Обяз. | Ограничения | Описание |
|---|---|:-:|---|---|
| id_user | INT IDENTITY | да | PK | Идентификатор |
| id_role | INT | да | FK → role | Роль |
| full_name | NVARCHAR(150) | да | | ФИО |
| login | NVARCHAR(50) | да | UQ | Логин |
| password_salt | NVARCHAR(64) | да | | Соль PBKDF2 |
| password_hash | NVARCHAR(128) | да | | Хэш PBKDF2-HMAC-SHA256 |
| phone | NVARCHAR(30) | нет | | Телефон |
| phone_norm | NVARCHAR(20) | нет | IX `ix_app_user_phone` | Нормализованный телефон |
| email | NVARCHAR(120) | нет | | Email |
| email_norm | NVARCHAR(120) | нет | IX `ix_app_user_email` | Email в нижнем регистре |
| gender | NVARCHAR(10) | нет | CHECK `м/ж` | Пол |
| birth_date | DATE | нет | | Дата рождения |
| failed_attempts | INT | да | DF 0; CHECK ≥ 0 | Число неудачных попыток |
| locked_until | DATETIME2 | нет | | Блокировка до |
| created_at | DATETIME2 | да | DF SYSDATETIME() | Дата создания |

### action_log — журнал действий

| Поле | Тип | Обяз. | Ограничения | Описание |
|---|---|:-:|---|---|
| id_log | BIGINT IDENTITY | да | PK | Идентификатор |
| id_user | INT | да | FK → app_user | Кто выполнил |
| action_type | NVARCHAR(40) | да | IX | Тип операции |
| entity | NVARCHAR(40) | да | | Объект |
| entity_id | NVARCHAR(40) | нет | | Идентификатор объекта |
| details | NVARCHAR(500) | нет | | Подробности (без паролей) |
| created_at | DATETIME2 | да | DF SYSDATETIME(); IX | Когда |

## 3. Каталог и заказы

### item — позиции каталога

| Поле | Тип | Обяз. | Ограничения | Описание |
|---|---|:-:|---|---|
| id_item | INT IDENTITY | да | PK | Идентификатор |
| article | NVARCHAR(20) | да | UQ | Артикул |
| id_category | INT | да | FK → category; IX | Категория |
| name | NVARCHAR(150) | да | IX | Наименование |
| description | NVARCHAR(500) | нет | | Описание |
| id_manufacturer | INT | да | FK → manufacturer | Производитель |
| id_supplier | INT | да | FK → supplier; IX | Поставщик |
| price | DECIMAL(12,2) | да | CHECK ≥ 0 | Цена |
| id_unit | INT | да | FK → unit | Единица |
| stock_qty | INT | да | CHECK ≥ 0; IX | Остаток |
| discount_percent | DECIMAL(5,2) | да | CHECK 0…100; IX | Скидка, % |
| image_path | NVARCHAR(255) | нет | | Относительный путь к фото |
| row_version | INT | да | DF 1 | Версия строки (оптимистическая блокировка) |

### shop_order — заказы

| Поле | Тип | Обяз. | Ограничения | Описание |
|---|---|:-:|---|---|
| id_order | INT IDENTITY | да | PK | Идентификатор |
| order_number | NVARCHAR(30) | да | UQ | Номер заказа |
| id_order_status | INT | да | FK → order_status; IX | Статус |
| id_pickup_point | INT | да | FK → pickup_point | Пункт выдачи |
| id_customer | INT | да | FK → app_user; IX | Клиент |
| order_date | DATE | да | IX | Дата заказа |
| delivery_date | DATE | нет | CHECK ≥ order_date | Дата доставки |
| pickup_code | NVARCHAR(10) | да | | Код получения |
| total_amount | DECIMAL(14,2) | да | DF 0; CHECK ≥ 0 | Итог |
| created_at | DATETIME2 | да | DF SYSDATETIME() | Создан |
| row_version | INT | да | DF 1 | Версия строки |

### order_item — состав заказа

| Поле | Тип | Обяз. | Ограничения | Описание |
|---|---|:-:|---|---|
| id_order_item | INT IDENTITY | да | PK | Идентификатор |
| id_order | INT | да | FK → shop_order ON DELETE CASCADE | Заказ |
| id_item | INT | да | FK → item; IX | Позиция |
| quantity | INT | да | CHECK > 0 | Количество |
| unit_price | DECIMAL(12,2) | да | CHECK ≥ 0 | Цена на момент заказа |
| discount_percent | DECIMAL(5,2) | да | CHECK 0…100 | Скидка на момент заказа |
| | | | UQ (id_order, id_item) | Одна позиция — одна строка |

## 4. Служебные таблицы системного модуля и импорта

### system_info — сведения о компьютере (СМ-01)

| Поле | Тип | Обяз. | Ограничения | Описание |
|---|---|:-:|---|---|
| id_system_info | INT IDENTITY | да | PK | Идентификатор опроса |
| collected_at | DATETIME2 | да | DF SYSDATETIME() | Время опроса |
| computer_name | NVARCHAR(100) | да | | Имя компьютера |
| os_version | NVARCHAR(150) | да | | Версия ОС |
| cpu_model | NVARCHAR(150) | да | | Модель процессора |
| cpu_cores | INT | да | CHECK > 0 | Логических ядер |

### disk_info — диски (СМ-01)

| Поле | Тип | Обяз. | Ограничения | Описание |
|---|---|:-:|---|---|
| id_disk_info | INT IDENTITY | да | PK | Идентификатор |
| id_system_info | INT | да | FK → system_info ON DELETE CASCADE | Опрос |
| disk_name | NVARCHAR(16) | да | | Имя диска |
| file_system | NVARCHAR(32) | да | | Файловая система |
| total_gb | DECIMAL(12,2) | да | | Объём, ГБ |
| free_gb | DECIMAL(12,2) | да | CHECK ≥ 0 | Свободно, ГБ |

### printer_info — принтеры (СМ-01)

| Поле | Тип | Обяз. | Ограничения | Описание |
|---|---|:-:|---|---|
| id_printer_info | INT IDENTITY | да | PK | Идентификатор |
| id_system_info | INT | да | FK → system_info ON DELETE CASCADE | Опрос |
| name | NVARCHAR(200) | да | | Имя принтера |
| is_default | BIT | да | DF 0 | Принтер по умолчанию |

### device_event — журнал аудиоустройства (СМ-10, СМ-11)

| Поле | Тип | Обяз. | Ограничения | Описание |
|---|---|:-:|---|---|
| id_device_event | BIGINT IDENTITY | да | PK | Идентификатор |
| event_time | DATETIME2 | да | IX | Время события |
| device_name | NVARCHAR(60) | да | | Устройство |
| event_name | NVARCHAR(80) | да | | Событие |
| tone_hz | INT | нет | CHECK 20…20000 | Тональность |
| duration_ms | INT | нет | | Длительность |
| volume_percent | INT | нет | CHECK 0…100 | Громкость |
| message | NVARCHAR(200) | нет | | Сообщение |
| source | NVARCHAR(40) | да | DF «эмуляция» | Источник события |

### import_run — запуски загрузки (ДН-05)

| Поле | Тип | Обяз. | Ограничения | Описание |
|---|---|:-:|---|---|
| id_import_run | INT IDENTITY | да | PK | Идентификатор |
| file_name | NVARCHAR(260) | да | | Имя файла |
| kind | NVARCHAR(20) | да | CHECK `items/users/pickup/devices/orders` | Вид данных |
| started_at | DATETIME2 | да | | Начало |
| finished_at | DATETIME2 | нет | | Окончание |
| total_rows | INT | да | DF 0 | Всего строк |
| accepted | INT | да | DF 0 | Принято |
| fixed_rows | INT | да | DF 0 | Исправлено |
| rejected | INT | да | DF 0 | Отклонено |
| status | NVARCHAR(20) | да | | Итог |
| report_path | NVARCHAR(260) | нет | | Путь к отчёту |

## 5. Связи

```
role 1 ─── N app_user 1 ─── N shop_order 1 ─── N order_item N ─── 1 item
                  │                │                             │
                  │                ├── N order_status            ├── category
                  │                └── N pickup_point            ├── manufacturer
                  └── N action_log                                 ├── supplier
                                                                   └── unit
system_info 1 ─── N disk_info
system_info 1 ─── N printer_info
```

ER-диаграмма: [`docs/er_diagram.md`](er_diagram.md), рисунок
[`docs/er_diagram.svg`](er_diagram.svg).
