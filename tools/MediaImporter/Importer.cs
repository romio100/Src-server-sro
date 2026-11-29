using System.Data;
using System.Globalization;
using System.Security.Cryptography;
using System.Text;
using Microsoft.Data.SqlClient;

namespace Isro.MediaImporter;

internal sealed class ImportOptions
{
    public required string Root { get; init; }
    public required string ConnectionString { get; init; }
    public required string EvidenceDir { get; init; }
    public int? BatchId { get; init; }
    public int MaxIssues { get; init; } = 200;
    public string ToolVersion { get; init; } = "1.0.0";
}

internal sealed class FileOutcome
{
    public required string FamilyKey { get; init; }
    public required string FileName { get; init; }
    public required string Encoding { get; init; }
    public required string Sha256 { get; init; }
    public long ByteSize { get; init; }
    public int PhysicalLines { get; set; }
    public int BlankLines { get; set; }
    public int RejectedLines { get; set; }
    public int ParsedRows { get; set; }
    public int InsertedRows { get; set; }
    public bool IsIndexFile { get; set; }
    public string Status { get; set; } = "pending";
    public string? Detail { get; set; }
}

internal sealed class ImportOutcome
{
    public int BatchId { get; set; }
    public int DiscoveredFiles { get; set; }
    public int LoadedFiles { get; set; }
    public int SkippedFiles { get; set; }
    public int FailedFiles { get; set; }
    public long RawRows { get; set; }
    public long ReusedRawRows { get; set; }
    public long TypedRows { get; set; }
    public long IndexRows { get; set; }
    public long RejectedRows { get; set; }
    public int ErrorIssues { get; set; }
    public int WarningIssues { get; set; }
    public List<FileOutcome> Files { get; } = new();
}

internal static class Importer
{
    private static readonly string[] ProvenanceNames =
    {
        "source_file", "source_sha256", "source_line", "source_encoding", "is_index_file", "import_batch_id",
    };

    public static ImportOutcome Run(ImportOptions options, ProfileResult profile, Action<string>? log = null)
    {
        var outcome = new ImportOutcome { DiscoveredFiles = profile.Files.Count };

        using var conn = new SqlConnection(options.ConnectionString);
        conn.Open();
        ValidateTargetSchema(conn, profile);

        outcome.BatchId = PrepareBatch(conn, options);
        log?.Invoke($"batch_id={outcome.BatchId}");

        var families = profile.Families.Values.OrderBy(f => f.FamilyKey, StringComparer.Ordinal).ToList();
        InsertDatasetLoads(conn, outcome.BatchId, families);
        var alreadyLoaded = options.BatchId is null
            ? null
            : LoadLoadedSources(conn, outcome.BatchId);
        if (alreadyLoaded is { Count: > 0 })
            log?.Invoke($"resume: {alreadyLoaded.Count} file(s) already loaded will be kept");

        var issueStop = false;
        var processed = 0;
        foreach (var family in families)
        {
            SetDatasetRunning(conn, outcome.BatchId, family.FamilyKey);

            long familyRead = 0, familyLoaded = 0, familyRejected = 0;
            var familyFailed = false;

            foreach (var file in family.Files.OrderBy(f => f.FileName, StringComparer.OrdinalIgnoreCase))
            {
                processed++;
                var fileOutcome = new FileOutcome
                {
                    FamilyKey = family.FamilyKey,
                    FileName = file.FileName,
                    Encoding = file.Encoding,
                    Sha256 = file.Sha256,
                    ByteSize = file.ByteSize,
                    PhysicalLines = file.PhysicalLines,
                    BlankLines = file.BlankLines,
                    RejectedLines = file.RejectedLines,
                    ParsedRows = file.DataRows,
                    IsIndexFile = file.IsIndexShape,
                };
                outcome.Files.Add(fileOutcome);

                if (alreadyLoaded is not null &&
                    alreadyLoaded.TryGetValue(file.FileName, out var prior) &&
                    string.Equals(prior.Sha256, file.Sha256, StringComparison.OrdinalIgnoreCase) &&
                    prior.DataRows == file.DataRows)
                {
                    fileOutcome.InsertedRows = prior.DataRows;
                    fileOutcome.Status = "loaded";
                    fileOutcome.Detail = "already loaded in this batch";
                    outcome.TypedRows += prior.DataRows;
                    outcome.ReusedRawRows += prior.DataRows;
                    if (file.IsIndexShape)
                        outcome.IndexRows += prior.DataRows;
                }
                else
                {
                    ProcessFile(conn, options, family, file, fileOutcome, outcome, log);
                }

                familyRead += fileOutcome.ParsedRows;
                familyRejected += fileOutcome.RejectedLines;
                if (processed % 250 == 0)
                    log?.Invoke($"  imported {processed}/{profile.Files.Count} files, typed rows={outcome.TypedRows}");
                if (fileOutcome.Status == "loaded")
                {
                    familyLoaded += fileOutcome.InsertedRows;
                    outcome.LoadedFiles++;
                }
                else if (fileOutcome.Status == "failed")
                {
                    outcome.FailedFiles++;
                    familyFailed = true;
                }
                else
                {
                    outcome.SkippedFiles++;
                }

                if (outcome.ErrorIssues >= options.MaxIssues)
                {
                    issueStop = true;
                    log?.Invoke($"stopping after {outcome.ErrorIssues} ERROR issues (--max-issues)");
                    break;
                }
            }

            SetDatasetCompleted(conn, outcome.BatchId, family.FamilyKey,
                                familyFailed ? "failed" : "loaded",
                                (int)familyRead, (int)familyLoaded, (int)familyRejected);

            if (issueStop)
                break;
        }

        WriteFamilyMetadata(conn, outcome.BatchId, profile);
        CompleteBatch(conn, options, outcome, issueStop);
        log?.Invoke($"batch {outcome.BatchId}: loaded={outcome.LoadedFiles} skipped={outcome.SkippedFiles} failed={outcome.FailedFiles} rows={outcome.TypedRows}");
        return outcome;
    }

