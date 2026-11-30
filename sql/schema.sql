-- Назначение: структура БД ИС «Магазин музыкальных инструментов» и справочники.
-- Автор: студент, 30.11.2026.
-- Скрипт выполняется приложением при первичной настройке базы.

CREATE TABLE role
(
    id_role INT IDENTITY (1, 1) NOT NULL,
    name NVARCHAR(40) NOT NULL,
    CONSTRAINT pk_role PRIMARY KEY (id_role),
    CONSTRAINT uq_role_name UNIQUE (name),
    CONSTRAINT ck_role_name CHECK (name IN (N'guest', N'client', N'manager', N'admin'))
);
GO

CREATE TABLE app_user
(
    id_user INT IDENTITY (1, 1) NOT NULL,
    id_role INT NOT NULL,
    full_name NVARCHAR(150) NOT NULL,
    login NVARCHAR(50) NOT NULL,
    password_salt NVARCHAR(64) NOT NULL,
    password_hash NVARCHAR(128) NOT NULL,
    phone NVARCHAR(30) NULL,
    phone_norm NVARCHAR(20) NULL,
    email NVARCHAR(120) NULL,
    email_norm NVARCHAR(120) NULL,
    gender NVARCHAR(10) NULL,
    birth_date DATE NULL,
    failed_attempts INT NOT NULL CONSTRAINT df_app_user_attempts DEFAULT (0),
    locked_until DATETIME2 NULL,
    created_at DATETIME2 NOT NULL CONSTRAINT df_app_user_created DEFAULT (SYSDATETIME()),
    CONSTRAINT pk_app_user PRIMARY KEY (id_user),
    CONSTRAINT uq_app_user_login UNIQUE (login),
    CONSTRAINT fk_app_user_role FOREIGN KEY (id_role) REFERENCES role (id_role),
    CONSTRAINT ck_app_user_attempts CHECK (failed_attempts >= 0),
    CONSTRAINT ck_app_user_gender CHECK (gender IS NULL OR gender IN (N'м', N'ж'))
);
GO

CREATE INDEX ix_app_user_phone ON app_user (phone_norm);
GO
CREATE INDEX ix_app_user_email ON app_user (email_norm);
GO

CREATE TABLE category
(
    id_category INT IDENTITY (1, 1) NOT NULL,
    name NVARCHAR(80) NOT NULL,
    CONSTRAINT pk_category PRIMARY KEY (id_category),
    CONSTRAINT uq_category_name UNIQUE (name)
);
GO

CREATE TABLE manufacturer
(
    id_manufacturer INT IDENTITY (1, 1) NOT NULL,
    name NVARCHAR(80) NOT NULL,
    CONSTRAINT pk_manufacturer PRIMARY KEY (id_manufacturer),
    CONSTRAINT uq_manufacturer_name UNIQUE (name)
);
GO

CREATE TABLE supplier
(
    id_supplier INT IDENTITY (1, 1) NOT NULL,
    name NVARCHAR(120) NOT NULL,
    CONSTRAINT pk_supplier PRIMARY KEY (id_supplier),
    CONSTRAINT uq_supplier_name UNIQUE (name)
);
GO

CREATE TABLE unit
(
    id_unit INT IDENTITY (1, 1) NOT NULL,
    name NVARCHAR(30) NOT NULL,
    CONSTRAINT pk_unit PRIMARY KEY (id_unit),
    CONSTRAINT uq_unit_name UNIQUE (name)
);
GO

CREATE TABLE order_status
(
    id_order_status INT IDENTITY (1, 1) NOT NULL,
    name NVARCHAR(40) NOT NULL,
    is_final BIT NOT NULL CONSTRAINT df_order_status_final DEFAULT (0),
    CONSTRAINT pk_order_status PRIMARY KEY (id_order_status),
    CONSTRAINT uq_order_status_name UNIQUE (name)
);
GO

