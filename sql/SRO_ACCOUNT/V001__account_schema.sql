/*
    SRO_ACCOUNT / V001__account_schema.sql

    Phase 2 design artifact. DO NOT EXECUTE until reviewed.

    Provenance:
      - Table shape is derived from src/agent/session_store2.cpp:
          * authenticate() sends username + lowercase MD5 hex to SQL and
            expects one row with (code, account id).
          * AgentSession.username is VARCHAR(25).
          * Result codes observed in code: 0 ok, 1 invalid password,
            2 unknown account, 3 blocked account.
      - The legacy _CertifyTB_User body and TB_User columns are NOT recoverable
        from repository evidence (no scripts, backups, git history, or msdb
        backup records). This schema re-implements the observed contract; it is
        not a recovered legacy schema.
      - The MD5 choice is derived from src/common/md5.cpp and
        src/agent/session_store2.cpp:129. No salt is introduced because that
        would be a new, unapproved account format.

    Account status values:
        0 = active
        1 = blocked
*/

USE [SRO_ACCOUNT];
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

IF OBJECT_ID(N'dbo.Account', N'U') IS NULL
BEGIN
    CREATE TABLE dbo.Account (
        account_id INT IDENTITY(1,1) NOT NULL
            CONSTRAINT PK_Account PRIMARY KEY,
        username VARCHAR(25) NOT NULL,
        password_hash VARCHAR(32) COLLATE Latin1_General_100_BIN2 NOT NULL,
        status TINYINT NOT NULL
            CONSTRAINT DF_Account_status DEFAULT (0),
        created_at DATETIME2(3) NOT NULL
            CONSTRAINT DF_Account_created DEFAULT (SYSUTCDATETIME()),
        updated_at DATETIME2(3) NOT NULL
            CONSTRAINT DF_Account_updated DEFAULT (SYSUTCDATETIME()),
        CONSTRAINT UQ_Account_username UNIQUE (username),
        CONSTRAINT CK_Account_username CHECK (LEN(username) BETWEEN 1 AND 25),
        CONSTRAINT CK_Account_password_hash CHECK (
            LEN(password_hash) = 32
            AND password_hash NOT LIKE '%[^0-9a-f]%'
        ),
        CONSTRAINT CK_Account_status CHECK (status IN (0, 1))
    );
END
GO

IF NOT EXISTS (
    SELECT 1 FROM sys.indexes
    WHERE name = N'IX_Account_status' AND object_id = OBJECT_ID(N'dbo.Account')
)
    CREATE INDEX IX_Account_status ON dbo.Account(status);
GO

/*
    VerifyAccount

    Contract preserved from the calling code:
        input : @username VARCHAR(25), @password_hash VARCHAR(32) lowercase MD5 hex
        output: one row (result_code INT, account_id INT)

    result_code:
        0 = accepted
        1 = invalid password (or malformed hash)
        2 = unknown account
        3 = blocked account

    The stored hash is compared with a binary collation so case differences are
    not silently accepted. The database never receives the plaintext password.
*/
CREATE OR ALTER PROCEDURE dbo.VerifyAccount
    @username VARCHAR(25),
    @password_hash VARCHAR(32)
AS
BEGIN
    SET NOCOUNT ON;

    IF @username IS NULL OR LEN(@username) = 0
    BEGIN
        SELECT CAST(2 AS INT) AS result_code, CAST(0 AS INT) AS account_id;
        RETURN;
    END

    IF @password_hash IS NULL OR LEN(@password_hash) <> 32
    BEGIN
        SELECT CAST(1 AS INT) AS result_code, CAST(0 AS INT) AS account_id;
        RETURN;
    END

    DECLARE @account_id INT, @stored_hash VARCHAR(32), @status TINYINT;

    SELECT @account_id = account_id,
           @stored_hash = password_hash,
           @status = status
    FROM dbo.Account
    WHERE username = @username;

    IF @account_id IS NULL
        SELECT CAST(2 AS INT) AS result_code, CAST(0 AS INT) AS account_id;
    ELSE IF @status <> 0
        SELECT CAST(3 AS INT) AS result_code, @account_id AS account_id;
    ELSE IF @stored_hash COLLATE Latin1_General_100_BIN2
         <> @password_hash COLLATE Latin1_General_100_BIN2
        SELECT CAST(1 AS INT) AS result_code, @account_id AS account_id;
    ELSE
        SELECT CAST(0 AS INT) AS result_code, @account_id AS account_id;
END
GO

/*
    CreateAccount

    Used only for deliberate local test-account provisioning after the schema
    and VerifyAccount procedure exist. It never derives or invents a password;
    the caller supplies the 32-character lowercase MD5 hex digest.
*/
CREATE OR ALTER PROCEDURE dbo.CreateAccount
    @username VARCHAR(25),
    @password_hash VARCHAR(32),
    @status TINYINT = 0
AS
BEGIN
    SET NOCOUNT ON;

    IF @username IS NULL OR LEN(@username) = 0
        THROW 50100, N'username is required.', 1;

    IF @password_hash IS NULL OR LEN(@password_hash) <> 32
        THROW 50101, N'password_hash must be 32 lowercase hexadecimal characters.', 1;

    IF @status IS NULL OR @status NOT IN (0, 1)
        THROW 50102, N'status must be 0 (active) or 1 (blocked).', 1;

    IF EXISTS (SELECT 1 FROM dbo.Account WHERE username = @username)
        THROW 50103, N'Account already exists.', 1;

    INSERT INTO dbo.Account (username, password_hash, status)
    VALUES (@username, @password_hash, @status);

    SELECT CAST(SCOPE_IDENTITY() AS INT) AS account_id;
END
GO

/*
    SetAccountStatus

    Administrative status change. Does not delete accounts.
*/
CREATE OR ALTER PROCEDURE dbo.SetAccountStatus
    @username VARCHAR(25),
    @status TINYINT
AS
BEGIN
    SET NOCOUNT ON;

    IF @status IS NULL OR @status NOT IN (0, 1)
        THROW 50110, N'status must be 0 (active) or 1 (blocked).', 1;

    UPDATE dbo.Account
    SET status = @status,
        updated_at = SYSUTCDATETIME()
    WHERE username = @username;

    IF @@ROWCOUNT = 0
        THROW 50111, N'Account not found.', 1;

    SELECT CAST(@status AS TINYINT) AS status;
END
GO

IF NOT EXISTS (
    SELECT 1 FROM dbo.SchemaVersion
    WHERE script_name = N'V001__account_schema.sql'
)
    INSERT INTO dbo.SchemaVersion (script_name, notes)
    VALUES (N'V001__account_schema.sql',
            N'Account table, VerifyAccount, CreateAccount, SetAccountStatus');
GO

PRINT N'SRO_ACCOUNT V001 applied.';
GO
