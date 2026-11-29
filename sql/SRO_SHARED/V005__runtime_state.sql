/*
    SRO_SHARED / V005__runtime_state.sql

    Brings the runtime dbo surface to FINAL_SRO_SHARED_SCHEMA_DESIGN.md §5-§6:

      - Alters dbo.AgentSession and dbo.AgentCharacter to the approved shapes.
      - Replaces UQ_AgentCharacter_account_name with the filtered unique index
        UQ_AgentCharacter_account_name_active so a soft-deleted name can be
        reused. This is the one intentional, reversible destructive change
        documented in the design.
      - Adds progression, inventory, equipment, skill and lifecycle-audit
        tables (population remains blocked by D-049).
      - Replaces the session/character procedures with stored-procedure
        contracts and adds dbo.GetSchemaVersion.
      - Adds the deferred inventory/equipment/progress procedures so a later
        wire contract needs no schema migration.

    Arity/order of the C++-consumed result sets is deliberate:
      - LoadCharacters keeps the original eight columns first, then appends
        race, gender, model_id, last_login_at, row_version.
      - SaveCharacter keeps the original nine parameters and appends
        @row_version.

    Position persistence remains gated by D-050: SetCharacterPosition exists
    but is not called by the server.

    Idempotent: column adds are guarded by COL_LENGTH, constraints/indexes by
    catalog checks, procedures use CREATE OR ALTER.
*/

USE [SRO_SHARED];
GO

SET NOCOUNT ON;
SET XACT_ABORT ON;
SET QUOTED_IDENTIFIER ON;
SET ANSI_NULLS ON;
GO

/* ---------------------------------------------------------------- sessions */

IF COL_LENGTH(N'dbo.AgentSession', N'remote_ip') IS NULL
    ALTER TABLE dbo.AgentSession ADD remote_ip VARCHAR(45) NULL;
GO

IF COL_LENGTH(N'dbo.AgentSession', N'selected_character_id') IS NULL
    ALTER TABLE dbo.AgentSession ADD selected_character_id INT NULL;
GO

IF COL_LENGTH(N'dbo.AgentSession', N'state') IS NULL
    ALTER TABLE dbo.AgentSession ADD state VARCHAR(12) NOT NULL
        CONSTRAINT DF_AgentSession_state DEFAULT ('active');
GO

IF NOT EXISTS (
    SELECT 1 FROM sys.default_constraints
    WHERE name = N'DF_AgentSession_state'
      AND parent_object_id = OBJECT_ID(N'dbo.AgentSession')
)
    ALTER TABLE dbo.AgentSession
        ADD CONSTRAINT DF_AgentSession_state DEFAULT ('active') FOR state;
GO

IF COL_LENGTH(N'dbo.AgentSession', N'closed_at') IS NULL
    ALTER TABLE dbo.AgentSession ADD closed_at DATETIME2(3) NULL;
GO

IF NOT EXISTS (
    SELECT 1 FROM sys.check_constraints
    WHERE name = N'CK_AgentSession_state'
      AND parent_object_id = OBJECT_ID(N'dbo.AgentSession')
)
    ALTER TABLE dbo.AgentSession WITH CHECK
        ADD CONSTRAINT CK_AgentSession_state
        CHECK (state IN ('active', 'closed', 'expired'));
GO

IF NOT EXISTS (
    SELECT 1 FROM sys.check_constraints
    WHERE name = N'CK_AgentSession_closed'
      AND parent_object_id = OBJECT_ID(N'dbo.AgentSession')
)
    ALTER TABLE dbo.AgentSession WITH CHECK
        ADD CONSTRAINT CK_AgentSession_closed
        CHECK ((state = 'active' AND closed_at IS NULL)
            OR (state <> 'active' AND closed_at IS NOT NULL));
GO

IF NOT EXISTS (
    SELECT 1 FROM sys.indexes
    WHERE name = N'IX_AgentSession_state'
      AND object_id = OBJECT_ID(N'dbo.AgentSession')
)
    CREATE INDEX IX_AgentSession_state ON dbo.AgentSession(state);