    private static void ProcessFile(SqlConnection conn, ImportOptions options, FamilyPlan family,
                                    FileRecord file, FileOutcome fileOutcome, ImportOutcome outcome,
                                    Action<string>? log)
    {
        ParsedFile parsed;
        try
        {
            parsed = MediaScanner.Parse(file);
        }
        catch (Exception ex)
        {
            parsed = new ParsedFile { Record = file };
            parsed.Errors.Add("read failed: " + ex.Message);
        }

        var fatalError = file.Error;
        if (fatalError is null && parsed.Rows.Count == 0 && parsed.Errors.Count > 0)
            fatalError = parsed.Errors[0];
        var isEmpty = file.Encoding == "empty" || (parsed.Rows.Count == 0 && fatalError is null);

        fileOutcome.PhysicalLines = file.PhysicalLines;
        fileOutcome.BlankLines = file.BlankLines;
        fileOutcome.RejectedLines = file.RejectedLines;
        fileOutcome.ParsedRows = file.DataRows;
        fileOutcome.IsIndexFile = file.IsIndexShape;

        using var tx = conn.BeginTransaction();
        try
        {
            var sourceId = UpsertSource(conn, tx, outcome.BatchId, file, parsed, out var reuseRawRows);

            if (fatalError is not null)
            {
                AddIssue(conn, tx, outcome.BatchId, sourceId, "DECODE_FAILED", "ERROR", fatalError);
                UpdateSourceStatus(conn, tx, sourceId, "failed");
                BumpBatch(conn, tx, outcome.BatchId, failed: true);
                tx.Commit();
                fileOutcome.Status = "failed";
                fileOutcome.Detail = fatalError;
                outcome.ErrorIssues++;
                return;
            }

            if (isEmpty)
            {
                var code = file.Encoding == "empty" ? "EMPTY_FILE" : "EMPTY_DATA";
                AddIssue(conn, tx, outcome.BatchId, sourceId, code, "INFO",
                         file.Encoding == "empty" ? "0-byte source file" : "no data rows after decoding");
                UpdateSourceStatus(conn, tx, sourceId, "skipped");
                BumpBatch(conn, tx, outcome.BatchId, failed: false);
                tx.Commit();
                fileOutcome.Status = "skipped";
                fileOutcome.Detail = code;
                return;
            }

            if (family.HasTable)
                DeleteTypedRows(conn, tx, family, file.FileName);

            var rawRows = 0L;
            if (reuseRawRows && CountRawRows(conn, tx, sourceId) == parsed.Rows.Count)
            {
                outcome.ReusedRawRows += parsed.Rows.Count;
            }
            else
            {
                DeleteRawRows(conn, tx, sourceId);
                rawRows = StageRawRows(conn, tx, sourceId, parsed);
                outcome.RawRows += rawRows;
            }

            var inserted = 0;
            if (family.HasTable)
            {
                inserted = BulkLoadTyped(conn, tx, family, file, parsed, outcome.BatchId);
                outcome.TypedRows += inserted;
                if (file.IsIndexShape)
                    outcome.IndexRows += inserted;
            }
            else
            {
                AddIssue(conn, tx, outcome.BatchId, sourceId, "NO_DESTINATION_TABLE", "WARNING",
                         $"family '{family.FamilyKey}' has no typed table because the profile found no rows");
            }

            outcome.RejectedRows += parsed.Errors.Count;
            if (parsed.Errors.Count > 0)
            {
                foreach (var error in parsed.Errors.Take(20))
                    AddIssue(conn, tx, outcome.BatchId, sourceId, "ROW_REJECTED", "WARNING", error);
                outcome.WarningIssues += Math.Min(parsed.Errors.Count, 20);
            }

            UpdateSourceStatus(conn, tx, sourceId, "loaded", parsed);
            BumpBatch(conn, tx, outcome.BatchId, failed: false);
            tx.Commit();

            fileOutcome.InsertedRows = inserted;
            fileOutcome.Status = "loaded";
            if (parsed.Errors.Count > 0)
                fileOutcome.Detail = $"{parsed.Errors.Count} rejected line(s)";
        }
        catch (Exception ex)
        {
            try
            {
                tx.Rollback();
            }
            catch (Exception rollbackEx)
            {
                log?.Invoke($"rollback failed for {file.FileName}: {rollbackEx.Message}");
            }
            fileOutcome.Status = "failed";
            fileOutcome.Detail = ex.Message;
            outcome.ErrorIssues++;
            log?.Invoke($"FAILED {file.FileName}: {ex.Message}");
            try
            {
                RecordFailure(conn, options, outcome, file, ex.Message);
            }
            catch (Exception recordEx)
            {
                log?.Invoke($"could not record failure for {file.FileName}: {recordEx.Message}");
            }
        }
    }

