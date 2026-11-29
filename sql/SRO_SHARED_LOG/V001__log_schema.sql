/*
    SRO_SHARED_LOG / V001__log_schema.sql

    Phase 2 design artifact. DO NOT EXECUTE until reviewed.

    Purpose:
      - LoginAudit: login/logout attempts and outcomes
      - ProtocolEvent: opcode-level RX/TX events (no credential payloads)
      - ErrorLog: server-side errors
      - OperationalLog: startup/shutdown and operational events

    No foreign keys cross into SRO_ACCOUNT or SRO_SHARED; account_id and
    session_id are logical references so the log database can be archived or
    restored independently.

    The server must treat log-write failures as non-fatal: report to stdout and
    continue. This is a Phase 3 integration rule, not enforced by SQL.
*/

USE [SRO_SHARED_LOG];
GO

SET NOCOUNT ON;
SET XACT_ABORT ON;
GO

IF OBJECT_ID(N'dbo.SchemaVersion', N'U') IS NULL
BEGIN
    CREATE TABLE dbo.SchemaVersion (
        script_name VARCHAR(128) NOT NULL
            CONSTRAINT PK_SchemaVersion PRIMARY KEY,
        applied_at DATETIME2(3) NOT NULL
            CONSTRAINT DF_SchemaVersion_applied DEFAULT (SYSUTCDATETIME()),
        notes NVARCHAR(400) NULL
    );
END
GO

IF OBJECT_ID(N'dbo.LoginAudit', N'U') IS NULL
BEGIN
    CREATE TABLE dbo.LoginAudit (
        event_id BIGINT IDENTITY(1,1) NOT NULL
            CONSTRAINT PK_LoginAudit PRIMARY KEY,
        occurred_at DATETIME2(3) NOT NULL
            CONSTRAINT DF_LoginAudit_occurred DEFAULT (SYSUTCDATETIME()),
        event_type VARCHAR(24) NOT NULL,
        username VARCHAR(25) NULL,
        account_id INT NULL,
        session_id INT NULL,
        remote_ip VARCHAR(45) NULL,
        result_code INT NULL,
        detail NVARCHAR(1000) NULL
    );
END
GO

IF NOT EXISTS (
    SELECT 1 FROM sys.indexes
    WHERE name = N'IX_LoginAudit_occurred' AND object_id = OBJECT_ID(N'dbo.LoginAudit')
)
    CREATE INDEX IX_LoginAudit_occurred ON dbo.LoginAudit(occurred_at DESC);
GO

IF NOT EXISTS (
    SELECT 1 FROM sys.indexes
    WHERE name = N'IX_LoginAudit_username' AND object_id = OBJECT_ID(N'dbo.LoginAudit')
)
    CREATE INDEX IX_LoginAudit_username ON dbo.LoginAudit(username);
GO

IF OBJECT_ID(N'dbo.ProtocolEvent', N'U') IS NULL
BEGIN
    CREATE TABLE dbo.ProtocolEvent (
        event_id BIGINT IDENTITY(1,1) NOT NULL
            CONSTRAINT PK_ProtocolEvent PRIMARY KEY,
        occurred_at DATETIME2(3) NOT NULL
            CONSTRAINT DF_ProtocolEvent_occurred DEFAULT (SYSUTCDATETIME()),
        direction VARCHAR(8) NOT NULL,
        service VARCHAR(16) NOT NULL,
        opcode INT NOT NULL,
        payload_length INT NOT NULL,
        payload_prefix VARBINARY(64) NULL,
        session_id INT NULL,
        account_id INT NULL,
        detail NVARCHAR(400) NULL,
        CONSTRAINT CK_ProtocolEvent_direction CHECK (direction IN ('RX', 'TX')),
        CONSTRAINT CK_ProtocolEvent_length CHECK (payload_length >= 0)
    );
END
GO

IF NOT EXISTS (
    SELECT 1 FROM sys.indexes
    WHERE name = N'IX_ProtocolEvent_occurred' AND object_id = OBJECT_ID(N'dbo.ProtocolEvent')
)
    CREATE INDEX IX_ProtocolEvent_occurred ON dbo.ProtocolEvent(occurred_at DESC);
