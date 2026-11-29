/*
    SRO_SHARED_LOG / V002__log_hardening.sql

    Implements FINAL_SRO_SHARED_LOG_SCHEMA_DESIGN.md §3-§5:

      - Event-type and severity check constraints.
      - LoginAudit event-type index.
      - dbo.ProtocolRedaction with deny-by-default seeds; WriteProtocolEvent
        forces @payload_prefix to NULL unless the opcode is explicitly
        allow-listed.
      - Validation in WriteLoginAudit / WriteProtocolEvent / WriteError.
      - dbo.GetSchemaVersion for the startup check.
      - dbo.PurgeLogs, batched and dry-run capable.

    Nothing is deleted by this script. A pre-existing database with rows
    outside the new checks must be reviewed before this migration is applied;
    the target database is empty.
*/

USE [SRO_SHARED_LOG];
GO

SET NOCOUNT ON;
SET XACT_ABORT ON;
SET QUOTED_IDENTIFIER ON;
SET ANSI_NULLS ON;
GO

IF NOT EXISTS (
    SELECT 1 FROM sys.check_constraints
    WHERE name = N'CK_LoginAudit_event_type'
      AND parent_object_id = OBJECT_ID(N'dbo.LoginAudit')
)
    ALTER TABLE dbo.LoginAudit WITH CHECK
        ADD CONSTRAINT CK_LoginAudit_event_type
        CHECK (event_type IN ('LOGIN_SUCCESS', 'LOGIN_FAILURE', 'LOGOUT', 'SESSION_EXPIRED'));
GO

IF NOT EXISTS (
    SELECT 1 FROM sys.indexes
    WHERE name = N'IX_LoginAudit_event_type'
      AND object_id = OBJECT_ID(N'dbo.LoginAudit')
)
    CREATE INDEX IX_LoginAudit_event_type
        ON dbo.LoginAudit(event_type, occurred_at DESC);
GO

IF NOT EXISTS (
    SELECT 1 FROM sys.check_constraints
    WHERE name = N'CK_ErrorLog_severity'
      AND parent_object_id = OBJECT_ID(N'dbo.ErrorLog')
)
    ALTER TABLE dbo.ErrorLog WITH CHECK
        ADD CONSTRAINT CK_ErrorLog_severity
        CHECK (severity IN ('INFO', 'WARN', 'ERROR', 'FATAL'));
GO

IF OBJECT_ID(N'dbo.ProtocolRedaction', N'U') IS NULL
BEGIN
    CREATE TABLE dbo.ProtocolRedaction (
        opcode INT NOT NULL
            CONSTRAINT PK_ProtocolRedaction PRIMARY KEY,
        log_prefix BIT NOT NULL
            CONSTRAINT DF_ProtocolRedaction_log_prefix DEFAULT (0),
        note NVARCHAR(200) NULL
    );
END
GO

IF NOT EXISTS (SELECT 1 FROM dbo.ProtocolRedaction WHERE opcode = 0x6102)
    INSERT INTO dbo.ProtocolRedaction (opcode, log_prefix, note)
    VALUES (0x6102, 0, N'Login request: may carry credentials');
GO

IF NOT EXISTS (SELECT 1 FROM dbo.ProtocolRedaction WHERE opcode = 0xA102)
    INSERT INTO dbo.ProtocolRedaction (opcode, log_prefix, note)
    VALUES (0xA102, 0, N'Login response: carries session id');
GO

IF NOT EXISTS (SELECT 1 FROM dbo.ProtocolRedaction WHERE opcode = 0x6103)
    INSERT INTO dbo.ProtocolRedaction (opcode, log_prefix, note)
    VALUES (0x6103, 0, N'Session validation: carries session id');
GO

IF NOT EXISTS (SELECT 1 FROM dbo.ProtocolRedaction WHERE opcode = 0x6101)
    INSERT INTO dbo.ProtocolRedaction (opcode, log_prefix, note)
    VALUES (0x6101, 0, N'Shard request: no payload needed');
GO

