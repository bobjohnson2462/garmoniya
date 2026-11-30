-- Назначение: дополнительные таблицы для системного модуля и загрузки данных (СМ-01, СМ-11, ДН-05).
-- Автор: студент, 30.11.2026.
-- Скрипт выполняется приложением при каждом запуске; повторный запуск безопасен.

IF OBJECT_ID(N'dbo.system_info', N'U') IS NULL
BEGIN
    CREATE TABLE system_info
    (
        id_system_info INT IDENTITY (1, 1) NOT NULL,
        collected_at DATETIME2 NOT NULL CONSTRAINT df_system_info_at DEFAULT (SYSDATETIME()),
        computer_name NVARCHAR(100) NOT NULL,
        os_version NVARCHAR(150) NOT NULL,
        cpu_model NVARCHAR(150) NOT NULL,
        cpu_cores INT NOT NULL,
        CONSTRAINT pk_system_info PRIMARY KEY (id_system_info),
        CONSTRAINT ck_system_info_cores CHECK (cpu_cores > 0)
    );
END
GO

IF OBJECT_ID(N'dbo.disk_info', N'U') IS NULL
BEGIN
    CREATE TABLE disk_info
    (
        id_disk_info INT IDENTITY (1, 1) NOT NULL,
        id_system_info INT NOT NULL,
        disk_name NVARCHAR(16) NOT NULL,
        file_system NVARCHAR(32) NOT NULL,
        total_gb DECIMAL(12, 2) NOT NULL,
        free_gb DECIMAL(12, 2) NOT NULL,
        CONSTRAINT pk_disk_info PRIMARY KEY (id_disk_info),
        CONSTRAINT fk_disk_info_system FOREIGN KEY (id_system_info) REFERENCES system_info (id_system_info) ON DELETE CASCADE,
        CONSTRAINT ck_disk_info_free CHECK (free_gb >= 0)
    );
END
GO

IF OBJECT_ID(N'dbo.printer_info', N'U') IS NULL
BEGIN
    CREATE TABLE printer_info
    (
        id_printer_info INT IDENTITY (1, 1) NOT NULL,
        id_system_info INT NOT NULL,
        name NVARCHAR(200) NOT NULL,
        is_default BIT NOT NULL CONSTRAINT df_printer_info_default DEFAULT (0),
        CONSTRAINT pk_printer_info PRIMARY KEY (id_printer_info),
        CONSTRAINT fk_printer_info_system FOREIGN KEY (id_system_info) REFERENCES system_info (id_system_info) ON DELETE CASCADE
    );
END
GO

IF OBJECT_ID(N'dbo.device_event', N'U') IS NULL
BEGIN
    CREATE TABLE device_event
    (
        id_device_event BIGINT IDENTITY (1, 1) NOT NULL,
        event_time DATETIME2 NOT NULL,
        device_name NVARCHAR(60) NOT NULL,
        event_name NVARCHAR(80) NOT NULL,
        tone_hz INT NULL,
        duration_ms INT NULL,
        volume_percent INT NULL,
        message NVARCHAR(200) NULL,
        source NVARCHAR(40) NOT NULL CONSTRAINT df_device_event_source DEFAULT (N'эмуляция'),
        CONSTRAINT pk_device_event PRIMARY KEY (id_device_event),
        CONSTRAINT ck_device_event_volume CHECK (volume_percent IS NULL OR volume_percent BETWEEN 0 AND 100),
        CONSTRAINT ck_device_event_tone CHECK (tone_hz IS NULL OR (tone_hz BETWEEN 20 AND 20000))
    );
END
GO

CREATE INDEX ix_device_event_time ON device_event (event_time);
GO

IF OBJECT_ID(N'dbo.import_run', N'U') IS NULL
BEGIN
    CREATE TABLE import_run
    (
        id_import_run INT IDENTITY (1, 1) NOT NULL,
        file_name NVARCHAR(260) NOT NULL,
        kind NVARCHAR(20) NOT NULL,
        started_at DATETIME2 NOT NULL,
        finished_at DATETIME2 NULL,
        total_rows INT NOT NULL CONSTRAINT df_import_run_total DEFAULT (0),
        accepted INT NOT NULL CONSTRAINT df_import_run_accepted DEFAULT (0),
        fixed_rows INT NOT NULL CONSTRAINT df_import_run_fixed DEFAULT (0),
        rejected INT NOT NULL CONSTRAINT df_import_run_rejected DEFAULT (0),
        status NVARCHAR(20) NOT NULL,
        report_path NVARCHAR(260) NULL,
        CONSTRAINT pk_import_run PRIMARY KEY (id_import_run),
        CONSTRAINT ck_import_run_kind CHECK (kind IN (N'items', N'users', N'pickup', N'devices', N'orders'))
    );
END
GO

-- Оптимистическая блокировка (ДН-03): версия строки увеличивается при каждом изменении.
IF COL_LENGTH('item', 'row_version') IS NULL
    ALTER TABLE item ADD row_version INT NOT NULL CONSTRAINT df_item_version DEFAULT (1);
GO

IF COL_LENGTH('shop_order', 'row_version') IS NULL
    ALTER TABLE shop_order ADD row_version INT NOT NULL CONSTRAINT df_shop_order_version DEFAULT (1);
GO

-- Нормализованный адрес пункта выдачи для идемпотентной загрузки (ДН-05).
IF COL_LENGTH('pickup_point', 'address_norm') IS NULL
    ALTER TABLE pickup_point ADD address_norm NVARCHAR(200) NULL;
GO

IF NOT EXISTS (SELECT 1 FROM sys.indexes WHERE name = N'ix_pickup_point_norm')
    CREATE INDEX ix_pickup_point_norm ON pickup_point (address_norm);
GO

-- Номер пункта выдачи в файле заказчика: по нему заказы ссылаются на пункт (ДН-04).
IF COL_LENGTH('pickup_point', 'import_no') IS NULL
    ALTER TABLE pickup_point ADD import_no INT NULL;
GO