GO

IF NOT EXISTS (
    SELECT 1 FROM sys.indexes
    WHERE name = N'IX_ProtocolEvent_opcode' AND object_id = OBJECT_ID(N'dbo.ProtocolEvent')
)
    CREATE INDEX IX_ProtocolEvent_opcode ON dbo.ProtocolEvent(opcode, occurred_at DESC);
GO

IF NOT EXISTS (
    SELECT 1 FROM sys.indexes
    WHERE name = N'IX_ProtocolEvent_session' AND object_id = OBJECT_ID(N'dbo.ProtocolEvent')
)
    CREATE INDEX IX_ProtocolEvent_session ON dbo.ProtocolEvent(session_id);
GO

IF OBJECT_ID(N'dbo.ErrorLog', N'U') IS NULL
BEGIN
    CREATE TABLE dbo.ErrorLog (
        error_id BIGINT IDENTITY(1,1) NOT NULL
            CONSTRAINT PK_ErrorLog PRIMARY KEY,
        occurred_at DATETIME2(3) NOT NULL
            CONSTRAINT DF_ErrorLog_occurred DEFAULT (SYSUTCDATETIME()),
        severity VARCHAR(16) NOT NULL,
        source VARCHAR(64) NOT NULL,
        message NVARCHAR(2000) NOT NULL,
        context NVARCHAR(1000) NULL
    );
END
GO

IF NOT EXISTS (
    SELECT 1 FROM sys.indexes
    WHERE name = N'IX_ErrorLog_occurred' AND object_id = OBJECT_ID(N'dbo.ErrorLog')
)
    CREATE INDEX IX_ErrorLog_occurred ON dbo.ErrorLog(occurred_at DESC);
GO

IF OBJECT_ID(N'dbo.OperationalLog', N'U') IS NULL
BEGIN
    CREATE TABLE dbo.OperationalLog (
        event_id BIGINT IDENTITY(1,1) NOT NULL
            CONSTRAINT PK_OperationalLog PRIMARY KEY,
        occurred_at DATETIME2(3) NOT NULL
            CONSTRAINT DF_OperationalLog_occurred DEFAULT (SYSUTCDATETIME()),
        category VARCHAR(32) NOT NULL,
        detail NVARCHAR(1000) NULL
    );
END
GO

IF NOT EXISTS (
    SELECT 1 FROM sys.indexes
    WHERE name = N'IX_OperationalLog_occurred' AND object_id = OBJECT_ID(N'dbo.OperationalLog')
)
    CREATE INDEX IX_OperationalLog_occurred ON dbo.OperationalLog(occurred_at DESC);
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

    INSERT INTO dbo.ProtocolEvent
        (direction, service, opcode, payload_length, payload_prefix, session_id, account_id, detail)
    VALUES
        (@direction, @service, @opcode, @payload_length, @payload_prefix, @session_id, @account_id, @detail);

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

    INSERT INTO dbo.ErrorLog (severity, source, message, context)
    VALUES (@severity, @source, @message, @context);

    SELECT CAST(SCOPE_IDENTITY() AS BIGINT) AS error_id;
END
GO

CREATE OR ALTER PROCEDURE dbo.WriteOperation
    @category VARCHAR(32),
    @detail NVARCHAR(1000) = NULL
AS
BEGIN
    SET NOCOUNT ON;

    INSERT INTO dbo.OperationalLog (category, detail)
    VALUES (@category, @detail);

    SELECT CAST(SCOPE_IDENTITY() AS BIGINT) AS event_id;
END
GO

IF NOT EXISTS (
    SELECT 1 FROM dbo.SchemaVersion
    WHERE script_name = N'V001__log_schema.sql'
)
    INSERT INTO dbo.SchemaVersion (script_name, notes)
    VALUES (N'V001__log_schema.sql',
            N'LoginAudit, ProtocolEvent, ErrorLog, OperationalLog and write procedures');
GO

PRINT N'SRO_SHARED_LOG V001 applied.';
GO