CREATE TABLE pickup_point
(
    id_pickup_point INT IDENTITY (1, 1) NOT NULL,
    address NVARCHAR(200) NOT NULL,
    work_hours NVARCHAR(60) NOT NULL,
    phone NVARCHAR(30) NOT NULL,
    CONSTRAINT pk_pickup_point PRIMARY KEY (id_pickup_point)
);
GO

CREATE TABLE item
(
    id_item INT IDENTITY (1, 1) NOT NULL,
    article NVARCHAR(20) NOT NULL,
    id_category INT NOT NULL,
    name NVARCHAR(150) NOT NULL,
    description NVARCHAR(500) NULL,
    id_manufacturer INT NOT NULL,
    id_supplier INT NOT NULL,
    price DECIMAL(12, 2) NOT NULL,
    id_unit INT NOT NULL,
    stock_qty INT NOT NULL,
    discount_percent DECIMAL(5, 2) NOT NULL,
    image_path NVARCHAR(255) NULL,
    CONSTRAINT pk_item PRIMARY KEY (id_item),
    CONSTRAINT uq_item_article UNIQUE (article),
    CONSTRAINT fk_item_category FOREIGN KEY (id_category) REFERENCES category (id_category),
    CONSTRAINT fk_item_manufacturer FOREIGN KEY (id_manufacturer) REFERENCES manufacturer (id_manufacturer),
    CONSTRAINT fk_item_supplier FOREIGN KEY (id_supplier) REFERENCES supplier (id_supplier),
    CONSTRAINT fk_item_unit FOREIGN KEY (id_unit) REFERENCES unit (id_unit),
    CONSTRAINT ck_item_price CHECK (price >= 0),
    CONSTRAINT ck_item_stock CHECK (stock_qty >= 0),
    CONSTRAINT ck_item_discount CHECK (discount_percent BETWEEN 0 AND 100)
);
GO

CREATE INDEX ix_item_name ON item (name);
GO
CREATE INDEX ix_item_supplier ON item (id_supplier);
GO
CREATE INDEX ix_item_stock ON item (stock_qty);
GO
CREATE INDEX ix_item_discount ON item (discount_percent);
GO
CREATE INDEX ix_item_category ON item (id_category);
GO

CREATE TABLE shop_order
(
    id_order INT IDENTITY (1, 1) NOT NULL,
    order_number NVARCHAR(30) NOT NULL,
    id_order_status INT NOT NULL,
    id_pickup_point INT NOT NULL,
    id_customer INT NOT NULL,
    order_date DATE NOT NULL,
    delivery_date DATE NULL,
    pickup_code NVARCHAR(10) NOT NULL,
    total_amount DECIMAL(14, 2) NOT NULL CONSTRAINT df_shop_order_total DEFAULT (0),
    created_at DATETIME2 NOT NULL CONSTRAINT df_shop_order_created DEFAULT (SYSDATETIME()),
    CONSTRAINT pk_shop_order PRIMARY KEY (id_order),
    CONSTRAINT uq_shop_order_number UNIQUE (order_number),
    CONSTRAINT fk_shop_order_status FOREIGN KEY (id_order_status) REFERENCES order_status (id_order_status),
    CONSTRAINT fk_shop_order_pickup_point FOREIGN KEY (id_pickup_point) REFERENCES pickup_point (id_pickup_point),
    CONSTRAINT fk_shop_order_customer FOREIGN KEY (id_customer) REFERENCES app_user (id_user),
    CONSTRAINT ck_shop_order_dates CHECK (delivery_date IS NULL OR delivery_date >= order_date),
    CONSTRAINT ck_shop_order_total CHECK (total_amount >= 0)
);
GO

CREATE INDEX ix_shop_order_customer ON shop_order (id_customer);
GO
CREATE INDEX ix_shop_order_date ON shop_order (order_date);
GO
CREATE INDEX ix_shop_order_status ON shop_order (id_order_status);
GO