    private static void RecordFailure(SqlConnection conn, ImportOptions options, ImportOutcome outcome,
                                      FileRecord file, string message)
    {
        using var tx = conn.BeginTransaction();
        var sourceId = UpsertSource(conn, tx, outcome.BatchId, file,
                                    new ParsedFile { Record = file }, out _);
        AddIssue(conn, tx, outcome.BatchId, sourceId, "FILE_IMPORT_FAILED", "ERROR", message);
        UpdateSourceStatus(conn, tx, sourceId, "failed");
        BumpBatch(conn, tx, outcome.BatchId, failed: true);
        tx.Commit();
    }

    private static int PrepareBatch(SqlConnection conn, ImportOptions options)
    {
        if (options.BatchId is { } existing)
        {
            using var check = conn.CreateCommand();
            check.CommandText = "SELECT COUNT(*) FROM import.MediaImportBatch WHERE batch_id = @b";
            check.Parameters.Add("@b", SqlDbType.Int).Value = existing;
            if ((int)check.ExecuteScalar()! == 0)
                throw new InvalidOperationException($"batch_id {existing} does not exist");

            using var tx = conn.BeginTransaction();
            Exec(conn, tx, "DELETE FROM import.MediaImportIssue WHERE batch_id = @b", ("@b", existing));
            Exec(conn, tx, "DELETE FROM import.MediaDatasetLoad WHERE batch_id = @b", ("@b", existing));
            // Sources and staged raw rows are kept: UpsertSource refreshes them per file and reuses
            // raw rows whose SHA-256 is unchanged, which keeps resume cheap on slow volumes.

            using var reset = conn.CreateCommand();
            reset.Transaction = tx;
            reset.CommandTimeout = 600;
            reset.CommandText = @"
UPDATE import.MediaImportBatch
SET status='running', completed_at=NULL, started_at=SYSUTCDATETIME(),
    expected_files=0, processed_files=0, failed_files=0, source_root=@root, tool_version=@ver, notes=@notes
WHERE batch_id=@b;";
            reset.Parameters.Add("@root", SqlDbType.NVarChar, 400).Value = options.Root;
            reset.Parameters.Add("@ver", SqlDbType.VarChar, 32).Value = options.ToolVersion;
            reset.Parameters.Add("@notes", SqlDbType.NVarChar, 2000).Value = "resume";
            reset.Parameters.Add("@b", SqlDbType.Int).Value = existing;
            reset.ExecuteNonQuery();
            tx.Commit();
            return existing;
        }

        using var cmd = conn.CreateCommand();
        cmd.CommandText = @"
INSERT INTO import.MediaImportBatch
    (source_root, tool_version, status, expected_files, processed_files, failed_files, notes)
OUTPUT INSERTED.batch_id
VALUES (@root, @ver, 'running', @n, 0, 0, @notes);";
        cmd.Parameters.Add("@root", SqlDbType.NVarChar, 400).Value = options.Root;
        cmd.Parameters.Add("@ver", SqlDbType.VarChar, 32).Value = options.ToolVersion;
        cmd.Parameters.Add("@n", SqlDbType.Int).Value = 0;
        cmd.Parameters.Add("@notes", SqlDbType.NVarChar, 2000).Value =
            (object?)("MediaImporter " + options.ToolVersion) ?? DBNull.Value;
        return (int)cmd.ExecuteScalar()!;
    }

    private static void InsertDatasetLoads(SqlConnection conn, int batchId, List<FamilyPlan> families)
    {
        using var tx = conn.BeginTransaction();
        var order = 0;
        foreach (var family in families)
        {
            order++;
            using var cmd = conn.CreateCommand();
            cmd.Transaction = tx;
            cmd.CommandText = @"
INSERT INTO import.MediaDatasetLoad (batch_id, dataset_name, stage_order, status)
VALUES (@b, @d, @o, 'pending');";
            cmd.Parameters.Add("@b", SqlDbType.Int).Value = batchId;
            cmd.Parameters.Add("@d", SqlDbType.VarChar, 64).Value = family.FamilyKey;
            cmd.Parameters.Add("@o", SqlDbType.SmallInt).Value = (short)order;
            cmd.ExecuteNonQuery();
        }
        tx.Commit();
    }

