/*
    verify_schema.sql

    Read-only verification for the Phase 2 design. Safe to run before code
    changes. It creates and alters nothing.

    Exit behavior:
      - Prints PASS/FAIL lines.
      - Raises an error (non-zero with sqlcmd -b) if any required object is
        missing or if a new module still references a legacy database or
        procedure name.

    Run:
        sqlcmd -S tcp:127.0.0.1,54827 -E -b -i sql/verify_schema.sql
*/

USE [master];
GO

SET NOCOUNT ON;
GO

DECLARE @fail INT = 0;

IF DB_ID(N'SRO_ACCOUNT') IS NULL OR DB_ID(N'SRO_SHARED') IS NULL
   OR DB_ID(N'SRO_SHARED_LOG') IS NULL
BEGIN
    PRINT N'FAIL: one or more target databases are missing.';
    THROW 50998, N'Target databases are missing; run the provisioning and schema scripts first.', 1;
END

IF EXISTS (
    SELECT 1 FROM sys.databases
    WHERE name IN (N'SRO_ACCOUNT', N'SRO_SHARED', N'SRO_SHARED_LOG')
      AND state_desc <> N'ONLINE'
)
BEGIN
    PRINT N'FAIL: a target database is not ONLINE.';
    SET @fail = 1;
END
ELSE
    PRINT N'PASS: SRO_ACCOUNT, SRO_SHARED, SRO_SHARED_LOG are ONLINE.';

IF OBJECT_ID(N'SRO_ACCOUNT.dbo.Account', N'U') IS NULL
BEGIN
    PRINT N'FAIL: SRO_ACCOUNT.dbo.Account is missing.';
    SET @fail = 1;
END
ELSE
    PRINT N'PASS: SRO_ACCOUNT.dbo.Account exists.';

IF OBJECT_ID(N'SRO_ACCOUNT.dbo.VerifyAccount', N'P') IS NULL
BEGIN
    PRINT N'FAIL: SRO_ACCOUNT.dbo.VerifyAccount is missing.';
    SET @fail = 1;
END
ELSE
    PRINT N'PASS: SRO_ACCOUNT.dbo.VerifyAccount exists.';

IF OBJECT_ID(N'SRO_ACCOUNT.dbo.CreateAccount', N'P') IS NULL
BEGIN
    PRINT N'FAIL: SRO_ACCOUNT.dbo.CreateAccount is missing.';
    SET @fail = 1;
END
ELSE
    PRINT N'PASS: SRO_ACCOUNT.dbo.CreateAccount exists.';

IF OBJECT_ID(N'SRO_SHARED.dbo.Shard', N'U') IS NULL
BEGIN
    PRINT N'FAIL: SRO_SHARED.dbo.Shard is missing.';
    SET @fail = 1;
END
ELSE
    PRINT N'PASS: SRO_SHARED.dbo.Shard exists.';

IF OBJECT_ID(N'SRO_SHARED.dbo.AgentSession', N'U') IS NULL
BEGIN
    PRINT N'FAIL: SRO_SHARED.dbo.AgentSession is missing.';
    SET @fail = 1;
END
ELSE
    PRINT N'PASS: SRO_SHARED.dbo.AgentSession exists.';

IF OBJECT_ID(N'SRO_SHARED.dbo.AgentCharacter', N'U') IS NULL
BEGIN
    PRINT N'FAIL: SRO_SHARED.dbo.AgentCharacter is missing.';
    SET @fail = 1;
END
ELSE
    PRINT N'PASS: SRO_SHARED.dbo.AgentCharacter exists.';

IF OBJECT_ID(N'SRO_SHARED.dbo.GetShard', N'P') IS NULL
BEGIN
    PRINT N'FAIL: SRO_SHARED.dbo.GetShard is missing.';
    SET @fail = 1;
END
ELSE
    PRINT N'PASS: SRO_SHARED.dbo.GetShard exists.';

IF OBJECT_ID(N'SRO_SHARED.dbo.CreateSession', N'P') IS NULL
BEGIN
    PRINT N'FAIL: SRO_SHARED.dbo.CreateSession is missing.';
    SET @fail = 1;
END
ELSE
    PRINT N'PASS: SRO_SHARED.dbo.CreateSession exists.';

IF OBJECT_ID(N'SRO_SHARED.dbo.ValidateSession', N'P') IS NULL
BEGIN
    PRINT N'FAIL: SRO_SHARED.dbo.ValidateSession is missing.';
    SET @fail = 1;
END
ELSE
    PRINT N'PASS: SRO_SHARED.dbo.ValidateSession exists.';

IF OBJECT_ID(N'SRO_SHARED.dbo.LoadCharacters', N'P') IS NULL
BEGIN
    PRINT N'FAIL: SRO_SHARED.dbo.LoadCharacters is missing.';
    SET @fail = 1;
END
ELSE
    PRINT N'PASS: SRO_SHARED.dbo.LoadCharacters exists.';

