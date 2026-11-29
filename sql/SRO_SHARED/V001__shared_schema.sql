/*
    SRO_SHARED / V001__shared_schema.sql

    Phase 2 design artifact. DO NOT EXECUTE until reviewed.

    Contents derived from the current implementation:
      - Shard: id/name/max users, read by Gateway 0x6101 through
        SessionStore::load_shard (src/agent/session_store2.cpp:159-160).
        The seed value 323 / Palmyra / 1000 is the captured A101 value and the
        code fallback (src/gateway/gateway_server.cpp:117-123), not recovered
        legacy data.
      - AgentSession: session id, account id (account_jid), username,
        created/expiry. Replaces the table currently created by
        ensure_schema (session_store2.cpp:44-50).
      - AgentCharacter: character id, account id, name, level, hp, mp, x/y/z.
        Replaces session_store2.cpp:51-63.
      - GameDataSet / GameDataRecord: provenance-tracked staging only.
        Media.pk2 has not been decoded, so no typed item/monster/map schema and
        no game-definition rows are created here. Typed definitions require
        proven extraction in a later version.

    No table or procedure references a legacy database name.
*/

USE [SRO_SHARED];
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

IF OBJECT_ID(N'dbo.Shard', N'U') IS NULL
BEGIN
    CREATE TABLE dbo.Shard (
        shard_id INT NOT NULL
            CONSTRAINT PK_Shard PRIMARY KEY,
        name VARCHAR(64) NOT NULL,
        max_user INT NOT NULL,
        enabled BIT NOT NULL
            CONSTRAINT DF_Shard_enabled DEFAULT (1),
        updated_at DATETIME2(3) NOT NULL
            CONSTRAINT DF_Shard_updated DEFAULT (SYSUTCDATETIME()),
        CONSTRAINT CK_Shard_name CHECK (LEN(name) BETWEEN 1 AND 64),
        CONSTRAINT CK_Shard_max_user CHECK (max_user > 0)
    );
END
GO

IF OBJECT_ID(N'dbo.AgentSession', N'U') IS NULL
BEGIN
    CREATE TABLE dbo.AgentSession (
        session_id INT NOT NULL
            CONSTRAINT PK_AgentSession PRIMARY KEY,
        account_jid INT NOT NULL,
        username VARCHAR(25) NOT NULL,
        created_at DATETIME2(3) NOT NULL
            CONSTRAINT DF_AgentSession_created DEFAULT (SYSUTCDATETIME()),
        expires_at DATETIME2(3) NOT NULL,
        CONSTRAINT CK_AgentSession_expiry CHECK (expires_at > created_at)
    );
END
GO

IF NOT EXISTS (
    SELECT 1 FROM sys.indexes
    WHERE name = N'IX_AgentSession_expires' AND object_id = OBJECT_ID(N'dbo.AgentSession')
)
    CREATE INDEX IX_AgentSession_expires ON dbo.AgentSession(expires_at);
GO

IF NOT EXISTS (
    SELECT 1 FROM sys.indexes
    WHERE name = N'IX_AgentSession_account' AND object_id = OBJECT_ID(N'dbo.AgentSession')
)
    CREATE INDEX IX_AgentSession_account ON dbo.AgentSession(account_jid);
GO

IF OBJECT_ID(N'dbo.AgentCharacter', N'U') IS NULL
BEGIN
    CREATE TABLE dbo.AgentCharacter (
        character_id INT IDENTITY(1,1) NOT NULL
            CONSTRAINT PK_AgentCharacter PRIMARY KEY,
        account_jid INT NOT NULL,
        name VARCHAR(32) NOT NULL,
        level TINYINT NOT NULL
            CONSTRAINT DF_AgentCharacter_level DEFAULT (1),
        hp INT NOT NULL
            CONSTRAINT DF_AgentCharacter_hp DEFAULT (100),
        mp INT NOT NULL
            CONSTRAINT DF_AgentCharacter_mp DEFAULT (100),
        x FLOAT NOT NULL
            CONSTRAINT DF_AgentCharacter_x DEFAULT (0),
        y FLOAT NOT NULL
            CONSTRAINT DF_AgentCharacter_y DEFAULT (0),
        z FLOAT NOT NULL
            CONSTRAINT DF_AgentCharacter_z DEFAULT (0),
        created_at DATETIME2(3) NOT NULL
            CONSTRAINT DF_AgentCharacter_created DEFAULT (SYSUTCDATETIME()),
        updated_at DATETIME2(3) NOT NULL
            CONSTRAINT DF_AgentCharacter_updated DEFAULT (SYSUTCDATETIME()),
        CONSTRAINT UQ_AgentCharacter_account_name UNIQUE (account_jid, name),
        CONSTRAINT CK_AgentCharacter_name CHECK (LEN(name) BETWEEN 1 AND 32),
        CONSTRAINT CK_AgentCharacter_level CHECK (level BETWEEN 1 AND 255),
        CONSTRAINT CK_AgentCharacter_hp CHECK (hp >= 0),
        CONSTRAINT CK_AgentCharacter_mp CHECK (mp >= 0)
    );
