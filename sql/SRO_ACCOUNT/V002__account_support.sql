/*
    SRO_ACCOUNT / V002__account_support.sql

    Additive support objects required by FINAL_SRO_ACCOUNT_SCHEMA_DESIGN.md §4.4
    and by the server startup compatibility check.

    Contents:
      - dbo.GetSchemaVersion : read-only migration ledger query.

    Not included (documented as optional in the design):
      - IX_Account_username_status : only if a measurement shows it helps.
      - A stricter hex pre-check inside VerifyAccount : optional; the table
        check constraint already rejects non-hex values on write, and the
        procedure must keep returning result code 1 for a malformed hash.

    Idempotent: CREATE OR ALTER plus a guarded SchemaVersion insert.
*/

USE [SRO_ACCOUNT];
GO

SET NOCOUNT ON;
SET XACT_ABORT ON;
SET QUOTED_IDENTIFIER ON;
SET ANSI_NULLS ON;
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

IF NOT EXISTS (
    SELECT 1 FROM dbo.SchemaVersion
    WHERE script_name = N'V002__account_support.sql'
)
    INSERT INTO dbo.SchemaVersion (script_name, notes)
    VALUES (N'V002__account_support.sql', N'Add dbo.GetSchemaVersion');
GO

PRINT N'SRO_ACCOUNT V002 applied.';
GO