CREATE TABLE order_item
(
    id_order_item INT IDENTITY (1, 1) NOT NULL,
    id_order INT NOT NULL,
    id_item INT NOT NULL,
    quantity INT NOT NULL,
    unit_price DECIMAL(12, 2) NOT NULL,
    discount_percent DECIMAL(5, 2) NOT NULL,
    CONSTRAINT pk_order_item PRIMARY KEY (id_order_item),
    CONSTRAINT uq_order_item_order_item UNIQUE (id_order, id_item),
    CONSTRAINT fk_order_item_order FOREIGN KEY (id_order) REFERENCES shop_order (id_order) ON DELETE CASCADE,
    CONSTRAINT fk_order_item_item FOREIGN KEY (id_item) REFERENCES item (id_item),
    CONSTRAINT ck_order_item_quantity CHECK (quantity > 0),
    CONSTRAINT ck_order_item_price CHECK (unit_price >= 0),
    CONSTRAINT ck_order_item_discount CHECK (discount_percent BETWEEN 0 AND 100)
);
GO

CREATE INDEX ix_order_item_item ON order_item (id_item);
GO

CREATE TABLE action_log
(
    id_log BIGINT IDENTITY (1, 1) NOT NULL,
    id_user INT NOT NULL,
    action_type NVARCHAR(40) NOT NULL,
    entity NVARCHAR(40) NOT NULL,
    entity_id NVARCHAR(40) NULL,
    details NVARCHAR(500) NULL,
    created_at DATETIME2 NOT NULL CONSTRAINT df_action_log_created DEFAULT (SYSDATETIME()),
    CONSTRAINT pk_action_log PRIMARY KEY (id_log),
    CONSTRAINT fk_action_log_user FOREIGN KEY (id_user) REFERENCES app_user (id_user)
);
GO

CREATE INDEX ix_action_log_created ON action_log (created_at);
GO
CREATE INDEX ix_action_log_user ON action_log (id_user);
GO
CREATE INDEX ix_action_log_type ON action_log (action_type);
GO

INSERT INTO role (name) VALUES (N'guest'), (N'client'), (N'manager'), (N'admin');
GO

INSERT INTO category (name)
VALUES (N'Гитары'), (N'Клавишные'), (N'Ударные'), (N'Духовые'), (N'Струнно-смычковые'), (N'Аксессуары');
GO

INSERT INTO manufacturer (name)
VALUES (N'Yamaha'), (N'Casio'), (N'Fender'), (N'Ibanez'), (N'Roland'), (N'Pearl'), (N'Jupiter'), (N'Shure'),
       (N'Stentor'), (N'D''Addario'), (N'RockBag'), (N'Korg'), (N'Hercules'), (N'Meinl');
GO

INSERT INTO supplier (name)
VALUES (N'ООО «Музыкальный мир»'), (N'ООО «Гармония-Опт»'), (N'ИП Смирнов А. В.'), (N'ООО «Соната»');
GO

INSERT INTO unit (name) VALUES (N'шт.'), (N'компл.'), (N'набор');
GO

INSERT INTO order_status (name, is_final)
VALUES (N'Новый', 0), (N'В обработке', 0), (N'Готов к выдаче', 0), (N'Завершён', 1), (N'Отменён', 1);
GO

INSERT INTO pickup_point (address, work_hours, phone)
VALUES (N'г. Москва, ул. Ленина, д. 10', N'10:00–20:00', N'+7 (495) 123-45-67'),
       (N'г. Москва, пр-т Мира, д. 25', N'09:00–21:00', N'+7 (495) 765-43-21'),
       (N'г. Химки, ул. Победы, д. 4', N'10:00–19:00', N'+7 (495) 000-11-22');
GO

INSERT INTO item (article, id_category, name, description, id_manufacturer, id_supplier, price, id_unit, stock_qty,
                  discount_percent, image_path)