GO

/* -------------------------------------------------------------- characters */

IF COL_LENGTH(N'dbo.AgentCharacter', N'race') IS NULL
    ALTER TABLE dbo.AgentCharacter ADD race TINYINT NULL;
GO

IF COL_LENGTH(N'dbo.AgentCharacter', N'gender') IS NULL
    ALTER TABLE dbo.AgentCharacter ADD gender TINYINT NULL;
GO

IF COL_LENGTH(N'dbo.AgentCharacter', N'model_id') IS NULL
    ALTER TABLE dbo.AgentCharacter ADD model_id INT NULL;
GO

IF COL_LENGTH(N'dbo.AgentCharacter', N'region_id') IS NULL
    ALTER TABLE dbo.AgentCharacter ADD region_id INT NULL;
GO

IF COL_LENGTH(N'dbo.AgentCharacter', N'position_updated_at') IS NULL
    ALTER TABLE dbo.AgentCharacter ADD position_updated_at DATETIME2(3) NULL;
GO

IF COL_LENGTH(N'dbo.AgentCharacter', N'last_login_at') IS NULL
    ALTER TABLE dbo.AgentCharacter ADD last_login_at DATETIME2(3) NULL;
GO

IF COL_LENGTH(N'dbo.AgentCharacter', N'deleted_at') IS NULL
    ALTER TABLE dbo.AgentCharacter ADD deleted_at DATETIME2(3) NULL;
GO

IF COL_LENGTH(N'dbo.AgentCharacter', N'row_version') IS NULL
    ALTER TABLE dbo.AgentCharacter ADD row_version ROWVERSION;
GO

IF EXISTS (
    SELECT 1 FROM sys.key_constraints
    WHERE name = N'UQ_AgentCharacter_account_name'
      AND parent_object_id = OBJECT_ID(N'dbo.AgentCharacter')
)
    ALTER TABLE dbo.AgentCharacter DROP CONSTRAINT UQ_AgentCharacter_account_name;
GO

IF NOT EXISTS (
    SELECT 1 FROM sys.indexes
    WHERE name = N'UQ_AgentCharacter_account_name_active'
      AND object_id = OBJECT_ID(N'dbo.AgentCharacter')
)
    CREATE UNIQUE INDEX UQ_AgentCharacter_account_name_active
        ON dbo.AgentCharacter(account_jid, name)
        WHERE deleted_at IS NULL;
GO

IF NOT EXISTS (
    SELECT 1 FROM sys.indexes
    WHERE name = N'IX_AgentCharacter_deleted'
      AND object_id = OBJECT_ID(N'dbo.AgentCharacter')
)
    CREATE INDEX IX_AgentCharacter_deleted ON dbo.AgentCharacter(deleted_at);
GO

/* --------------------------------------------------------- new state tables */

IF OBJECT_ID(N'dbo.CharacterProgress', N'U') IS NULL
BEGIN
    CREATE TABLE dbo.CharacterProgress (
        character_id INT NOT NULL
            CONSTRAINT PK_CharacterProgress PRIMARY KEY,
        experience BIGINT NOT NULL
            CONSTRAINT DF_CharacterProgress_experience DEFAULT (0),
        gold BIGINT NOT NULL
            CONSTRAINT DF_CharacterProgress_gold DEFAULT (0),
        skill_points INT NOT NULL
            CONSTRAINT DF_CharacterProgress_skill_points DEFAULT (0),
        stat_points INT NOT NULL
            CONSTRAINT DF_CharacterProgress_stat_points DEFAULT (0),
        updated_at DATETIME2(3) NOT NULL
            CONSTRAINT DF_CharacterProgress_updated DEFAULT (SYSUTCDATETIME()),
        CONSTRAINT CK_CharacterProgress_experience CHECK (experience >= 0),
        CONSTRAINT CK_CharacterProgress_gold CHECK (gold >= 0),
        CONSTRAINT CK_CharacterProgress_skill_points CHECK (skill_points >= 0),
        CONSTRAINT CK_CharacterProgress_stat_points CHECK (stat_points >= 0)
    );