    private static void SetDatasetRunning(SqlConnection conn, int batchId, string dataset)
    {
        using var cmd = conn.CreateCommand();
        cmd.CommandText = @"UPDATE import.MediaDatasetLoad
SET status='running', started_at=SYSUTCDATETIME()
WHERE batch_id=@b AND dataset_name=@d;";
        cmd.Parameters.Add("@b", SqlDbType.Int).Value = batchId;
        cmd.Parameters.Add("@d", SqlDbType.VarChar, 64).Value = dataset;
        cmd.ExecuteNonQuery();
    }

    private static void SetDatasetCompleted(SqlConnection conn, int batchId, string dataset, string status,
                                            int read, int loaded, int rejected)
    {
        using var cmd = conn.CreateCommand();
        cmd.CommandText = @"UPDATE import.MediaDatasetLoad
SET status=@s, rows_read=@r, rows_loaded=@l, rows_rejected=@x, completed_at=SYSUTCDATETIME()
WHERE batch_id=@b AND dataset_name=@d;";
        cmd.Parameters.Add("@s", SqlDbType.VarChar, 12).Value = status;
        cmd.Parameters.Add("@r", SqlDbType.Int).Value = read;
        cmd.Parameters.Add("@l", SqlDbType.Int).Value = loaded;
        cmd.Parameters.Add("@x", SqlDbType.Int).Value = rejected;
        cmd.Parameters.Add("@b", SqlDbType.Int).Value = batchId;
        cmd.Parameters.Add("@d", SqlDbType.VarChar, 64).Value = dataset;
        cmd.ExecuteNonQuery();
    }

    private sealed record PriorSource(string Sha256, int DataRows);

    private static Dictionary<string, PriorSource> LoadLoadedSources(SqlConnection conn, int batchId)
    {
        var result = new Dictionary<string, PriorSource>(StringComparer.OrdinalIgnoreCase);
        using var cmd = conn.CreateCommand();
        cmd.CommandText = @"
SELECT relative_path, sha256, data_rows FROM import.MediaImportSource
WHERE batch_id = @b AND status = 'loaded';";
        cmd.Parameters.Add("@b", SqlDbType.Int).Value = batchId;
        using var reader = cmd.ExecuteReader();
        while (reader.Read())
            result[reader.GetString(0)] = new PriorSource(reader.GetString(1), reader.GetInt32(2));
        return result;
    }

    private static int UpsertSource(SqlConnection conn, SqlTransaction tx, int batchId, FileRecord file,
                                    ParsedFile parsed, out bool reuseRawRows)
    {
        reuseRawRows = false;
        int? existingId = null;
        var sameSha = false;
        using (var find = conn.CreateCommand())
        {
            find.Transaction = tx;
            find.CommandText = @"
SELECT source_id, sha256 FROM import.MediaImportSource
WHERE batch_id = @b AND relative_path = @path;";
            find.Parameters.Add("@b", SqlDbType.Int).Value = batchId;
            find.Parameters.Add("@path", SqlDbType.NVarChar, 400).Value = file.FileName;
            using var reader = find.ExecuteReader();
            if (reader.Read())
            {
                existingId = reader.GetInt32(0);
                sameSha = string.Equals(reader.GetString(1), file.Sha256, StringComparison.OrdinalIgnoreCase);
            }
        }

        if (existingId is { } id)
        {
            using (var clear = conn.CreateCommand())
            {
                clear.Transaction = tx;
                clear.CommandText = "DELETE FROM import.MediaImportIssue WHERE source_id = @id;";
                clear.Parameters.Add("@id", SqlDbType.Int).Value = id;
                clear.ExecuteNonQuery();
            }
            using var update = conn.CreateCommand();
            update.Transaction = tx;
            update.CommandText = @"
UPDATE import.MediaImportSource
SET encoding=@enc, byte_size=@size, sha256=@sha, physical_lines=@lines, data_rows=@rows,
    column_count_min=@min, column_count_max=@max, is_index=@idx, status='pending', loaded_at=NULL
WHERE source_id=@id;";
            AddSourceParameters(update, file, parsed);
            update.Parameters.Add("@id", SqlDbType.Int).Value = id;
            update.ExecuteNonQuery();
            reuseRawRows = sameSha;
            return id;
        }

        using var cmd = conn.CreateCommand();
        cmd.Transaction = tx;
        cmd.CommandText = @"
INSERT INTO import.MediaImportSource
    (batch_id, relative_path, file_name, encoding, byte_size, sha256, physical_lines, data_rows,
     column_count_min, column_count_max, is_index, status)
OUTPUT INSERTED.source_id
VALUES (@b, @path, @name, @enc, @size, @sha, @lines, @rows, @min, @max, @idx, 'pending');";
        cmd.Parameters.Add("@b", SqlDbType.Int).Value = batchId;
        AddSourceParameters(cmd, file, parsed);
        return (int)cmd.ExecuteScalar()!;
    }

