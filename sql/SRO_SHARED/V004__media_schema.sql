/*
    SRO_SHARED / V004__media_schema.sql

    Creates the typed Media surface defined in FINAL_SRO_SHARED_SCHEMA_DESIGN.md §4.

    Rules honoured:
      - Only proven fields become typed columns; everything else stays in
        import.MediaRawRow.
      - Conflicting rows are preserved in the Variant tables; no arbitrary
        runtime variant is chosen here. RuntimeSelection only records the
        priority order, marked PROVISIONAL where the decision is blocked.
      - Idempotency keys use (source_sha256, line_no), not batch ids.
      - No cross-database foreign keys. Logical item/region references are
        intentionally not FKs (D-033).

    Idempotent: every object is created only when absent, views use
    CREATE OR ALTER.
*/

USE [SRO_SHARED];
GO

SET NOCOUNT ON;
SET XACT_ABORT ON;
SET QUOTED_IDENTIFIER ON;
SET ANSI_NULLS ON;
GO

IF SCHEMA_ID(N'media') IS NULL
    EXEC(N'CREATE SCHEMA media AUTHORIZATION dbo;');
GO

IF OBJECT_ID(N'media.RuntimeSelection', N'U') IS NULL
BEGIN
    CREATE TABLE media.RuntimeSelection (
        dataset VARCHAR(32) NOT NULL
            CONSTRAINT PK_RuntimeSelection PRIMARY KEY,
        family_priority VARCHAR(200) NOT NULL,
        selected_at DATETIME2(3) NOT NULL
            CONSTRAINT DF_RuntimeSelection_selected DEFAULT (SYSUTCDATETIME()),
        notes NVARCHAR(400) NULL
    );
END
GO

IF OBJECT_ID(N'media.LocalizedString', N'U') IS NULL
BEGIN
    CREATE TABLE media.LocalizedString (
        text_key VARCHAR(128) COLLATE Latin1_General_100_BIN2 NOT NULL
            CONSTRAINT PK_LocalizedString PRIMARY KEY,
        text_value NVARCHAR(400) NULL,
        source_id INT NULL,
        source_line INT NULL,
        import_batch_id INT NULL,
        updated_at DATETIME2(3) NOT NULL
            CONSTRAINT DF_LocalizedString_updated DEFAULT (SYSUTCDATETIME())
    );
END
GO

IF OBJECT_ID(N'media.ItemDefinition', N'U') IS NULL
BEGIN
    CREATE TABLE media.ItemDefinition (
        item_id INT NOT NULL
            CONSTRAINT PK_ItemDefinition PRIMARY KEY,
        code VARCHAR(100) COLLATE Latin1_General_100_BIN2 NOT NULL,
        name NVARCHAR(200) NULL,
        name_key VARCHAR(128) COLLATE Latin1_General_100_BIN2 NULL,
        description_key VARCHAR(128) COLLATE Latin1_General_100_BIN2 NULL,
        model_path NVARCHAR(260) NULL,
        model_path_alt1 NVARCHAR(260) NULL,
        model_path_alt2 NVARCHAR(260) NULL,
        icon_path NVARCHAR(260) NULL,
        runtime_family VARCHAR(32) NOT NULL,
        source_id INT NOT NULL,
        source_line INT NOT NULL,
        import_batch_id INT NOT NULL,
        CONSTRAINT CK_ItemDefinition_item_id CHECK (item_id > 0),
        CONSTRAINT UQ_ItemDefinition_code UNIQUE (code)
    );
END
GO

IF NOT EXISTS (
    SELECT 1 FROM sys.indexes
    WHERE name = N'IX_ItemDefinition_name_key'
      AND object_id = OBJECT_ID(N'media.ItemDefinition')
)
    CREATE INDEX IX_ItemDefinition_name_key ON media.ItemDefinition(name_key);
GO