END
GO

IF NOT EXISTS (
    SELECT 1 FROM sys.indexes
    WHERE name = N'IX_AgentCharacter_account' AND object_id = OBJECT_ID(N'dbo.AgentCharacter')
)
    CREATE INDEX IX_AgentCharacter_account ON dbo.AgentCharacter(account_jid);
GO

/*
    Media.pk2 staging only.

    schema_status:
        unresolved = raw bytes imported but no typed mapping validated
        imported   = a mapping has been applied
        validated  = mapping checked against client behavior

    No typed game-definition tables are created because Media.pk2 directory
    decoding and entry extraction have not been proven. The server has no
    consumer for these rows yet.
*/
IF OBJECT_ID(N'dbo.GameDataSet', N'U') IS NULL
BEGIN
    CREATE TABLE dbo.GameDataSet (
        data_set_id INT IDENTITY(1,1) NOT NULL
            CONSTRAINT PK_GameDataSet PRIMARY KEY,
        logical_name VARCHAR(128) NOT NULL,
        source_archive VARCHAR(260) NOT NULL,
        source_entry VARCHAR(260) NULL,
        source_hash CHAR(64) NULL,
        imported_at DATETIME2(3) NOT NULL
            CONSTRAINT DF_GameDataSet_imported DEFAULT (SYSUTCDATETIME()),
        schema_status VARCHAR(32) NOT NULL
            CONSTRAINT DF_GameDataSet_status DEFAULT ('unresolved'),
        notes NVARCHAR(1000) NULL,
        CONSTRAINT UQ_GameDataSet_name UNIQUE (logical_name),
        CONSTRAINT CK_GameDataSet_status CHECK (
            schema_status IN ('unresolved', 'imported', 'validated')
        )
    );
END
GO

IF OBJECT_ID(N'dbo.GameDataRecord', N'U') IS NULL
BEGIN
    CREATE TABLE dbo.GameDataRecord (
        data_set_id INT NOT NULL,
        record_no BIGINT NOT NULL,
        record_key VARCHAR(128) NULL,
        payload VARBINARY(MAX) NOT NULL,
        payload_encoding VARCHAR(32) NULL,
        CONSTRAINT PK_GameDataRecord PRIMARY KEY (data_set_id, record_no),
        CONSTRAINT FK_GameDataRecord_set FOREIGN KEY (data_set_id)
            REFERENCES dbo.GameDataSet(data_set_id)
    );
END
GO

IF OBJECT_ID(N'dbo.SessionIdSequence', N'SO') IS NULL
    EXEC(N'CREATE SEQUENCE dbo.SessionIdSequence AS INT START WITH 1 INCREMENT BY 1 CACHE 50;');
GO

/*
    GetShard

    Returns the shard row used to build A101. The caller binds shard_id.
*/
CREATE OR ALTER PROCEDURE dbo.GetShard
    @shard_id INT
AS
BEGIN
    SET NOCOUNT ON;

    SELECT shard_id, name, max_user
    FROM dbo.Shard
    WHERE shard_id = @shard_id AND enabled = 1;
END
GO

/*
    CreateSession

    Replaces the process-local session-id counter in
    src/gateway/gateway_server.cpp:155-156. Returns the generated id and the
    absolute expiry time; the server must use the returned id in A102 and in
    the SRO_SHARED_LOG rows.
*/
CREATE OR ALTER PROCEDURE dbo.CreateSession
    @account_jid INT,
    @username VARCHAR(25),
    @ttl_minutes INT = 10