    private static void AddSourceParameters(SqlCommand cmd, FileRecord file, ParsedFile parsed)
    {
        cmd.Parameters.Add("@path", SqlDbType.NVarChar, 400).Value = file.FileName;
        cmd.Parameters.Add("@name", SqlDbType.NVarChar, 260).Value = file.FileName;
        cmd.Parameters.Add("@enc", SqlDbType.VarChar, 16).Value = file.Encoding;
        cmd.Parameters.Add("@size", SqlDbType.BigInt).Value = file.ByteSize;
        cmd.Parameters.Add("@sha", SqlDbType.Char, 64).Value = file.Sha256;
        cmd.Parameters.Add("@lines", SqlDbType.Int).Value = file.PhysicalLines;
        cmd.Parameters.Add("@rows", SqlDbType.Int).Value = file.DataRows;
        cmd.Parameters.Add("@min", SqlDbType.SmallInt).Value = (short)file.FieldCountMin;
        cmd.Parameters.Add("@max", SqlDbType.SmallInt).Value = (short)file.FieldCountMax;
        cmd.Parameters.Add("@idx", SqlDbType.Bit).Value = file.IsIndexShape;
    }

    private static int CountRawRows(SqlConnection conn, SqlTransaction tx, int sourceId)
    {
        using var cmd = conn.CreateCommand();
        cmd.Transaction = tx;
        cmd.CommandText = "SELECT COUNT(*) FROM import.MediaRawRow WHERE source_id = @id;";
        cmd.Parameters.Add("@id", SqlDbType.Int).Value = sourceId;
        return (int)cmd.ExecuteScalar()!;
    }

    private static void DeleteRawRows(SqlConnection conn, SqlTransaction tx, int sourceId)
    {
        using var cmd = conn.CreateCommand();
        cmd.Transaction = tx;
        cmd.CommandTimeout = 300;
        cmd.CommandText = "DELETE FROM import.MediaRawRow WHERE source_id = @id;";
        cmd.Parameters.Add("@id", SqlDbType.Int).Value = sourceId;
        cmd.ExecuteNonQuery();
    }

    private static void UpdateSourceStatus(SqlConnection conn, SqlTransaction tx, int sourceId, string status,
                                           ParsedFile? parsed = null)
    {
        using var cmd = conn.CreateCommand();
        cmd.Transaction = tx;
        cmd.CommandText = @"
UPDATE import.MediaImportSource
SET status=@s,
    physical_lines=COALESCE(@lines, physical_lines),
    data_rows=COALESCE(@rows, data_rows),
    loaded_at=SYSUTCDATETIME()
WHERE source_id=@id;";
        cmd.Parameters.Add("@s", SqlDbType.VarChar, 12).Value = status;
        cmd.Parameters.Add("@lines", SqlDbType.Int).Value =
            parsed is null ? DBNull.Value : parsed.Record.PhysicalLines;
        cmd.Parameters.Add("@rows", SqlDbType.Int).Value =
            parsed is null ? DBNull.Value : parsed.Record.DataRows;
        cmd.Parameters.Add("@id", SqlDbType.Int).Value = sourceId;
        cmd.ExecuteNonQuery();
    }

    private static void BumpBatch(SqlConnection conn, SqlTransaction tx, int batchId, bool failed)
    {
        using var cmd = conn.CreateCommand();
        cmd.Transaction = tx;
        cmd.CommandText = @"UPDATE import.MediaImportBatch
SET processed_files = processed_files + 1,
    failed_files = failed_files + @f
WHERE batch_id=@b;";
        cmd.Parameters.Add("@f", SqlDbType.Int).Value = failed ? 1 : 0;
        cmd.Parameters.Add("@b", SqlDbType.Int).Value = batchId;
        cmd.ExecuteNonQuery();
    }

    private static void AddIssue(SqlConnection conn, SqlTransaction tx, int batchId, int? sourceId,
                                 string code, string severity, string detail)
    {
        using var cmd = conn.CreateCommand();
        cmd.Transaction = tx;
        cmd.CommandText = @"
INSERT INTO import.MediaImportIssue (batch_id, source_id, issue_code, severity, detail)
VALUES (@b, @s, @c, @v, @d);";
        cmd.Parameters.Add("@b", SqlDbType.Int).Value = batchId;
        cmd.Parameters.Add("@s", SqlDbType.Int).Value = sourceId is null ? DBNull.Value : sourceId.Value;
        cmd.Parameters.Add("@c", SqlDbType.VarChar, 40).Value = code;
        cmd.Parameters.Add("@v", SqlDbType.VarChar, 8).Value = severity;
        cmd.Parameters.Add("@d", SqlDbType.NVarChar, 1000).Value =
            detail.Length > 1000 ? detail[..1000] : detail;
        cmd.ExecuteNonQuery();
    }