IF OBJECT_ID(N'media.ItemVariant', N'U') IS NULL
BEGIN
    CREATE TABLE media.ItemVariant (
        item_id INT NOT NULL,
        source_sha256 CHAR(64) NOT NULL,
        line_no INT NOT NULL
            CONSTRAINT CK_ItemVariant_line_no CHECK (line_no >= 1),
        family VARCHAR(32) NOT NULL,
        raw_row_id BIGINT NULL,
        CONSTRAINT PK_ItemVariant PRIMARY KEY (item_id, source_sha256, line_no),
        CONSTRAINT FK_ItemVariant_raw FOREIGN KEY (raw_row_id)
            REFERENCES import.MediaRawRow(raw_row_id)
    );
END
GO

IF NOT EXISTS (
    SELECT 1 FROM sys.indexes
    WHERE name = N'IX_ItemVariant_item_id'
      AND object_id = OBJECT_ID(N'media.ItemVariant')
)
    CREATE INDEX IX_ItemVariant_item_id ON media.ItemVariant(item_id);
GO

IF OBJECT_ID(N'media.SkillGroup', N'U') IS NULL
BEGIN
    CREATE TABLE media.SkillGroup (
        group_id INT NOT NULL
            CONSTRAINT PK_SkillGroup PRIMARY KEY,
        group_code VARCHAR(100) COLLATE Latin1_General_100_BIN2 NOT NULL,
        is_sentinel BIT NOT NULL,
        source_id INT NOT NULL,
        source_line INT NOT NULL,
        import_batch_id INT NOT NULL,
        CONSTRAINT CK_SkillGroup_sentinel CHECK (is_sentinel = 0 OR group_id = 0),
        CONSTRAINT UQ_SkillGroup_code UNIQUE (group_code)
    );
END
GO

IF OBJECT_ID(N'media.SkillDefinition', N'U') IS NULL
BEGIN
    CREATE TABLE media.SkillDefinition (
        skill_id INT NOT NULL
            CONSTRAINT PK_SkillDefinition PRIMARY KEY,
        code VARCHAR(100) COLLATE Latin1_General_100_BIN2 NOT NULL,
        group_id INT NOT NULL,
        resource_path NVARCHAR(260) NULL,
        name_key VARCHAR(128) COLLATE Latin1_General_100_BIN2 NULL,
        tooltip_key VARCHAR(128) COLLATE Latin1_General_100_BIN2 NULL,
        study_key VARCHAR(128) COLLATE Latin1_General_100_BIN2 NULL,
        runtime_family VARCHAR(32) NOT NULL,
        source_id INT NOT NULL,
        source_line INT NOT NULL,
        import_batch_id INT NOT NULL,
        CONSTRAINT UQ_SkillDefinition_code UNIQUE (code),
        CONSTRAINT FK_SkillDefinition_group FOREIGN KEY (group_id)
            REFERENCES media.SkillGroup(group_id)
    );
END
GO

IF NOT EXISTS (
    SELECT 1 FROM sys.indexes
    WHERE name = N'IX_SkillDefinition_group'
      AND object_id = OBJECT_ID(N'media.SkillDefinition')
)
    CREATE INDEX IX_SkillDefinition_group ON media.SkillDefinition(group_id);
GO

IF NOT EXISTS (
    SELECT 1 FROM sys.indexes
    WHERE name = N'IX_SkillDefinition_name_key'
      AND object_id = OBJECT_ID(N'media.SkillDefinition')
)
    CREATE INDEX IX_SkillDefinition_name_key ON media.SkillDefinition(name_key);
GO

IF OBJECT_ID(N'media.SkillTextKey', N'U') IS NULL
BEGIN
    CREATE TABLE media.SkillTextKey (
        skill_id INT NOT NULL,
        kind VARCHAR(16) NOT NULL
            CONSTRAINT CK_SkillTextKey_kind CHECK (kind IN ('NAME', 'TOOLTIP', 'STUDY')),
        text_key VARCHAR(128) COLLATE Latin1_General_100_BIN2 NULL,
        CONSTRAINT PK_SkillTextKey PRIMARY KEY (skill_id, kind),
        CONSTRAINT FK_SkillTextKey_skill FOREIGN KEY (skill_id)
            REFERENCES media.SkillDefinition(skill_id)
    );
