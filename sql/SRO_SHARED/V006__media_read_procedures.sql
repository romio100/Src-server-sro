/*
    SRO_SHARED / V006__media_read_procedures.sql

    Read-only Media procedures from FINAL_SRO_SHARED_SCHEMA_DESIGN.md §6.4.

    Status: created so the schema is complete, but deliberately not wired into
    the server. D-064 blocks any runtime Media consumer. All procedures are
    read-only and return no row for an unknown natural key.
*/

USE [SRO_SHARED];
GO

SET NOCOUNT ON;
SET XACT_ABORT ON;
SET QUOTED_IDENTIFIER ON;
SET ANSI_NULLS ON;
GO

CREATE OR ALTER PROCEDURE media.GetItemById
    @item_id INT
AS
BEGIN
    SET NOCOUNT ON;

    SELECT i.item_id,
           i.code,
           i.name,
           i.name_key,
           i.description_key,
           i.model_path,
           i.model_path_alt1,
           i.model_path_alt2,
           i.icon_path,
           i.runtime_family,
           n.text_value AS name_text,
           d.text_value AS description_text
    FROM media.ItemDefinition i
    LEFT JOIN media.LocalizedString n ON n.text_key = i.name_key
    LEFT JOIN media.LocalizedString d ON d.text_key = i.description_key
    WHERE i.item_id = @item_id;
END
GO

CREATE OR ALTER PROCEDURE media.GetSkillById
    @skill_id INT
AS
BEGIN
    SET NOCOUNT ON;

    SELECT s.skill_id,
           s.code,
           s.group_id,
           g.group_code,
           s.resource_path,
           s.name_key,
           s.tooltip_key,
           s.study_key,
           s.runtime_family,
           n.text_value AS name_text,
           t.text_value AS tooltip_text,
           k.text_value AS study_text
    FROM media.SkillDefinition s
    INNER JOIN media.SkillGroup g ON g.group_id = s.group_id
    LEFT JOIN media.LocalizedString n ON n.text_key = s.name_key
    LEFT JOIN media.LocalizedString t ON t.text_key = s.tooltip_key
    LEFT JOIN media.LocalizedString k ON k.text_key = s.study_key
    WHERE s.skill_id = @skill_id;
END
GO

CREATE OR ALTER PROCEDURE media.GetCharacterDefinitionById
    @def_id INT
AS
BEGIN
    SET NOCOUNT ON;

    SELECT c.def_id,
           c.code,
           c.code_family,
           c.name,
           c.name_key,
           c.description_key,
           c.runtime_family,
           n.text_value AS name_text,
           d.text_value AS description_text
    FROM media.CharacterDefinition c
    LEFT JOIN media.LocalizedString n ON n.text_key = c.name_key
    LEFT JOIN media.LocalizedString d ON d.text_key = c.description_key
    WHERE c.def_id = @def_id;
END
GO

CREATE OR ALTER PROCEDURE media.GetRegionById
    @region_id INT
AS
BEGIN
    SET NOCOUNT ON;

    SELECT TOP (1) region_row_id, region_id, region_code, region_name, source_flag
    FROM media.RegionCode
    WHERE region_id = @region_id
      AND is_runtime_active = 1
    ORDER BY region_row_id;
END
GO

CREATE OR ALTER PROCEDURE media.GetLocalizedString
    @text_key VARCHAR(128)
AS
BEGIN
    SET NOCOUNT ON;

    SELECT text_key, text_value
    FROM media.LocalizedString
    WHERE text_key = @text_key;
END
GO

CREATE OR ALTER PROCEDURE media.ListNpcPlacements
    @region_id INT
AS
BEGIN
    SET NOCOUNT ON;

    SELECT placement_id, region_id, npc_def_id, x, y, z
    FROM media.NpcPlacement
    WHERE region_id = @region_id
    ORDER BY placement_id;
END
GO

IF NOT EXISTS (
    SELECT 1 FROM dbo.SchemaVersion
    WHERE script_name = N'V006__media_read_procedures.sql'
)
    INSERT INTO dbo.SchemaVersion (script_name, notes)
    VALUES (N'V006__media_read_procedures.sql', N'Add read-only media.Get*/List procedures (not wired to the server)');
GO

PRINT N'SRO_SHARED V006 applied.';
GO