IF NOT EXISTS (SELECT 1 FROM dbo.ProtocolRedaction WHERE opcode = 0x7007)
    INSERT INTO dbo.ProtocolRedaction (opcode, log_prefix, note)
    VALUES (0x7007, 0, N'Character list refresh: no payload needed');
GO

IF NOT EXISTS (SELECT 1 FROM dbo.ProtocolRedaction WHERE opcode = 0x7001)
    INSERT INTO dbo.ProtocolRedaction (opcode, log_prefix, note)
    VALUES (0x7001, 0, N'Character select: no payload needed');
GO

IF NOT EXISTS (SELECT 1 FROM dbo.ProtocolRedaction WHERE opcode = 0x7021)
    INSERT INTO dbo.ProtocolRedaction (opcode, log_prefix, note)
    VALUES (0x7021, 0, N'Movement: payload not needed for audit');
GO

CREATE OR ALTER PROCEDURE dbo.WriteLoginAudit
    @event_type VARCHAR(24),
    @username VARCHAR(25) = NULL,
    @account_id INT = NULL,
    @session_id INT = NULL,
    @remote_ip VARCHAR(45) = NULL,
    @result_code INT = NULL,
    @detail NVARCHAR(1000) = NULL
AS
BEGIN
    SET NOCOUNT ON;

    IF @event_type IS NULL
       OR @event_type NOT IN ('LOGIN_SUCCESS', 'LOGIN_FAILURE', 'LOGOUT', 'SESSION_EXPIRED')
        THROW 50010, N'event_type is outside the allow-list.', 1;

    INSERT INTO dbo.LoginAudit
        (event_type, username, account_id, session_id, remote_ip, result_code, detail)
    VALUES
        (@event_type, @username, @account_id, @session_id, @remote_ip, @result_code, @detail);

    SELECT CAST(SCOPE_IDENTITY() AS BIGINT) AS event_id;
END
GO

CREATE OR ALTER PROCEDURE dbo.WriteProtocolEvent
    @direction VARCHAR(8),
    @service VARCHAR(16),
    @opcode INT,
    @payload_length INT,
    @payload_prefix VARBINARY(64) = NULL,
    @session_id INT = NULL,
    @account_id INT = NULL,
    @detail NVARCHAR(400) = NULL
AS
BEGIN
    SET NOCOUNT ON;

    IF @direction IS NULL OR @direction NOT IN ('RX', 'TX')
        THROW 50020, N'direction must be RX or TX.', 1;

    IF @payload_length IS NULL OR @payload_length < 0
        THROW 50021, N'payload_length cannot be negative.', 1;

    IF NOT EXISTS (
        SELECT 1 FROM dbo.ProtocolRedaction
        WHERE opcode = @opcode AND log_prefix = 1
    )
        SET @payload_prefix = NULL;

    INSERT INTO dbo.ProtocolEvent
        (direction, service, opcode, payload_length, payload_prefix,
         session_id, account_id, detail)
    VALUES
        (@direction, @service, @opcode, @payload_length, @payload_prefix,
         @session_id, @account_id, @detail);

    SELECT CAST(SCOPE_IDENTITY() AS BIGINT) AS event_id;
END
GO

CREATE OR ALTER PROCEDURE dbo.WriteError
    @severity VARCHAR(16),
    @source VARCHAR(64),
    @message NVARCHAR(2000),
    @context NVARCHAR(1000) = NULL
AS
BEGIN
    SET NOCOUNT ON;

    IF @severity IS NULL OR @severity NOT IN ('INFO', 'WARN', 'ERROR', 'FATAL')
        THROW 50030, N'severity is outside the allow-list.', 1;

    INSERT INTO dbo.ErrorLog (severity, source, message, context)
    VALUES (@severity, @source, @message, @context);

    SELECT CAST(SCOPE_IDENTITY() AS BIGINT) AS error_id;
END
GO

CREATE OR ALTER PROCEDURE dbo.GetSchemaVersion
AS
BEGIN
    SET NOCOUNT ON;

    SELECT script_name, applied_at
    FROM dbo.SchemaVersion
    ORDER BY script_name;