END
GO

IF OBJECT_ID(N'media.SkillVariant', N'U') IS NULL
BEGIN
    CREATE TABLE media.SkillVariant (
        skill_id INT NOT NULL,
        source_sha256 CHAR(64) NOT NULL,
        line_no INT NOT NULL
            CONSTRAINT CK_SkillVariant_line_no CHECK (line_no >= 1),
        family VARCHAR(32) NOT NULL,
        raw_row_id BIGINT NULL,
        CONSTRAINT PK_SkillVariant PRIMARY KEY (skill_id, source_sha256, line_no),
        CONSTRAINT FK_SkillVariant_raw FOREIGN KEY (raw_row_id)
            REFERENCES import.MediaRawRow(raw_row_id)
    );
END
GO

IF NOT EXISTS (
    SELECT 1 FROM sys.indexes
    WHERE name = N'IX_SkillVariant_skill_id'
      AND object_id = OBJECT_ID(N'media.SkillVariant')
)
    CREATE INDEX IX_SkillVariant_skill_id ON media.SkillVariant(skill_id);
GO

IF OBJECT_ID(N'media.CharacterDefinition', N'U') IS NULL
BEGIN
    CREATE TABLE media.CharacterDefinition (
        def_id INT NOT NULL
            CONSTRAINT PK_CharacterDefinition PRIMARY KEY,
        code VARCHAR(100) COLLATE Latin1_General_100_BIN2 NOT NULL,
        code_family VARCHAR(8) NULL,
        name NVARCHAR(200) NULL,
        name_key VARCHAR(128) COLLATE Latin1_General_100_BIN2 NULL,
        description_key VARCHAR(128) COLLATE Latin1_General_100_BIN2 NULL,
        runtime_family VARCHAR(32) NOT NULL,
        source_id INT NOT NULL,
        source_line INT NOT NULL,
        import_batch_id INT NOT NULL,
        CONSTRAINT UQ_CharacterDefinition_code UNIQUE (code)
    );
END
GO

IF NOT EXISTS (
    SELECT 1 FROM sys.indexes
    WHERE name = N'IX_CharacterDefinition_family'
      AND object_id = OBJECT_ID(N'media.CharacterDefinition')
)
    CREATE INDEX IX_CharacterDefinition_family ON media.CharacterDefinition(code_family);
GO

IF NOT EXISTS (
    SELECT 1 FROM sys.indexes
    WHERE name = N'IX_CharacterDefinition_name_key'
      AND object_id = OBJECT_ID(N'media.CharacterDefinition')
)
    CREATE INDEX IX_CharacterDefinition_name_key ON media.CharacterDefinition(name_key);
GO

IF OBJECT_ID(N'media.CharacterTextKey', N'U') IS NULL
BEGIN
    CREATE TABLE media.CharacterTextKey (
        def_id INT NOT NULL,
        kind VARCHAR(16) NOT NULL
            CONSTRAINT CK_CharacterTextKey_kind
            CHECK (kind IN ('NAME', 'DESCRIPTION')),
        text_key VARCHAR(128) COLLATE Latin1_General_100_BIN2 NULL,
        CONSTRAINT PK_CharacterTextKey PRIMARY KEY (def_id, kind),
        CONSTRAINT FK_CharacterTextKey_def FOREIGN KEY (def_id)
            REFERENCES media.CharacterDefinition(def_id)
    );
END
GO

