/*
    SRO_SHARED / V003__import_schema.sql

    Creates the import/provenance surface defined in
    FINAL_SRO_SHARED_SCHEMA_DESIGN.md §3.

    Rules honoured:
      - Raw rows are byte-faithful (decoded, TAB-delimited, empty fields kept).
      - Idempotency keys never depend on batch_id where a stable source key
        exists: (source_id, line_no) for raw rows and (source_sha256, line_no)
        for typed rows added in V004.
      - This schema is staging only; the game server never reads it.
      - No cross-database foreign keys.

    Idempotent: every object is created only when absent.
*/

USE [SRO_SHARED];
GO

SET NOCOUNT ON;
SET XACT_ABORT ON;
SET QUOTED_IDENTIFIER ON;
SET ANSI_NULLS ON;
GO

IF SCHEMA_ID(N'import') IS NULL
    EXEC(N'CREATE SCHEMA import AUTHORIZATION dbo;');
GO

IF OBJECT_ID(N'import.MediaImportBatch', N'U') IS NULL
BEGIN
    CREATE TABLE import.MediaImportBatch (
        batch_id INT IDENTITY(1,1) NOT NULL
            CONSTRAINT PK_MediaImportBatch PRIMARY KEY,
        started_at DATETIME2(3) NOT NULL
            CONSTRAINT DF_MediaImportBatch_started DEFAULT (SYSUTCDATETIME()),
        completed_at DATETIME2(3) NULL,
        source_root NVARCHAR(400) NOT NULL,
        tool_version VARCHAR(32) NOT NULL,
        status VARCHAR(12) NOT NULL
            CONSTRAINT CK_MediaImportBatch_status
            CHECK (status IN ('running', 'completed', 'failed', 'aborted')),
        expected_files INT NULL,
        processed_files INT NOT NULL
            CONSTRAINT DF_MediaImportBatch_processed DEFAULT (0),
        failed_files INT NOT NULL
            CONSTRAINT DF_MediaImportBatch_failed DEFAULT (0),
        notes NVARCHAR(2000) NULL
    );
END
GO

IF NOT EXISTS (
    SELECT 1 FROM sys.indexes
    WHERE name = N'IX_MediaImportBatch_status'
      AND object_id = OBJECT_ID(N'import.MediaImportBatch')
)
    CREATE INDEX IX_MediaImportBatch_status
        ON import.MediaImportBatch(status, started_at DESC);
GO

IF OBJECT_ID(N'import.MediaImportSource', N'U') IS NULL
BEGIN
    CREATE TABLE import.MediaImportSource (
        source_id INT IDENTITY(1,1) NOT NULL
            CONSTRAINT PK_MediaImportSource PRIMARY KEY,
        batch_id INT NOT NULL,
        relative_path NVARCHAR(400) NOT NULL,
        file_name NVARCHAR(260) NOT NULL,
        encoding VARCHAR(16) NOT NULL
            CONSTRAINT CK_MediaImportSource_encoding
            CHECK (encoding IN ('utf-16le', 'cp949', 'ascii', 'empty')),
        byte_size BIGINT NOT NULL
            CONSTRAINT CK_MediaImportSource_byte_size CHECK (byte_size >= 0),
        sha256 CHAR(64) NOT NULL,
        physical_lines INT NOT NULL
            CONSTRAINT CK_MediaImportSource_physical_lines CHECK (physical_lines >= 0),
        data_rows INT NOT NULL
            CONSTRAINT CK_MediaImportSource_data_rows CHECK (data_rows >= 0),
        column_count_min SMALLINT NULL
            CONSTRAINT CK_MediaImportSource_col_min CHECK (column_count_min >= 0),
        column_count_max SMALLINT NULL
            CONSTRAINT CK_MediaImportSource_col_max CHECK (column_count_max >= 0),
        is_index BIT NOT NULL
            CONSTRAINT DF_MediaImportSource_is_index DEFAULT (0),
        status VARCHAR(12) NOT NULL
            CONSTRAINT CK_MediaImportSource_status
            CHECK (status IN ('pending', 'staged', 'loaded', 'failed', 'skipped')),
        loaded_at DATETIME2(3) NULL,
        CONSTRAINT UQ_MediaImportSource_batch_path UNIQUE (batch_id, relative_path),
        CONSTRAINT CK_MediaImportSource_counts CHECK (data_rows <= physical_lines),
        CONSTRAINT FK_MediaImportSource_batch FOREIGN KEY (batch_id)
            REFERENCES import.MediaImportBatch(batch_id)
    );
END
GO

IF NOT EXISTS (
    SELECT 1 FROM sys.indexes
    WHERE name = N'IX_MediaImportSource_sha256'
      AND object_id = OBJECT_ID(N'import.MediaImportSource')
)
    CREATE INDEX IX_MediaImportSource_sha256 ON import.MediaImportSource(sha256);
GO

IF OBJECT_ID(N'import.MediaRawRow', N'U') IS NULL
BEGIN
    CREATE TABLE import.MediaRawRow (
        raw_row_id BIGINT IDENTITY(1,1) NOT NULL
            CONSTRAINT PK_MediaRawRow PRIMARY KEY,
        source_id INT NOT NULL,
        line_no INT NOT NULL
            CONSTRAINT CK_MediaRawRow_line_no CHECK (line_no >= 1),
        field_count SMALLINT NOT NULL
            CONSTRAINT CK_MediaRawRow_field_count CHECK (field_count >= 1),
        raw_text NVARCHAR(MAX) NOT NULL,
        raw_sha256 CHAR(64) NULL,
        CONSTRAINT UQ_MediaRawRow_source_line UNIQUE (source_id, line_no),
        CONSTRAINT FK_MediaRawRow_source FOREIGN KEY (source_id)
            REFERENCES import.MediaImportSource(source_id)
    );