END
GO

IF OBJECT_ID(N'dbo.CharacterInventory', N'U') IS NULL
BEGIN
    CREATE TABLE dbo.CharacterInventory (
        inventory_id BIGINT IDENTITY(1,1) NOT NULL
            CONSTRAINT PK_CharacterInventory PRIMARY KEY,
        character_id INT NOT NULL,
        slot_index SMALLINT NOT NULL
            CONSTRAINT CK_CharacterInventory_slot CHECK (slot_index >= 0),
        item_id INT NULL,
        item_count INT NOT NULL
            CONSTRAINT DF_CharacterInventory_count DEFAULT (1),
        durability INT NULL,
        updated_at DATETIME2(3) NOT NULL
            CONSTRAINT DF_CharacterInventory_updated DEFAULT (SYSUTCDATETIME()),
        CONSTRAINT UQ_CharacterInventory_slot UNIQUE (character_id, slot_index),
        CONSTRAINT CK_CharacterInventory_count CHECK (item_count >= 0)
    );
END
GO

IF NOT EXISTS (
    SELECT 1 FROM sys.indexes
    WHERE name = N'IX_CharacterInventory_item'
      AND object_id = OBJECT_ID(N'dbo.CharacterInventory')
)
    CREATE INDEX IX_CharacterInventory_item ON dbo.CharacterInventory(item_id);
GO

IF OBJECT_ID(N'dbo.CharacterEquipment', N'U') IS NULL
BEGIN
    CREATE TABLE dbo.CharacterEquipment (
        equipment_id BIGINT IDENTITY(1,1) NOT NULL
            CONSTRAINT PK_CharacterEquipment PRIMARY KEY,
        character_id INT NOT NULL,
        slot_code VARCHAR(24) NOT NULL,
        item_id INT NULL,
        plus_value TINYINT NULL,
        updated_at DATETIME2(3) NOT NULL
            CONSTRAINT DF_CharacterEquipment_updated DEFAULT (SYSUTCDATETIME()),
        CONSTRAINT UQ_CharacterEquipment_slot UNIQUE (character_id, slot_code)
    );
END
GO

IF OBJECT_ID(N'dbo.CharacterSkill', N'U') IS NULL
BEGIN
    CREATE TABLE dbo.CharacterSkill (
        character_id INT NOT NULL,
        skill_id INT NOT NULL,
        skill_level TINYINT NOT NULL
            CONSTRAINT DF_CharacterSkill_level DEFAULT (1),
        experience BIGINT NOT NULL
            CONSTRAINT DF_CharacterSkill_experience DEFAULT (0),
        updated_at DATETIME2(3) NOT NULL
            CONSTRAINT DF_CharacterSkill_updated DEFAULT (SYSUTCDATETIME()),
        CONSTRAINT PK_CharacterSkill PRIMARY KEY (character_id, skill_id),
        CONSTRAINT CK_CharacterSkill_level CHECK (skill_level BETWEEN 1 AND 255),
        CONSTRAINT CK_CharacterSkill_experience CHECK (experience >= 0)
    );
END
GO

IF OBJECT_ID(N'dbo.CharacterLifecycleAudit', N'U') IS NULL
BEGIN
    CREATE TABLE dbo.CharacterLifecycleAudit (
        audit_id BIGINT IDENTITY(1,1) NOT NULL
            CONSTRAINT PK_CharacterLifecycleAudit PRIMARY KEY,
        character_id INT NOT NULL,
        account_jid INT NOT NULL,
        action VARCHAR(16) NOT NULL
            CONSTRAINT CK_CharacterLifecycleAudit_action
            CHECK (action IN ('create', 'delete', 'recover')),
        occurred_at DATETIME2(3) NOT NULL
            CONSTRAINT DF_CharacterLifecycleAudit_occurred DEFAULT (SYSUTCDATETIME()),
        detail NVARCHAR(400) NULL
    );
END
GO

