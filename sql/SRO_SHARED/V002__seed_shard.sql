/*
    SRO_SHARED / V002__seed_shard.sql

    Phase 2 design artifact. DO NOT EXECUTE until reviewed.

    Seeds the only shard value supported by current evidence:
        323 / Palmyra / 1000

    Evidence:
      - Captured A101 payload (docs/gateway_opcode_6107_6101_2002_investigation_20261107.md)
      - Gateway 0x6101 fallback (src/gateway/gateway_server.cpp:117-123)
      - Gateway lookup target is 323 (src/gateway/gateway_server.cpp:116)

    Idempotent: an existing row is never overwritten.
*/

USE [SRO_SHARED];
GO

SET NOCOUNT ON;
SET XACT_ABORT ON;
GO

IF NOT EXISTS (SELECT 1 FROM dbo.Shard WHERE shard_id = 323)
BEGIN
    INSERT INTO dbo.Shard (shard_id, name, max_user)
    VALUES (323, N'Palmyra', 1000);
    PRINT N'Inserted shard 323 / Palmyra / 1000';
END
ELSE
    PRINT N'Shard 323 already exists; not modified';
GO

IF NOT EXISTS (
    SELECT 1 FROM dbo.SchemaVersion
    WHERE script_name = N'V002__seed_shard.sql'
)
    INSERT INTO dbo.SchemaVersion (script_name, notes)
    VALUES (N'V002__seed_shard.sql', N'Seed shard 323 / Palmyra / 1000');
GO

PRINT N'SRO_SHARED V002 applied.';
GO