END
GO

IF NOT EXISTS (
    SELECT 1 FROM sys.indexes
    WHERE name = N'IX_MediaRawRow_source'
      AND object_id = OBJECT_ID(N'import.MediaRawRow')
)
    CREATE INDEX IX_MediaRawRow_source ON import.MediaRawRow(source_id);
GO

IF OBJECT_ID(N'import.MediaImportIssue', N'U') IS NULL
BEGIN
    CREATE TABLE import.MediaImportIssue (
        issue_id BIGINT IDENTITY(1,1) NOT NULL
            CONSTRAINT PK_MediaImportIssue PRIMARY KEY,
        batch_id INT NOT NULL,
        source_id INT NULL,
        raw_row_id BIGINT NULL,
        dataset VARCHAR(32) NULL,
        issue_code VARCHAR(40) NOT NULL,
        severity VARCHAR(8) NOT NULL
            CONSTRAINT CK_MediaImportIssue_severity
            CHECK (severity IN ('INFO', 'WARNING', 'ERROR')),
        detail NVARCHAR(1000) NOT NULL,
        created_at DATETIME2(3) NOT NULL
            CONSTRAINT DF_MediaImportIssue_created DEFAULT (SYSUTCDATETIME()),
        CONSTRAINT FK_MediaImportIssue_batch FOREIGN KEY (batch_id)
            REFERENCES import.MediaImportBatch(batch_id),
        CONSTRAINT FK_MediaImportIssue_source FOREIGN KEY (source_id)
            REFERENCES import.MediaImportSource(source_id),
        CONSTRAINT FK_MediaImportIssue_raw FOREIGN KEY (raw_row_id)
            REFERENCES import.MediaRawRow(raw_row_id)
    );
END
GO

IF NOT EXISTS (
    SELECT 1 FROM sys.indexes
    WHERE name = N'IX_MediaImportIssue_batch_severity'
      AND object_id = OBJECT_ID(N'import.MediaImportIssue')
)
    CREATE INDEX IX_MediaImportIssue_batch_severity
        ON import.MediaImportIssue(batch_id, severity);
GO

IF NOT EXISTS (
    SELECT 1 FROM sys.indexes
    WHERE name = N'IX_MediaImportIssue_code'
      AND object_id = OBJECT_ID(N'import.MediaImportIssue')
)
    CREATE INDEX IX_MediaImportIssue_code ON import.MediaImportIssue(issue_code);
GO

IF NOT EXISTS (
    SELECT 1 FROM sys.indexes
    WHERE name = N'IX_MediaImportIssue_source'
      AND object_id = OBJECT_ID(N'import.MediaImportIssue')
)
    CREATE INDEX IX_MediaImportIssue_source ON import.MediaImportIssue(source_id);
GO

IF OBJECT_ID(N'import.MediaDatasetLoad', N'U') IS NULL
BEGIN
    CREATE TABLE import.MediaDatasetLoad (
        batch_id INT NOT NULL,
        dataset_name VARCHAR(32) NOT NULL,
        stage_order SMALLINT NOT NULL
            CONSTRAINT CK_MediaDatasetLoad_stage_order CHECK (stage_order >= 1),
        status VARCHAR(12) NOT NULL
            CONSTRAINT CK_MediaDatasetLoad_status
            CHECK (status IN ('pending', 'running', 'loaded', 'failed')),
        rows_read INT NOT NULL
            CONSTRAINT DF_MediaDatasetLoad_read DEFAULT (0),
        rows_loaded INT NOT NULL
            CONSTRAINT DF_MediaDatasetLoad_loaded DEFAULT (0),
        rows_rejected INT NOT NULL
            CONSTRAINT DF_MediaDatasetLoad_rejected DEFAULT (0),
        started_at DATETIME2(3) NULL,
        completed_at DATETIME2(3) NULL,
        CONSTRAINT PK_MediaDatasetLoad PRIMARY KEY (batch_id, dataset_name),
        CONSTRAINT UQ_MediaDatasetLoad_stage UNIQUE (batch_id, stage_order),
        CONSTRAINT FK_MediaDatasetLoad_batch FOREIGN KEY (batch_id)
            REFERENCES import.MediaImportBatch(batch_id)
    );
END
GO

IF OBJECT_ID(N'import.NullTokenPolicy', N'U') IS NULL
BEGIN
    CREATE TABLE import.NullTokenPolicy (
        dataset VARCHAR(32) NOT NULL,
        column_no SMALLINT NOT NULL
            CONSTRAINT CK_NullTokenPolicy_column_no CHECK (column_no >= 1),
        token VARCHAR(16) NOT NULL,
        action VARCHAR(8) NOT NULL
            CONSTRAINT CK_NullTokenPolicy_action
            CHECK (action IN ('null', 'literal', 'reject')),
        note NVARCHAR(400) NULL,
        CONSTRAINT PK_NullTokenPolicy PRIMARY KEY (dataset, column_no, token)
    );
END
GO

IF NOT EXISTS (
    SELECT 1 FROM dbo.SchemaVersion
    WHERE script_name = N'V003__import_schema.sql'
)
    INSERT INTO dbo.SchemaVersion (script_name, notes)
    VALUES (N'V003__import_schema.sql', N'Create import schema: batches, sources, raw rows, issues, dataset checkpoints, null-token policy');
GO

PRINT N'SRO_SHARED V003 applied.';
GO