IF NOT EXISTS (
    SELECT 1 FROM sys.indexes
    WHERE name = N'IX_CharacterLifecycleAudit_character'
      AND object_id = OBJECT_ID(N'dbo.CharacterLifecycleAudit')
)
    CREATE INDEX IX_CharacterLifecycleAudit_character
        ON dbo.CharacterLifecycleAudit(character_id, occurred_at DESC);
GO

/* ------------------------------------------------------------- procedures */

CREATE OR ALTER PROCEDURE dbo.GetSchemaVersion
AS
BEGIN
    SET NOCOUNT ON;

    SELECT script_name, applied_at
    FROM dbo.SchemaVersion
    ORDER BY script_name;
END
GO

CREATE OR ALTER PROCEDURE dbo.CreateSession
    @account_jid INT,
    @username VARCHAR(25),
    @remote_ip VARCHAR(45) = NULL,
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

    INSERT INTO dbo.AgentSession
        (session_id, account_jid, username, remote_ip, state, expires_at)
    VALUES
        (@session_id, @account_jid, @username, @remote_ip, 'active', @expires_at);

    SELECT @session_id AS session_id, @expires_at AS expires_at;
END
GO

CREATE OR ALTER PROCEDURE dbo.ValidateSession
    @session_id INT
AS
BEGIN
    SET NOCOUNT ON;

    SELECT session_id, account_jid, username, selected_character_id, state, expires_at
    FROM dbo.AgentSession
    WHERE session_id = @session_id
      AND state = 'active'
      AND expires_at > SYSUTCDATETIME();
END
GO

CREATE OR ALTER PROCEDURE dbo.SelectCharacter
    @session_id INT,
    @character_id INT
AS
BEGIN
    SET NOCOUNT ON;

    DECLARE @account_jid INT;
    DECLARE @state VARCHAR(12);
    DECLARE @expires_at DATETIME2(3);

    SELECT @account_jid = account_jid,
           @state = state,
           @expires_at = expires_at
    FROM dbo.AgentSession
    WHERE session_id = @session_id;

    IF @account_jid IS NULL
       OR @state <> 'active'
       OR @expires_at <= SYSUTCDATETIME()
    BEGIN
        SELECT CAST(1 AS TINYINT) AS result_code;
        RETURN;
    END

    IF NOT EXISTS (
        SELECT 1 FROM dbo.AgentCharacter
        WHERE character_id = @character_id
          AND account_jid = @account_jid
          AND deleted_at IS NULL
    )
    BEGIN
        SELECT CAST(2 AS TINYINT) AS result_code;
        RETURN;
    END

    UPDATE dbo.AgentSession
    SET selected_character_id = @character_id
    WHERE session_id = @session_id;

    UPDATE dbo.AgentCharacter
    SET last_login_at = SYSUTCDATETIME(),
        updated_at = SYSUTCDATETIME()
    WHERE character_id = @character_id
      AND account_jid = @account_jid;

    SELECT CAST(0 AS TINYINT) AS result_code;
END
GO

CREATE OR ALTER PROCEDURE dbo.CloseSession
    @session_id INT,
    @reason VARCHAR(16)
AS
BEGIN
    SET NOCOUNT ON;

    IF NOT EXISTS (SELECT 1 FROM dbo.AgentSession WHERE session_id = @session_id)
    BEGIN
        SELECT CAST(0 AS BIT) AS closed;
        RETURN;
    END

    UPDATE dbo.AgentSession
    SET state = 'closed',
        closed_at = COALESCE(closed_at, SYSUTCDATETIME())
    WHERE session_id = @session_id
      AND state = 'active';

    SELECT CAST(1 AS BIT) AS closed;
END
GO

CREATE OR ALTER PROCEDURE dbo.ExpireSessions
    @batch_size INT = 1000
AS
BEGIN
    SET NOCOUNT ON;

    IF @batch_size IS NULL OR @batch_size < 1 OR @batch_size > 100000
        THROW 50230, N'batch_size must be between 1 and 100000.', 1;

    UPDATE TOP (@batch_size) dbo.AgentSession
    SET state = 'expired',
        closed_at = SYSUTCDATETIME()
    WHERE state = 'active'
      AND expires_at <= SYSUTCDATETIME();

    SELECT @@ROWCOUNT AS expired_count;