    private static void DeleteTypedRows(SqlConnection conn, SqlTransaction tx, FamilyPlan family, string fileName)
    {
        using var cmd = conn.CreateCommand();
        cmd.Transaction = tx;
        cmd.CommandTimeout = 300;
        cmd.CommandText = $"DELETE FROM [media_src].{DdlWriter.Quote(family.TableName)} WHERE [source_file] = @f;";
        cmd.Parameters.Add("@f", SqlDbType.NVarChar, 260).Value = fileName;
        cmd.ExecuteNonQuery();
    }

    private static long StageRawRows(SqlConnection conn, SqlTransaction tx, int sourceId, ParsedFile parsed)
    {
        var table = new DataTable();
        table.Columns.Add("source_id", typeof(int));
        table.Columns.Add("line_no", typeof(int));
        table.Columns.Add("field_count", typeof(short));
        table.Columns.Add("raw_text", typeof(string));
        table.Columns.Add("raw_sha256", typeof(string));

        foreach (var row in parsed.Rows)
        {
            var raw = row.RawText;
            var hash = Convert.ToHexString(SHA256.HashData(Encoding.UTF8.GetBytes(raw))).ToLowerInvariant();
            table.Rows.Add(sourceId, row.LineNo, (short)row.Fields.Length, raw, hash);
        }

        using var bulk = new SqlBulkCopy(conn, SqlBulkCopyOptions.TableLock | SqlBulkCopyOptions.CheckConstraints, tx)
        {
            DestinationTableName = "[import].[MediaRawRow]",
            BatchSize = 5000,
            BulkCopyTimeout = 900,
        };
        bulk.ColumnMappings.Add("source_id", "source_id");
        bulk.ColumnMappings.Add("line_no", "line_no");
        bulk.ColumnMappings.Add("field_count", "field_count");
        bulk.ColumnMappings.Add("raw_text", "raw_text");
        bulk.ColumnMappings.Add("raw_sha256", "raw_sha256");
        bulk.WriteToServer(table);
        return table.Rows.Count;
    }

    private static int BulkLoadTyped(SqlConnection conn, SqlTransaction tx, FamilyPlan family,
                                     FileRecord file, ParsedFile parsed, int batchId)
    {
        var table = new DataTable();
        foreach (var column in family.Columns.OrderBy(c => c.Ordinal))
            table.Columns.Add(column.Name, ClrType(column.Kind));

        table.Columns.Add("source_file", typeof(string));
        table.Columns.Add("source_sha256", typeof(string));
        table.Columns.Add("source_line", typeof(int));
        table.Columns.Add("source_encoding", typeof(string));
        table.Columns.Add("is_index_file", typeof(bool));
        table.Columns.Add("import_batch_id", typeof(int));

        foreach (var row in parsed.Rows)
        {
            var values = new object?[table.Columns.Count];
            for (var i = 0; i < family.Columns.Count; i++)
            {
                var column = family.Columns[i];
                values[i] = i < row.Fields.Length
                    ? ConvertValue(row.Fields[i], column)
                    : DBNull.Value;
            }
            var offset = family.Columns.Count;
            values[offset] = file.FileName;
            values[offset + 1] = file.Sha256;
            values[offset + 2] = row.LineNo;
            values[offset + 3] = file.Encoding;
            values[offset + 4] = file.IsIndexShape;
            values[offset + 5] = batchId;
            table.Rows.Add(values);
        }

        using var bulk = new SqlBulkCopy(conn, SqlBulkCopyOptions.TableLock | SqlBulkCopyOptions.CheckConstraints, tx)
        {
            DestinationTableName = $"[media_src].{DdlWriter.Quote(family.TableName)}",
            BatchSize = 5000,
            BulkCopyTimeout = 900,
        };
        foreach (DataColumn column in table.Columns)
            bulk.ColumnMappings.Add(column.ColumnName, column.ColumnName);
        bulk.WriteToServer(table);
        return table.Rows.Count;
    }

    private static Type ClrType(ColumnKind kind) => kind switch
    {
        ColumnKind.Integer => typeof(long),
        ColumnKind.Decimal => typeof(decimal),
        _ => typeof(string),
    };

    internal static object ConvertValue(string value, ColumnStats column)
    {
        if (value.Length == 0)
            return DBNull.Value;
        return column.Kind switch
        {
            ColumnKind.Integer => long.Parse(value, NumberStyles.AllowLeadingSign, CultureInfo.InvariantCulture),
            ColumnKind.Decimal => decimal.Parse(value,
                NumberStyles.AllowLeadingSign | NumberStyles.AllowDecimalPoint | NumberStyles.AllowExponent,
                CultureInfo.InvariantCulture),
            _ => value,
        };
    }