IF OBJECT_ID(N'SRO_SHARED.dbo.CreateCharacter', N'P') IS NULL
BEGIN
    PRINT N'FAIL: SRO_SHARED.dbo.CreateCharacter is missing.';
    SET @fail = 1;
END
ELSE
    PRINT N'PASS: SRO_SHARED.dbo.CreateCharacter exists.';

IF OBJECT_ID(N'SRO_SHARED.dbo.SaveCharacter', N'P') IS NULL
BEGIN
    PRINT N'FAIL: SRO_SHARED.dbo.SaveCharacter is missing.';
    SET @fail = 1;
END
ELSE
    PRINT N'PASS: SRO_SHARED.dbo.SaveCharacter exists.';

IF OBJECT_ID(N'SRO_SHARED.dbo.SessionIdSequence', N'SO') IS NULL
BEGIN
    PRINT N'FAIL: SRO_SHARED.dbo.SessionIdSequence is missing.';
    SET @fail = 1;
END
ELSE
    PRINT N'PASS: SRO_SHARED.dbo.SessionIdSequence exists.';

IF NOT EXISTS (SELECT 1 FROM SRO_SHARED.dbo.Shard WHERE shard_id = 323)
BEGIN
    PRINT N'FAIL: SRO_SHARED.dbo.Shard has no row 323.';
    SET @fail = 1;
END
ELSE
    PRINT N'PASS: SRO_SHARED.dbo.Shard row 323 exists.';

IF OBJECT_ID(N'SRO_SHARED_LOG.dbo.LoginAudit', N'U') IS NULL
   OR OBJECT_ID(N'SRO_SHARED_LOG.dbo.ProtocolEvent', N'U') IS NULL
   OR OBJECT_ID(N'SRO_SHARED_LOG.dbo.ErrorLog', N'U') IS NULL
   OR OBJECT_ID(N'SRO_SHARED_LOG.dbo.OperationalLog', N'U') IS NULL
BEGIN
    PRINT N'FAIL: one or more SRO_SHARED_LOG tables are missing.';
    SET @fail = 1;
END
ELSE
    PRINT N'PASS: SRO_SHARED_LOG tables exist.';

IF OBJECT_ID(N'SRO_SHARED_LOG.dbo.WriteLoginAudit', N'P') IS NULL
   OR OBJECT_ID(N'SRO_SHARED_LOG.dbo.WriteProtocolEvent', N'P') IS NULL
   OR OBJECT_ID(N'SRO_SHARED_LOG.dbo.WriteError', N'P') IS NULL
   OR OBJECT_ID(N'SRO_SHARED_LOG.dbo.WriteOperation', N'P') IS NULL
BEGIN
    PRINT N'FAIL: one or more SRO_SHARED_LOG procedures are missing.';
    SET @fail = 1;
END
ELSE
    PRINT N'PASS: SRO_SHARED_LOG procedures exist.';

/*
    Legacy-name scan of the new modules. This does not inspect the C++ source;
    it only proves the new SQL modules do not name the legacy databases or the
    legacy certification procedure.
*/
IF EXISTS (
    SELECT 1 FROM SRO_ACCOUNT.sys.sql_modules
    WHERE definition LIKE N'%SILKROAD%'
       OR definition LIKE N'%[_]CertifyTB[_]User%'
       OR definition LIKE N'%ISRO[_]RECONSTRUCTION%'
)
BEGIN
    PRINT N'FAIL: SRO_ACCOUNT modules reference a legacy name.';
    SET @fail = 1;
END
ELSE
    PRINT N'PASS: SRO_ACCOUNT modules contain no legacy name.';

IF EXISTS (
    SELECT 1 FROM SRO_SHARED.sys.sql_modules
    WHERE definition LIKE N'%SILKROAD%'
       OR definition LIKE N'%[_]CertifyTB[_]User%'
       OR definition LIKE N'%ISRO[_]RECONSTRUCTION%'
)
BEGIN
    PRINT N'FAIL: SRO_SHARED modules reference a legacy name.';
    SET @fail = 1;
END
ELSE
    PRINT N'PASS: SRO_SHARED modules contain no legacy name.';

IF EXISTS (
    SELECT 1 FROM SRO_SHARED_LOG.sys.sql_modules
    WHERE definition LIKE N'%SILKROAD%'
       OR definition LIKE N'%[_]CertifyTB[_]User%'
       OR definition LIKE N'%ISRO[_]RECONSTRUCTION%'
)
BEGIN
    PRINT N'FAIL: SRO_SHARED_LOG modules reference a legacy name.';
    SET @fail = 1;
END
ELSE
    PRINT N'PASS: SRO_SHARED_LOG modules contain no legacy name.';

IF @fail <> 0
    THROW 50999, N'Schema verification failed; see FAIL lines above.', 1;

PRINT N'ALL CHECKS PASSED.';
GO