END
GO

CREATE OR ALTER PROCEDURE dbo.LoadCharacters
    @account_jid INT
AS
BEGIN
    SET NOCOUNT ON;

    SELECT character_id, name, level, hp, mp, x, y, z,
           race, gender, model_id, last_login_at, row_version
    FROM dbo.AgentCharacter
    WHERE account_jid = @account_jid
      AND deleted_at IS NULL
    ORDER BY character_id;
END
GO

CREATE OR ALTER PROCEDURE dbo.CreateCharacter
    @account_jid INT,
    @name VARCHAR(32),
    @race TINYINT = NULL,
    @gender TINYINT = NULL,
    @model_id INT = NULL
AS
BEGIN
    SET NOCOUNT ON;

    IF @account_jid IS NULL OR @account_jid <= 0
        THROW 50220, N'account_jid must be positive.', 1;

    IF @name IS NULL OR LEN(@name) = 0
        THROW 50221, N'name is required.', 1;

    IF EXISTS (
        SELECT 1 FROM dbo.AgentCharacter
        WHERE account_jid = @account_jid
          AND name = @name
          AND deleted_at IS NULL
    )
        THROW 50222, N'A character with that name already exists for the account.', 1;

    INSERT INTO dbo.AgentCharacter (account_jid, name, race, gender, model_id)
    VALUES (@account_jid, @name, @race, @gender, @model_id);

    DECLARE @character_id INT = CAST(SCOPE_IDENTITY() AS INT);

    INSERT INTO dbo.CharacterLifecycleAudit (character_id, account_jid, action)
    VALUES (@character_id, @account_jid, 'create');

    SELECT @character_id AS character_id;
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
    @z FLOAT,
    @row_version BINARY(8)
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
      AND account_jid = @account_jid
      AND deleted_at IS NULL
      AND row_version = @row_version;

    IF @@ROWCOUNT > 0
    BEGIN
        SELECT CAST(0 AS TINYINT) AS result_code;
        RETURN;
    END

    IF NOT EXISTS (
        SELECT 1 FROM dbo.AgentCharacter
        WHERE character_id = @character_id
          AND account_jid = @account_jid
          AND deleted_at IS NULL
    )
    BEGIN
        SELECT CAST(1 AS TINYINT) AS result_code;
        RETURN;
    END

    SELECT CAST(2 AS TINYINT) AS result_code;
END
GO

CREATE OR ALTER PROCEDURE dbo.DeleteCharacter
    @account_jid INT,
    @character_id INT
AS
BEGIN
    SET NOCOUNT ON;

    DECLARE @deleted_at DATETIME2(3);

    SELECT @deleted_at = deleted_at
    FROM dbo.AgentCharacter
    WHERE character_id = @character_id
      AND account_jid = @account_jid;

    IF @@ROWCOUNT = 0
    BEGIN
        SELECT CAST(1 AS TINYINT) AS result_code;
        RETURN;
    END

    IF @deleted_at IS NOT NULL
    BEGIN
        SELECT CAST(2 AS TINYINT) AS result_code;
        RETURN;
    END

    UPDATE dbo.AgentCharacter
    SET deleted_at = SYSUTCDATETIME(),
        updated_at = SYSUTCDATETIME()
    WHERE character_id = @character_id
      AND account_jid = @account_jid;

    INSERT INTO dbo.CharacterLifecycleAudit (character_id, account_jid, action)
    VALUES (@character_id, @account_jid, 'delete');

    SELECT CAST(0 AS TINYINT) AS result_code;
END
GO

CREATE OR ALTER PROCEDURE dbo.RecoverCharacter
    @account_jid INT,
    @character_id INT