    private static void ValidateTargetSchema(SqlConnection conn, ProfileResult profile)
    {
        using (var check = conn.CreateCommand())
        {
            check.CommandText = @"
SELECT COUNT(*) FROM sys.tables t
JOIN sys.schemas s ON s.schema_id = t.schema_id
WHERE s.name = 'media_src' AND t.name = 'FamilyTable';";
            if ((int)check.ExecuteScalar()! == 0)
                throw new InvalidOperationException(
                    "media_src schema is missing. Apply sql/SRO_SHARED/V007__media_source_tables.sql first.");
        }

        var actualTables = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        using (var cmd = conn.CreateCommand())
        {
            cmd.CommandText = @"
SELECT t.name FROM sys.tables t
JOIN sys.schemas s ON s.schema_id = t.schema_id
WHERE s.name = 'media_src';";
            using var reader = cmd.ExecuteReader();
            while (reader.Read())
                actualTables.Add(reader.GetString(0));
        }

        var columns = new Dictionary<string, List<(string Name, string Signature)>>(StringComparer.OrdinalIgnoreCase);
        using (var cmd = conn.CreateCommand())
        {
            cmd.CommandText = @"
SELECT t.name, c.name, ty.name, c.max_length, c.precision, c.scale
FROM sys.columns c
JOIN sys.tables t ON t.object_id = c.object_id
JOIN sys.schemas s ON s.schema_id = t.schema_id
JOIN sys.types ty ON ty.user_type_id = c.user_type_id
WHERE s.name = 'media_src' AND t.name NOT IN ('FamilyTable', 'SourceColumn');";
            using var reader = cmd.ExecuteReader();
            while (reader.Read())
            {
                var table = reader.GetString(0);
                var name = reader.GetString(1);
                var type = reader.GetString(2);
                var maxLength = reader.GetInt16(3);
                var precision = reader.GetByte(4);
                var scale = reader.GetByte(5);
                if (!columns.TryGetValue(table, out var list))
                {
                    list = new List<(string, string)>();
                    columns[table] = list;
                }
                list.Add((name, Signature(type, maxLength, precision, scale)));
            }
        }

        foreach (var family in profile.Families.Values.Where(f => f.HasTable))
        {
            if (!actualTables.Contains(family.TableName))
                throw new InvalidOperationException(
                    $"media_src.{family.TableName} is missing. Regenerate V007 with 'profile' and apply it.");

            var actual = columns[family.TableName];
            var expectedCount = family.Columns.Count + 1 + ProvenanceNames.Length;
            if (actual.Count != expectedCount)
                throw new InvalidOperationException(
                    $"media_src.{family.TableName} has {actual.Count} columns, expected {expectedCount}. Schema is stale.");

            for (var i = 0; i < family.Columns.Count; i++)
            {
                var expected = family.Columns.OrderBy(c => c.Ordinal).ElementAt(i);
                var match = actual.FirstOrDefault(a => string.Equals(a.Name, expected.Name, StringComparison.OrdinalIgnoreCase));
                if (match.Name is null)
                    throw new InvalidOperationException(
                        $"media_src.{family.TableName} is missing column {expected.Name}.");
                var expectedSig = expected.SqlType switch
                {
                    "BIGINT" => "bigint",
                    var s when s.StartsWith("DECIMAL(38,", StringComparison.Ordinal) =>
                        "decimal:" + s[11..^1],
                    var s when s.StartsWith("NVARCHAR(MAX)", StringComparison.Ordinal) => "nvarchar:-1",
                    var s when s.StartsWith("NVARCHAR(", StringComparison.Ordinal) =>
                        "nvarchar:" + s[9..^1],
                    _ => expected.SqlType.ToLowerInvariant(),
                };
                if (!string.Equals(match.Signature, expectedSig, StringComparison.OrdinalIgnoreCase))
                    throw new InvalidOperationException(
                        $"media_src.{family.TableName}.{expected.Name} is {match.Signature}, expected {expectedSig}. Regenerate V007.");
            }
        }
    }

    private static string Signature(string type, short maxLength, byte precision, byte scale) => type switch
    {
        "bigint" => "bigint",
        "decimal" => $"decimal:{scale}",
        "nvarchar" => "nvarchar:" + (maxLength == -1 ? "-1" : (maxLength / 2).ToString(CultureInfo.InvariantCulture)),
        _ => type.ToLowerInvariant(),
    };