END
GO

CREATE OR ALTER PROCEDURE dbo.PurgeLogs
    @retention_days INT = 90,
    @batch_size INT = 5000,
    @dry_run BIT = 0
AS
BEGIN
    SET NOCOUNT ON;
    SET XACT_ABORT ON;

    IF @retention_days IS NULL OR @retention_days < 1 OR @retention_days > 3650
        THROW 50040, N'retention_days must be between 1 and 3650.', 1;

    IF @batch_size IS NULL OR @batch_size < 1 OR @batch_size > 50000
        THROW 50041, N'batch_size must be between 1 and 50000.', 1;

    DECLARE @cutoff DATETIME2(3) = DATEADD(DAY, -@retention_days, SYSUTCDATETIME());

    DECLARE @results TABLE (
        sort_order TINYINT NOT NULL,
        table_name VARCHAR(32) NOT NULL,
        deleted_rows INT NOT NULL
    );

    DECLARE @deleted INT;

    IF @dry_run = 1
    BEGIN
        INSERT INTO @results
        SELECT 1, 'ProtocolEvent', COUNT_BIG(*) FROM dbo.ProtocolEvent WHERE occurred_at < @cutoff;
        INSERT INTO @results
        SELECT 2, 'LoginAudit', COUNT_BIG(*) FROM dbo.LoginAudit WHERE occurred_at < @cutoff;
        INSERT INTO @results
        SELECT 3, 'ErrorLog', COUNT_BIG(*) FROM dbo.ErrorLog WHERE occurred_at < @cutoff;
        INSERT INTO @results
        SELECT 4, 'OperationalLog', COUNT_BIG(*) FROM dbo.OperationalLog WHERE occurred_at < @cutoff;
    END
    ELSE
    BEGIN
        SET @deleted = 0;
        WHILE 1 = 1
        BEGIN
            DELETE TOP (@batch_size) FROM dbo.ProtocolEvent WHERE occurred_at < @cutoff;
            IF @@ROWCOUNT = 0 BREAK;
            SET @deleted = @deleted + @@ROWCOUNT;
        END
        INSERT INTO @results VALUES (1, 'ProtocolEvent', @deleted);

        SET @deleted = 0;
        WHILE 1 = 1
        BEGIN
            DELETE TOP (@batch_size) FROM dbo.LoginAudit WHERE occurred_at < @cutoff;
            IF @@ROWCOUNT = 0 BREAK;
            SET @deleted = @deleted + @@ROWCOUNT;
        END
        INSERT INTO @results VALUES (2, 'LoginAudit', @deleted);

        SET @deleted = 0;
        WHILE 1 = 1
        BEGIN
            DELETE TOP (@batch_size) FROM dbo.ErrorLog WHERE occurred_at < @cutoff;
            IF @@ROWCOUNT = 0 BREAK;
            SET @deleted = @deleted + @@ROWCOUNT;
        END
        INSERT INTO @results VALUES (3, 'ErrorLog', @deleted);

        SET @deleted = 0;
        WHILE 1 = 1
        BEGIN
            DELETE TOP (@batch_size) FROM dbo.OperationalLog WHERE occurred_at < @cutoff;
            IF @@ROWCOUNT = 0 BREAK;
            SET @deleted = @deleted + @@ROWCOUNT;
        END
        INSERT INTO @results VALUES (4, 'OperationalLog', @deleted);
    END

    SELECT table_name, deleted_rows
    FROM @results
    ORDER BY sort_order;
END
GO

IF NOT EXISTS (
    SELECT 1 FROM dbo.SchemaVersion
    WHERE script_name = N'V002__log_hardening.sql'
)
    INSERT INTO dbo.SchemaVersion (script_name, notes)
    VALUES (N'V002__log_hardening.sql', N'Event/severity checks, ProtocolRedaction deny-list, redaction-aware WriteProtocolEvent, GetSchemaVersion, PurgeLogs');
GO

PRINT N'SRO_SHARED_LOG V002 applied.';
GO