AS
BEGIN
    SET NOCOUNT ON;

    DECLARE @name VARCHAR(32);
    DECLARE @deleted_at DATETIME2(3);

    SELECT @name = name, @deleted_at = deleted_at
    FROM dbo.AgentCharacter
    WHERE character_id = @character_id
      AND account_jid = @account_jid;

    IF @@ROWCOUNT = 0
    BEGIN
        SELECT CAST(1 AS TINYINT) AS result_code;
        RETURN;
    END

    IF @deleted_at IS NULL
    BEGIN
        SELECT CAST(2 AS TINYINT) AS result_code;
        RETURN;
    END

    -- The filtered unique index would reject the update; report it as a conflict.
    IF EXISTS (
        SELECT 1 FROM dbo.AgentCharacter
        WHERE account_jid = @account_jid
          AND name = @name
          AND character_id <> @character_id
          AND deleted_at IS NULL
    )
    BEGIN
        SELECT CAST(2 AS TINYINT) AS result_code;
        RETURN;
    END

    UPDATE dbo.AgentCharacter
    SET deleted_at = NULL,
        updated_at = SYSUTCDATETIME()
    WHERE character_id = @character_id
      AND account_jid = @account_jid;

    INSERT INTO dbo.CharacterLifecycleAudit (character_id, account_jid, action)
    VALUES (@character_id, @account_jid, 'recover');

    SELECT CAST(0 AS TINYINT) AS result_code;
END
GO

CREATE OR ALTER PROCEDURE dbo.SetCharacterPosition
    @character_id INT,
    @account_jid INT,
    @region_id INT,
    @x FLOAT,
    @y FLOAT,
    @z FLOAT
AS
BEGIN
    SET NOCOUNT ON;

    -- Gated by D-050: the server must not call this until a region-to-world
    -- conversion is proven.
    UPDATE dbo.AgentCharacter
    SET region_id = @region_id,
        x = @x,
        y = @y,
        z = @z,
        position_updated_at = SYSUTCDATETIME(),
        updated_at = SYSUTCDATETIME()
    WHERE character_id = @character_id
      AND account_jid = @account_jid
      AND deleted_at IS NULL;

    SELECT CAST(CASE WHEN @@ROWCOUNT > 0 THEN 0 ELSE 1 END AS TINYINT) AS result_code;
END
GO

/* ------------------------------------------------- deferred state procedures */

CREATE OR ALTER PROCEDURE dbo.LoadInventory
    @character_id INT,
    @account_jid INT
AS
BEGIN
    SET NOCOUNT ON;

    IF NOT EXISTS (
        SELECT 1 FROM dbo.AgentCharacter
        WHERE character_id = @character_id
          AND account_jid = @account_jid
          AND deleted_at IS NULL
    )
        RETURN;

    SELECT inventory_id, slot_index, item_id, item_count, durability
    FROM dbo.CharacterInventory
    WHERE character_id = @character_id
    ORDER BY slot_index;
END
GO

CREATE OR ALTER PROCEDURE dbo.SaveInventoryItem
    @character_id INT,
    @account_jid INT,
    @slot_index SMALLINT,
    @item_id INT,
    @item_count INT,
    @durability INT = NULL
AS
BEGIN
    SET NOCOUNT ON;

    IF @slot_index IS NULL OR @slot_index < 0
        THROW 50240, N'slot_index must be non-negative.', 1;
    IF @item_count IS NULL OR @item_count < 0
        THROW 50241, N'item_count must be non-negative.', 1;

    IF NOT EXISTS (
        SELECT 1 FROM dbo.AgentCharacter
        WHERE character_id = @character_id
          AND account_jid = @account_jid
          AND deleted_at IS NULL
    )
    BEGIN
        SELECT CAST(1 AS TINYINT) AS result_code;
        RETURN;
    END

    UPDATE dbo.CharacterInventory
    SET item_id = @item_id,
        item_count = @item_count,
        durability = @durability,
        updated_at = SYSUTCDATETIME()
    WHERE character_id = @character_id
      AND slot_index = @slot_index;

    IF @@ROWCOUNT = 0
        INSERT INTO dbo.CharacterInventory
            (character_id, slot_index, item_id, item_count, durability)
        VALUES
            (@character_id, @slot_index, @item_id, @item_count, @durability);

    SELECT CAST(0 AS TINYINT) AS result_code;
END
GO