    private static void WriteFamilyMetadata(SqlConnection conn, int batchId, ProfileResult profile)
    {
        using var tx = conn.BeginTransaction();
        Exec(conn, tx, "DELETE FROM media_src.SourceColumn;");
        Exec(conn, tx, "DELETE FROM media_src.FamilyTable;");

        using (var cmd = conn.CreateCommand())
        {
            cmd.Transaction = tx;
            cmd.CommandText = @"
INSERT INTO media_src.FamilyTable
    (family_key, table_name, column_count, file_count, row_count, index_row_count, notes)
VALUES (@k, @t, @c, @f, @r, @i, @n);";
            var p = cmd.Parameters;
            p.Add("@k", SqlDbType.VarChar, 64);
            p.Add("@t", SqlDbType.NVarChar, 128);
            p.Add("@c", SqlDbType.SmallInt);
            p.Add("@f", SqlDbType.Int);
            p.Add("@r", SqlDbType.BigInt);
            p.Add("@i", SqlDbType.BigInt);
            p.Add("@n", SqlDbType.NVarChar, 400);
            foreach (var family in profile.Families.Values)
            {
                p["@k"].Value = family.FamilyKey;
                p["@t"].Value = family.HasTable ? family.TableName : DBNull.Value;
                p["@c"].Value = (short)family.Columns.Count;
                p["@f"].Value = family.Files.Count;
                p["@r"].Value = family.RowCount;
                p["@i"].Value = family.IndexRowCount;
                p["@n"].Value = family.HasTable ? DBNull.Value : "no typed table: zero source rows";
                cmd.ExecuteNonQuery();
            }
        }

        using (var cmd = conn.CreateCommand())
        {
            cmd.Transaction = tx;
            cmd.CommandText = @"
INSERT INTO media_src.SourceColumn
    (family_key, ordinal, column_name, sql_type, semantic_role, null_count, value_count, max_length, sample_value)
VALUES (@k, @o, @n, @t, @r, @nc, @vc, @ml, @s);";
            var p = cmd.Parameters;
            p.Add("@k", SqlDbType.VarChar, 64);
            p.Add("@o", SqlDbType.SmallInt);
            p.Add("@n", SqlDbType.NVarChar, 128);
            p.Add("@t", SqlDbType.VarChar, 32);
            p.Add("@r", SqlDbType.VarChar, 64);
            p.Add("@nc", SqlDbType.BigInt);
            p.Add("@vc", SqlDbType.BigInt);
            p.Add("@ml", SqlDbType.Int);
            p.Add("@s", SqlDbType.NVarChar, 400);
            foreach (var family in profile.Families.Values)
            {
                foreach (var column in family.Columns.OrderBy(c => c.Ordinal))
                {
                    p["@k"].Value = family.FamilyKey;
                    p["@o"].Value = (short)column.Ordinal;
                    p["@n"].Value = column.Name;
                    p["@t"].Value = column.SqlType;
                    p["@r"].Value = (object?)column.Role ?? DBNull.Value;
                    p["@nc"].Value = column.NullCount;
                    p["@vc"].Value = column.ValueCount;
                    p["@ml"].Value = column.MaxLength;
                    p["@s"].Value = column.Sample is { Length: > 0 } sample
                        ? (sample.Length > 400 ? sample[..400] : sample)
                        : DBNull.Value;
                    cmd.ExecuteNonQuery();
                }
            }
        }

        tx.Commit();
    }

    private static void CompleteBatch(SqlConnection conn, ImportOptions options, ImportOutcome outcome, bool aborted)
    {
        using var cmd = conn.CreateCommand();
        cmd.CommandText = @"
UPDATE import.MediaImportBatch
SET status=@s, completed_at=SYSUTCDATETIME(),
    expected_files=@n, processed_files=@p, failed_files=@f, notes=@notes
WHERE batch_id=@b;";
        cmd.Parameters.Add("@s", SqlDbType.VarChar, 12).Value =
            aborted || outcome.ErrorIssues > 0 ? "failed" : "completed";
        cmd.Parameters.Add("@n", SqlDbType.Int).Value = outcome.DiscoveredFiles;
        cmd.Parameters.Add("@p", SqlDbType.Int).Value = outcome.Files.Count;
        cmd.Parameters.Add("@f", SqlDbType.Int).Value = outcome.FailedFiles;
        cmd.Parameters.Add("@notes", SqlDbType.NVarChar, 2000).Value =
            $"loaded={outcome.LoadedFiles}; skipped={outcome.SkippedFiles}; failed={outcome.FailedFiles}; " +
            $"raw_rows={outcome.RawRows}; typed_rows={outcome.TypedRows}; error_issues={outcome.ErrorIssues}";
        cmd.Parameters.Add("@b", SqlDbType.Int).Value = outcome.BatchId;
        cmd.ExecuteNonQuery();
    }

    private static void Exec(SqlConnection conn, SqlTransaction tx, string sql, params (string Name, int Value)[] args)
    {
        using var cmd = conn.CreateCommand();
        cmd.Transaction = tx;
        cmd.CommandTimeout = 600;
        cmd.CommandText = sql;
        foreach (var (name, value) in args)
            cmd.Parameters.Add(name, SqlDbType.Int).Value = value;
        cmd.ExecuteNonQuery();
    }
}