AS
BEGIN
    SET NOCOUNT ON;

    IF @account_jid IS NULL OR @account_jid <= 0
        THROW 50210, N'account_jid must be positive.', 1;

    IF @username IS NULL OR LEN(@username) = 0
        THROW 50211, N'username is required.', 1;

    IF @ttl_minutes IS NULL OR @ttl_minutes <= 0
        THROW 50212, N'ttl_minutes must be positive.', 1;

    DECLARE @session_id INT;
    DECLARE @expires_at DATETIME2(3);

    SET @session_id = NEXT VALUE FOR dbo.SessionIdSequence;
    SET @expires_at = DATEADD(MINUTE, @ttl_minutes, SYSUTCDATETIME());

    INSERT INTO dbo.AgentSession (session_id, account_jid, username, expires_at)
    VALUES (@session_id, @account_jid, @username, @expires_at);

    SELECT @session_id AS session_id, @expires_at AS expires_at;
END
GO

/*
    ValidateSession

    Returns exactly the columns consumed by AgentSession in
    src/agent/session_store2.cpp:203-204, or no row when the session is
    unknown or expired.
*/
CREATE OR ALTER PROCEDURE dbo.ValidateSession
    @session_id INT
AS
BEGIN
    SET NOCOUNT ON;

    SELECT session_id, account_jid, username
    FROM dbo.AgentSession
    WHERE session_id = @session_id
      AND expires_at > SYSUTCDATETIME();
END
GO

CREATE OR ALTER PROCEDURE dbo.DeleteSession
    @session_id INT
AS
BEGIN
    SET NOCOUNT ON;

    DELETE FROM dbo.AgentSession WHERE session_id = @session_id;
END
GO

CREATE OR ALTER PROCEDURE dbo.LoadCharacters
    @account_jid INT
AS
BEGIN
    SET NOCOUNT ON;

    SELECT character_id, name, level, hp, mp, x, y, z
    FROM dbo.AgentCharacter
    WHERE account_jid = @account_jid
    ORDER BY character_id;
END
GO

CREATE OR ALTER PROCEDURE dbo.CreateCharacter
    @account_jid INT,
    @name VARCHAR(32)
AS
BEGIN
    SET NOCOUNT ON;

    IF @account_jid IS NULL OR @account_jid <= 0
        THROW 50220, N'account_jid must be positive.', 1;

    IF @name IS NULL OR LEN(@name) = 0
        THROW 50221, N'name is required.', 1;

    IF EXISTS (
        SELECT 1 FROM dbo.AgentCharacter
        WHERE account_jid = @account_jid AND name = @name
    )
        THROW 50222, N'A character with that name already exists for the account.', 1;

    INSERT INTO dbo.AgentCharacter (account_jid, name)
    VALUES (@account_jid, @name);

    SELECT CAST(SCOPE_IDENTITY() AS INT) AS character_id;
END
GO

CREATE OR ALTER PROCEDURE dbo.SaveCharacter
    @character_id INT,
    @account_jid INT,
    @name VARCHAR(32),
    @level TINYINT,
    @hp INT,
    @mp INT,
    @x FLOAT,
    @y FLOAT,
    @z FLOAT
AS
BEGIN
    SET NOCOUNT ON;

    UPDATE dbo.AgentCharacter
    SET name = @name,
        level = @level,
        hp = @hp,
        mp = @mp,
        x = @x,
        y = @y,
        z = @z,
        updated_at = SYSUTCDATETIME()
    WHERE character_id = @character_id
      AND account_jid = @account_jid;

    IF @@ROWCOUNT = 0
        THROW 50223, N'Character not found for the account.', 1;
END
GO

IF NOT EXISTS (
    SELECT 1 FROM dbo.SchemaVersion
    WHERE script_name = N'V001__shared_schema.sql'
)
    INSERT INTO dbo.SchemaVersion (script_name, notes)
    VALUES (N'V001__shared_schema.sql',
            N'Shard, AgentSession, AgentCharacter, Media.pk2 staging, session/character procedures');
GO

PRINT N'SRO_SHARED V001 applied.';
GO