CREATE OR ALTER PROCEDURE dbo.DeleteInventoryItem
    @character_id INT,
    @account_jid INT,
    @slot_index SMALLINT
AS
BEGIN
    SET NOCOUNT ON;

    IF NOT EXISTS (
        SELECT 1 FROM dbo.AgentCharacter
        WHERE character_id = @character_id
          AND account_jid = @account_jid
          AND deleted_at IS NULL
    )
    BEGIN
        SELECT CAST(1 AS TINYINT) AS result_code;
        RETURN;
    END

    DELETE FROM dbo.CharacterInventory
    WHERE character_id = @character_id
      AND slot_index = @slot_index;

    SELECT CAST(CASE WHEN @@ROWCOUNT > 0 THEN 0 ELSE 1 END AS TINYINT) AS result_code;
END
GO

CREATE OR ALTER PROCEDURE dbo.LoadEquipment
    @character_id INT,
    @account_jid INT
AS
BEGIN
    SET NOCOUNT ON;

    IF NOT EXISTS (
        SELECT 1 FROM dbo.AgentCharacter
        WHERE character_id = @character_id
          AND account_jid = @account_jid
          AND deleted_at IS NULL
    )
        RETURN;

    SELECT equipment_id, slot_code, item_id, plus_value
    FROM dbo.CharacterEquipment
    WHERE character_id = @character_id
    ORDER BY slot_code;
END
GO

CREATE OR ALTER PROCEDURE dbo.SaveEquipmentItem
    @character_id INT,
    @account_jid INT,
    @slot_code VARCHAR(24),
    @item_id INT,
    @plus_value TINYINT = NULL
AS
BEGIN
    SET NOCOUNT ON;

    IF @slot_code IS NULL OR LEN(@slot_code) = 0 OR LEN(@slot_code) > 24
        THROW 50242, N'slot_code must be 1-24 characters.', 1;

    IF NOT EXISTS (
        SELECT 1 FROM dbo.AgentCharacter
        WHERE character_id = @character_id
          AND account_jid = @account_jid
          AND deleted_at IS NULL
    )
    BEGIN
        SELECT CAST(1 AS TINYINT) AS result_code;
        RETURN;
    END

    UPDATE dbo.CharacterEquipment
    SET item_id = @item_id,
        plus_value = @plus_value,
        updated_at = SYSUTCDATETIME()
    WHERE character_id = @character_id
      AND slot_code = @slot_code;

    IF @@ROWCOUNT = 0
        INSERT INTO dbo.CharacterEquipment
            (character_id, slot_code, item_id, plus_value)
        VALUES
            (@character_id, @slot_code, @item_id, @plus_value);

    SELECT CAST(0 AS TINYINT) AS result_code;
END
GO

CREATE OR ALTER PROCEDURE dbo.DeleteEquipmentItem
    @character_id INT,
    @account_jid INT,
    @slot_code VARCHAR(24)
AS
BEGIN
    SET NOCOUNT ON;

    IF NOT EXISTS (
        SELECT 1 FROM dbo.AgentCharacter
        WHERE character_id = @character_id
          AND account_jid = @account_jid
          AND deleted_at IS NULL
    )
    BEGIN
        SELECT CAST(1 AS TINYINT) AS result_code;
        RETURN;
    END

    DELETE FROM dbo.CharacterEquipment
    WHERE character_id = @character_id
      AND slot_code = @slot_code;

    SELECT CAST(CASE WHEN @@ROWCOUNT > 0 THEN 0 ELSE 1 END AS TINYINT) AS result_code;
END
GO

CREATE OR ALTER PROCEDURE dbo.LoadCharacterSkills
    @character_id INT,
    @account_jid INT
AS
BEGIN
    SET NOCOUNT ON;

    IF NOT EXISTS (
        SELECT 1 FROM dbo.AgentCharacter
        WHERE character_id = @character_id
          AND account_jid = @account_jid
          AND deleted_at IS NULL
    )
        RETURN;

    SELECT skill_id, skill_level, experience
    FROM dbo.CharacterSkill
    WHERE character_id = @character_id
    ORDER BY skill_id;