IF OBJECT_ID(N'media.CharacterVariant', N'U') IS NULL
BEGIN
    CREATE TABLE media.CharacterVariant (
        def_id INT NOT NULL,
        source_sha256 CHAR(64) NOT NULL,
        line_no INT NOT NULL
            CONSTRAINT CK_CharacterVariant_line_no CHECK (line_no >= 1),
        family VARCHAR(32) NOT NULL,
        raw_row_id BIGINT NULL,
        CONSTRAINT PK_CharacterVariant PRIMARY KEY (def_id, source_sha256, line_no),
        CONSTRAINT FK_CharacterVariant_raw FOREIGN KEY (raw_row_id)
            REFERENCES import.MediaRawRow(raw_row_id)
    );
END
GO

IF NOT EXISTS (
    SELECT 1 FROM sys.indexes
    WHERE name = N'IX_CharacterVariant_def_id'
      AND object_id = OBJECT_ID(N'media.CharacterVariant')
)
    CREATE INDEX IX_CharacterVariant_def_id ON media.CharacterVariant(def_id);
GO

IF OBJECT_ID(N'media.RegionCode', N'U') IS NULL
BEGIN
    CREATE TABLE media.RegionCode (
        region_row_id INT IDENTITY(1,1) NOT NULL
            CONSTRAINT PK_RegionCode PRIMARY KEY,
        region_id INT NOT NULL,
        region_code VARCHAR(64) COLLATE Latin1_General_100_BIN2 NULL,
        region_name NVARCHAR(200) NULL,
        source_flag TINYINT NULL,
        is_runtime_active BIT NOT NULL,
        conflict_note NVARCHAR(400) NULL,
        source_id INT NOT NULL,
        source_sha256 CHAR(64) NOT NULL,
        line_no INT NOT NULL
            CONSTRAINT CK_RegionCode_line_no CHECK (line_no >= 1),
        import_batch_id INT NOT NULL,
        CONSTRAINT UQ_RegionCode_source UNIQUE (source_sha256, line_no)
    );
END
GO

IF NOT EXISTS (
    SELECT 1 FROM sys.indexes
    WHERE name = N'UQ_RegionCode_active'
      AND object_id = OBJECT_ID(N'media.RegionCode')
)
    CREATE UNIQUE INDEX UQ_RegionCode_active
        ON media.RegionCode(region_id)
        WHERE is_runtime_active = 1;
GO

IF NOT EXISTS (
    SELECT 1 FROM sys.indexes
    WHERE name = N'IX_RegionCode_region_id'
      AND object_id = OBJECT_ID(N'media.RegionCode')
)
    CREATE INDEX IX_RegionCode_region_id ON media.RegionCode(region_id);
GO

IF NOT EXISTS (
    SELECT 1 FROM sys.indexes
    WHERE name = N'IX_RegionCode_code'
      AND object_id = OBJECT_ID(N'media.RegionCode')
)
    CREATE INDEX IX_RegionCode_code ON media.RegionCode(region_code);
GO

IF OBJECT_ID(N'media.RegionName', N'U') IS NULL
BEGIN
    CREATE TABLE media.RegionName (
        region_code VARCHAR(64) COLLATE Latin1_General_100_BIN2 NOT NULL
            CONSTRAINT PK_RegionName PRIMARY KEY,
        display_name NVARCHAR(200) NULL,
        source_id INT NULL,
        source_line INT NULL,
        import_batch_id INT NULL
    );
END
GO

IF OBJECT_ID(N'media.NpcPlacement', N'U') IS NULL
BEGIN
    CREATE TABLE media.NpcPlacement (
        placement_id BIGINT IDENTITY(1,1) NOT NULL
            CONSTRAINT PK_NpcPlacement PRIMARY KEY,
        region_id INT NULL,
        npc_def_id INT NULL,
        x DECIMAL(18,6) NULL,
        y DECIMAL(18,6) NULL,
        z DECIMAL(18,6) NULL,
        source_id INT NOT NULL,
        source_sha256 CHAR(64) NOT NULL,
        line_no INT NOT NULL
            CONSTRAINT CK_NpcPlacement_line_no CHECK (line_no >= 1),
        import_batch_id INT NOT NULL,
        CONSTRAINT UQ_NpcPlacement_source UNIQUE (source_sha256, line_no)
    );