VALUES
    (N'G-001', 1, N'Гитара акустическая Yamaha F310', N'Шестиструнная акустическая гитара, корпус из ели и меранти',
     1, 1, 18990.00, 1, 12, 0.00, NULL),
    (N'G-002', 1, N'Гитара классическая Yamaha C40', N'Классическая гитара для начинающих, нейлоновые струны', 1, 1,
     16990.00, 1, 5, 10.00, NULL),
    (N'G-003', 1, N'Электрогитара Fender Player Stratocaster', N'Электрогитара, корпус из ольхи, 3 звукоснимателя', 3,
     2, 89990.00, 1, 3, 0.00, NULL),
    (N'G-004', 1, N'Бас-гитара Ibanez GSR200', N'Четырёхструнная бас-гитара с активным звукоснимателем', 4, 2, 32990.00,
     1, 0, 0.00, NULL),
    (N'K-001', 2, N'Синтезатор Casio CT-S300', N'Компактный синтезатор, 61 клавиша, 61 тембр', 2, 3, 14990.00, 1, 8,
     30.00, NULL),
    (N'K-002', 2, N'Цифровое пианино Yamaha P-45', N'Цифровое пианино, 88 клавиш, молоточковая механика', 1, 1, 45990.00,
     1, 4, 0.00, NULL),
    (N'K-003', 2, N'Синтезатор Roland E-X30', N'Синтезатор с автоаккомпанементом, 61 клавиша', 5, 3, 22990.00, 1, 0,
     5.00, NULL),
    (N'U-001', 3, N'Ударная установка Pearl Roadshow', N'Комплект ударной установки, 5 барабанов и стойки', 6, 1, 52990.00,
     2, 2, 0.00, NULL),
    (N'U-002', 3, N'Кахон Meinl HCAJ1NT', N'Кахон из каучукового дерева, 29 дюймов', 14, 4, 8990.00, 1, 7, 15.00, NULL),
    (N'U-003', 3, N'Малый барабан Pearl Export', N'Малый барабан 14x5,5 дюйма, стальные обручи', 6, 1, 12490.00, 1, 6,
     0.00, NULL),
    (N'D-001', 4, N'Труба Jupiter JTR700', N'Труба си-бемоль, латунный корпус', 7, 2, 56990.00, 1, 2, 0.00, NULL),
    (N'D-002', 4, N'Саксофон альт Yamaha YAS-280', N'Саксофон альт для учащихся, латунь', 1, 2, 109990.00, 1, 1, 0.00,
     NULL),
    (N'D-003', 4, N'Флейта Yamaha YFL-212', N'Поперечная флейта, серебрение головки', 1, 1, 42990.00, 1, 3, 20.00, NULL),
    (N'S-001', 5, N'Скрипка Stentor Student II 4/4', N'Скрипка 4/4 с футляром и смычком', 9, 4, 21990.00, 1, 4, 0.00,
     NULL),
    (N'S-002', 5, N'Виолончель Stentor Student I 4/4', N'Виолончель 4/4 с футляром', 9, 4, 64990.00, 1, 1, 0.00, NULL),
    (N'A-001', 6, N'Струны для гитары D''Addario EJ16', N'Комплект нейлоновых струн, натяжение Light', 10, 3, 1290.00,
     3, 40, 0.00, NULL),
    (N'A-002', 6, N'Чехол для гитары RockBag', N'Чехол для акустической гитары, водозащитная ткань', 11, 4, 3290.00, 1,
     15, 10.00, NULL),
    (N'A-003', 6, N'Тюнер-клипса Korg AW-2G', N'Хроматический тюнер для духовых и струнных инструментов', 12, 3, 1890.00,
     1, 0, 0.00, NULL),
    (N'A-004', 6, N'Стойка для гитары Hercules GS414B', N'Складная стойка с системой фиксации грифа', 13, 1, 4490.00, 1,
     9, 35.00, NULL),
    (N'A-005', 6, N'Наушники Shure SRH240A', N'Закрытые студийные наушники', 8, 3, 7490.00, 1, 11, 25.00, NULL);
GO
