# ER-диаграмма базы данных

Схема не ниже третьей нормальной формы (ДН-01, ДН-02): справочные значения
вынесены в отдельные таблицы, состав заказа хранится строками `order_item`,
неключевые поля зависят только от ключа.

Рисунок в ГОСТ-оформлении: [`er_diagram.svg`](er_diagram.svg).

```mermaid
erDiagram
    role ||--o{ app_user : "has"
    app_user ||--o{ shop_order : "places"
    app_user ||--o{ action_log : "performs"
    order_status ||--o{ shop_order : "has"
    pickup_point ||--o{ shop_order : "delivers"
    shop_order ||--o{ order_item : "contains"
    item ||--o{ order_item : "included"
    category ||--o{ item : "groups"
    manufacturer ||--o{ item : "makes"
    supplier ||--o{ item : "supplies"
    unit ||--o{ item : "measured"
    system_info ||--o{ disk_info : "has"
    system_info ||--o{ printer_info : "has"

    role {
        int id_role PK
        nvarchar name UK
    }
    app_user {
        int id_user PK
        int id_role FK
        nvarchar login UK
        nvarchar full_name
        nvarchar phone_norm
        nvarchar email_norm
        date birth_date
        int failed_attempts
        datetime2 locked_until
    }
    item {
        int id_item PK
        nvarchar article UK
        int id_category FK
        int id_manufacturer FK
        int id_supplier FK
        int id_unit FK
        decimal price
        int stock_qty
        decimal discount_percent
        int row_version
    }
    shop_order {
        int id_order PK
        nvarchar order_number UK
        int id_order_status FK
        int id_pickup_point FK
        int id_customer FK
        date order_date
        date delivery_date
        nvarchar pickup_code
        decimal total_amount
        int row_version
    }
    order_item {
        int id_order_item PK
        int id_order FK
        int id_item FK
        int quantity
        decimal unit_price
        decimal discount_percent
    }
    action_log {
        bigint id_log PK
        int id_user FK
        nvarchar action_type
        nvarchar entity
        nvarchar entity_id
        datetime2 created_at
    }
    system_info {
        int id_system_info PK
        nvarchar computer_name
        nvarchar cpu_model
        int cpu_cores
    }
    disk_info {
        int id_disk_info PK
        int id_system_info FK
        nvarchar disk_name
        decimal free_gb
    }
    printer_info {
        int id_printer_info PK
        int id_system_info FK
        nvarchar name
        bit is_default
    }
```

Служебные таблицы `device_event` и `import_run` на рисунке не показаны:
они не имеют внешних ключей и описаны в [ПД-06](pd-06_data_dictionary.md).

## Нормализация

- **1НФ.** Все поля атомарны; состав заказа — отдельные строки `order_item`.
- **2НФ.** В таблицах связей (`order_item`) ключ составной, неключевые поля
  (`quantity`, `unit_price`, `discount_percent`) зависят от всего ключа.
- **3НФ.** Названия категорий, производителей, поставщиков, единиц, статусов
  и пунктов выдачи не дублируются в `item` и `shop_order`, а вынесены
  в справочники; транзитивных зависимостей нет.

## Целостность

- Все связи обеспечены внешними ключами; `order_item.id_order` удаляется
  каскадно вместе с заказом, остальные связи — `NO ACTION`.
- Ограничения `CHECK` защищают цены, остатки, скидки (0…100), количество
  (> 0), даты доставки, диапазоны тональности и громкости.
- Уникальные ограничения: логин, артикул, номер заказа, название справочника,
  пара «заказ + позиция».
- Индексы построены по полям поиска, фильтрации и сортировки каталога
  (`name`, `id_supplier`, `stock_qty`, `discount_percent`), по нормализованным
  телефону и email, по датам и статусам заказов, по журналу.