END
GO

IF NOT EXISTS (
    SELECT 1 FROM sys.indexes
    WHERE name = N'IX_NpcPlacement_region'
      AND object_id = OBJECT_ID(N'media.NpcPlacement')
)
    CREATE INDEX IX_NpcPlacement_region ON media.NpcPlacement(region_id);
GO

IF NOT EXISTS (
    SELECT 1 FROM sys.indexes
    WHERE name = N'IX_NpcPlacement_def'
      AND object_id = OBJECT_ID(N'media.NpcPlacement')
)
    CREATE INDEX IX_NpcPlacement_def ON media.NpcPlacement(npc_def_id);
GO

IF NOT EXISTS (
    SELECT 1 FROM media.RuntimeSelection
    WHERE dataset = N'skill'
)
    INSERT INTO media.RuntimeSelection (dataset, family_priority, notes)
    VALUES (N'skill', N'revision_r,lower,upper',
            N'PROVISIONAL: blocked by D-019; importer must not treat as approved runtime priority');
GO

IF NOT EXISTS (
    SELECT 1 FROM media.RuntimeSelection
    WHERE dataset = N'item'
)
    INSERT INTO media.RuntimeSelection (dataset, family_priority, notes)
    VALUES (N'item', N'source_path_order',
            N'PROVISIONAL: no family chosen (D-024 blocked); deterministic source-path order only');
GO

IF NOT EXISTS (
    SELECT 1 FROM media.RuntimeSelection
    WHERE dataset = N'character'
)
    INSERT INTO media.RuntimeSelection (dataset, family_priority, notes)
    VALUES (N'character', N'source_path_order',
            N'PROVISIONAL: no family chosen (D-025 blocked); deterministic source-path order only');
GO

CREATE OR ALTER VIEW media.vw_SkillText
AS
SELECT d.skill_id,
       d.code,
       d.group_id,
       d.runtime_family,
       n.text_value AS name_text,
       t.text_value AS tooltip_text,
       s.text_value AS study_text
FROM media.SkillDefinition d
LEFT JOIN media.LocalizedString n ON n.text_key = d.name_key
LEFT JOIN media.LocalizedString t ON t.text_key = d.tooltip_key
LEFT JOIN media.LocalizedString s ON s.text_key = d.study_key;
GO

CREATE OR ALTER VIEW media.vw_ItemText
AS
SELECT i.item_id,
       i.code,
       i.runtime_family,
       n.text_value AS name_text,
       d.text_value AS description_text
FROM media.ItemDefinition i
LEFT JOIN media.LocalizedString n ON n.text_key = i.name_key
LEFT JOIN media.LocalizedString d ON d.text_key = i.description_key;
GO

CREATE OR ALTER VIEW media.vw_CharacterText
AS
SELECT c.def_id,
       c.code,
       c.code_family,
       c.runtime_family,
       n.text_value AS name_text,
       d.text_value AS description_text
FROM media.CharacterDefinition c
LEFT JOIN media.LocalizedString n ON n.text_key = c.name_key
LEFT JOIN media.LocalizedString d ON d.text_key = c.description_key;
GO

CREATE OR ALTER VIEW media.vw_ActiveRegion
AS
SELECT region_row_id,
       region_id,
       region_code,
       region_name,
       source_flag
FROM media.RegionCode
WHERE is_runtime_active = 1;
GO

IF NOT EXISTS (
    SELECT 1 FROM dbo.SchemaVersion
    WHERE script_name = N'V004__media_schema.sql'
)
    INSERT INTO dbo.SchemaVersion (script_name, notes)
    VALUES (N'V004__media_schema.sql', N'Create media schema: typed definitions, variants, regions, placement, reporting views');
GO

PRINT N'SRO_SHARED V004 applied.';
GO