END
GO

CREATE OR ALTER PROCEDURE dbo.SaveCharacterSkill
    @character_id INT,
    @account_jid INT,
    @skill_id INT,
    @skill_level TINYINT,
    @experience BIGINT = 0
AS
BEGIN
    SET NOCOUNT ON;

    IF @skill_level IS NULL OR @skill_level < 1
        THROW 50243, N'skill_level must be between 1 and 255.', 1;
    IF @experience IS NULL OR @experience < 0
        THROW 50244, N'experience must be non-negative.', 1;

    IF NOT EXISTS (
        SELECT 1 FROM dbo.AgentCharacter
        WHERE character_id = @character_id
          AND account_jid = @account_jid
          AND deleted_at IS NULL
    )
    BEGIN
        SELECT CAST(1 AS TINYINT) AS result_code;
        RETURN;
    END

    UPDATE dbo.CharacterSkill
    SET skill_level = @skill_level,
        experience = @experience,
        updated_at = SYSUTCDATETIME()
    WHERE character_id = @character_id
      AND skill_id = @skill_id;

    IF @@ROWCOUNT = 0
        INSERT INTO dbo.CharacterSkill
            (character_id, skill_id, skill_level, experience)
        VALUES
            (@character_id, @skill_id, @skill_level, @experience);

    SELECT CAST(0 AS TINYINT) AS result_code;
END
GO

CREATE OR ALTER PROCEDURE dbo.LoadProgress
    @character_id INT,
    @account_jid INT
AS
BEGIN
    SET NOCOUNT ON;

    IF NOT EXISTS (
        SELECT 1 FROM dbo.AgentCharacter
        WHERE character_id = @character_id
          AND account_jid = @account_jid
          AND deleted_at IS NULL
    )
        RETURN;

    SELECT experience, gold, skill_points, stat_points
    FROM dbo.CharacterProgress
    WHERE character_id = @character_id;
END
GO

CREATE OR ALTER PROCEDURE dbo.SaveProgress
    @character_id INT,
    @account_jid INT,
    @experience BIGINT,
    @gold BIGINT,
    @skill_points INT,
    @stat_points INT
AS
BEGIN
    SET NOCOUNT ON;

    IF @experience IS NULL OR @experience < 0
        THROW 50245, N'experience must be non-negative.', 1;
    IF @gold IS NULL OR @gold < 0
        THROW 50246, N'gold must be non-negative.', 1;
    IF @skill_points IS NULL OR @skill_points < 0
        THROW 50247, N'skill_points must be non-negative.', 1;
    IF @stat_points IS NULL OR @stat_points < 0
        THROW 50248, N'stat_points must be non-negative.', 1;

    IF NOT EXISTS (
        SELECT 1 FROM dbo.AgentCharacter
        WHERE character_id = @character_id
          AND account_jid = @account_jid
          AND deleted_at IS NULL
    )
    BEGIN
        SELECT CAST(1 AS TINYINT) AS result_code;
        RETURN;
    END

    UPDATE dbo.CharacterProgress
    SET experience = @experience,
        gold = @gold,
        skill_points = @skill_points,
        stat_points = @stat_points,
        updated_at = SYSUTCDATETIME()
    WHERE character_id = @character_id;

    IF @@ROWCOUNT = 0
        INSERT INTO dbo.CharacterProgress
            (character_id, experience, gold, skill_points, stat_points)
        VALUES
            (@character_id, @experience, @gold, @skill_points, @stat_points);

    SELECT CAST(0 AS TINYINT) AS result_code;
END
GO

IF NOT EXISTS (
    SELECT 1 FROM dbo.SchemaVersion
    WHERE script_name = N'V005__runtime_state.sql'
)
    INSERT INTO dbo.SchemaVersion (script_name, notes)
    VALUES (N'V005__runtime_state.sql', N'Alter sessions/characters; add progress, inventory, equipment, skill, lifecycle audit; replace runtime procedures');
GO

PRINT N'SRO_SHARED V005 applied.';
GO
