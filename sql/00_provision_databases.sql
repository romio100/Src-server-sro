/*
    00_provision_databases.sql

    Phase 2 design artifact. DO NOT EXECUTE until the Phase 1 audit and Phase 2
    schema design have been reviewed and Phase 3 is explicitly approved.

    Creates exactly three databases:
        SRO_ACCOUNT
        SRO_SHARED
        SRO_SHARED_LOG

    Safety:
      - No DROP, ALTER, ATTACH, DETACH, RESTORE, or REPAIR statement.
      - No reference to SILKROAD_R_ACCOUNT, SILKROAD_CERTIFICATION,
        SILKROAD_R_SHARD, SILKROAD_R_SHARD_LOG, _ev_account, _ev_shard,
        _ev_log, or ISRO_RECONSTRUCTION.
      - Existing target databases are left untouched.
      - "master" is used only as the provisioning connection; it is not a
        runtime dependency of the server.

    Run against the configured instance:
        sqlcmd -S tcp:127.0.0.1,54827 -E -b -i sql/00_provision_databases.sql
*/

USE [master];
GO

SET NOCOUNT ON;
SET XACT_ABORT ON;
GO

IF DB_ID(N'SRO_ACCOUNT') IS NULL
BEGIN
    PRINT N'Creating database SRO_ACCOUNT';
    EXEC(N'CREATE DATABASE [SRO_ACCOUNT];');
END
ELSE
    PRINT N'Database SRO_ACCOUNT already exists; not modified';
GO

IF DB_ID(N'SRO_SHARED') IS NULL
BEGIN
    PRINT N'Creating database SRO_SHARED';
    EXEC(N'CREATE DATABASE [SRO_SHARED];');
END
ELSE
    PRINT N'Database SRO_SHARED already exists; not modified';
GO

IF DB_ID(N'SRO_SHARED_LOG') IS NULL
BEGIN
    PRINT N'Creating database SRO_SHARED_LOG';
    EXEC(N'CREATE DATABASE [SRO_SHARED_LOG];');
END
ELSE
    PRINT N'Database SRO_SHARED_LOG already exists; not modified';
GO

IF EXISTS (
    SELECT 1
    FROM sys.databases
    WHERE name IN (N'SRO_ACCOUNT', N'SRO_SHARED', N'SRO_SHARED_LOG')
      AND state_desc <> N'ONLINE'
)
    THROW 50000, N'One or more target databases were created but are not ONLINE.', 1;

PRINT N'Phase 2 provisioning check complete: three target databases are ONLINE.';
GO
