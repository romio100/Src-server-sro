using System.Data;
using System.Globalization;
using System.Text;
using Microsoft.Data.SqlClient;

namespace Isro.MediaImporter;

internal sealed class VerifyOptions
{
    public required string ConnectionString { get; init; }
    public required string EvidenceDir { get; init; }
    public int? BatchId { get; init; }
}

internal sealed class VerifyResult
{
    public int BatchId { get; set; }
    public string BatchStatus { get; set; } = string.Empty;
    public long SourceRows { get; set; }
    public long DatabaseRows { get; set; }
    public long SourceFiles { get; set; }
    public long MatchedFiles { get; set; }
    public long MismatchedFiles { get; set; }
    public int ErrorIssues { get; set; }
    public int WarningIssues { get; set; }
    public int InfoIssues { get; set; }
    public int TableCount { get; set; }
    public int ColumnCount { get; set; }
    public long FamilyRows { get; set; }
    public List<string> Failures { get; } = new();
    public bool Passed => Failures.Count == 0;
}

internal static class Verifier
{
    public static VerifyResult Run(VerifyOptions options, ProfileResult profile, Action<string>? log = null)
    {
        var result = new VerifyResult();
        Directory.CreateDirectory(options.EvidenceDir);

        using var conn = new SqlConnection(options.ConnectionString);
        conn.Open();

        result.BatchId = options.BatchId ?? LatestBatch(conn);
        result.BatchStatus = ScalarString(conn,
            "SELECT status FROM import.MediaImportBatch WHERE batch_id=@b",
            result.BatchId) ?? "unknown";
        log?.Invoke($"verifying batch {result.BatchId} ({result.BatchStatus})");

        var sources = LoadSources(conn, result.BatchId);
        result.SourceFiles = sources.Count;
        result.SourceRows = sources.Values.Sum(s => (long)s.DataRows);

        var reconciliation = new List<string[]>
        {
            new[] { "family", "file", "encoding", "source_sha256", "source_rows", "db_rows", "is_index", "source_status", "match" },
        };
        var familyCounts = new List<string[]>
        {
            new[] { "family", "table", "db_rows", "index_rows", "non_index_rows", "source_rows", "match" },
        };

        foreach (var family in profile.Families.Values.OrderBy(f => f.FamilyKey, StringComparer.Ordinal))
        {
            var expected = family.Files.Sum(f => (long)f.DataRows);
            if (!family.HasTable)
            {
                foreach (var file in family.Files)
                {
                    var sourceRows = sources.TryGetValue(file.FileName, out var s) ? s.DataRows : 0;
                    if (sourceRows != 0)
                    {
                        result.MismatchedFiles++;
                        result.Failures.Add($"{family.FamilyKey}/{file.FileName}: {sourceRows} source rows but no destination table");
                    }
                    else
                    {
                        result.MatchedFiles++;
                    }
                }
                familyCounts.Add(new[] { family.FamilyKey, "", "0", "0", "0", expected.ToString(CultureInfo.InvariantCulture), "n/a" });
                continue;
            }

            var table = DdlWriter.Quote(family.TableName);
            var dbRows = ScalarLong(conn,
                $"SELECT COUNT_BIG(*) FROM [media_src].{table} WHERE import_batch_id=@b", result.BatchId);
            var indexRows = ScalarLong(conn,
                $"SELECT COUNT_BIG(*) FROM [media_src].{table} WHERE import_batch_id=@b AND is_index_file=1", result.BatchId);
            var nonIndexRows = dbRows - indexRows;
            result.DatabaseRows += dbRows;

            var perFile = new Dictionary<string, long>(StringComparer.OrdinalIgnoreCase);
            using (var cmd = conn.CreateCommand())
            {
                cmd.CommandTimeout = 600;
                cmd.CommandText = $@"
SELECT source_file, COUNT_BIG(*) FROM [media_src].{table}
WHERE import_batch_id=@b
GROUP BY source_file;";
                cmd.Parameters.Add("@b", SqlDbType.Int).Value = result.BatchId;
                using var reader = cmd.ExecuteReader();
                while (reader.Read())
                    perFile[reader.GetString(0)] = reader.GetInt64(1);
            }

            foreach (var file in family.Files.OrderBy(f => f.FileName, StringComparer.OrdinalIgnoreCase))
            {
                sources.TryGetValue(file.FileName, out var source);
                var sourceRows = source?.DataRows ?? 0;
                perFile.TryGetValue(file.FileName, out var actualRows);
                var match = sourceRows == actualRows;
                if (match) result.MatchedFiles++;
                else
                {
                    result.MismatchedFiles++;
                    result.Failures.Add($"{family.FamilyKey}/{file.FileName}: source={sourceRows} db={actualRows}");
                }
                reconciliation.Add(new[]
                {
                    family.FamilyKey,
                    file.FileName,
                    source?.Encoding ?? file.Encoding,
                    source?.Sha256 ?? file.Sha256,
                    sourceRows.ToString(CultureInfo.InvariantCulture),
                    actualRows.ToString(CultureInfo.InvariantCulture),
                    file.IsIndexShape ? "1" : "0",
                    source?.Status ?? "missing",
                    match ? "OK" : "MISMATCH",
                });
            }

            var familyMatch = expected == dbRows;
            if (!familyMatch)
                result.Failures.Add($"family {family.FamilyKey}: source={expected} db={dbRows}");
            familyCounts.Add(new[]
            {
                family.FamilyKey,
                family.TableName,
                dbRows.ToString(CultureInfo.InvariantCulture),
                indexRows.ToString(CultureInfo.InvariantCulture),
                nonIndexRows.ToString(CultureInfo.InvariantCulture),
                expected.ToString(CultureInfo.InvariantCulture),
                familyMatch ? "OK" : "MISMATCH",
            });
        }

        if (result.SourceRows != result.DatabaseRows)
            result.Failures.Add($"global row total: source={result.SourceRows} db={result.DatabaseRows}");

        var issueCounts = Query(conn, @"
SELECT severity, COUNT(*) FROM import.MediaImportIssue WHERE batch_id=@b GROUP BY severity;", result.BatchId);
        foreach (var row in issueCounts)
        {
            var severity = row[0];
            var count = int.Parse(row[1], CultureInfo.InvariantCulture);
            if (severity == "ERROR") result.ErrorIssues = count;
            else if (severity == "WARNING") result.WarningIssues = count;
            else result.InfoIssues = count;
        }
        if (result.ErrorIssues > 0)
            result.Failures.Add($"{result.ErrorIssues} ERROR issue(s) recorded");

        var issueSummary = Query(conn, @"
SELECT issue_code, severity, COUNT(*) FROM import.MediaImportIssue
WHERE batch_id=@b GROUP BY issue_code, severity ORDER BY severity, issue_code;", result.BatchId);

        var encodingSummary = Query(conn, @"
SELECT encoding, status, COUNT(*) FROM import.MediaImportSource
WHERE batch_id=@b GROUP BY encoding, status ORDER BY encoding, status;", result.BatchId);

        result.TableCount = int.Parse(ScalarString(conn, @"
SELECT COUNT(*) FROM sys.tables t JOIN sys.schemas s ON s.schema_id=t.schema_id
WHERE s.name='media_src'", null) ?? "0", CultureInfo.InvariantCulture);
        result.ColumnCount = int.Parse(ScalarString(conn, @"
SELECT COUNT(*) FROM sys.columns c JOIN sys.tables t ON t.object_id=c.object_id
JOIN sys.schemas s ON s.schema_id=t.schema_id WHERE s.name='media_src'", null) ?? "0", CultureInfo.InvariantCulture);
        result.FamilyRows = ScalarLong(conn, "SELECT COUNT_BIG(*) FROM media_src.FamilyTable", null);

        var catalog = Query(conn, @"
SELECT s.name AS schema_name, t.name AS table_name, SUM(p.rows) AS row_count,
       (SELECT COUNT(*) FROM sys.columns c WHERE c.object_id = t.object_id) AS column_count
FROM sys.tables t
JOIN sys.schemas s ON s.schema_id = t.schema_id
LEFT JOIN sys.partitions p ON p.object_id = t.object_id AND p.index_id IN (0,1)
WHERE s.name = 'media_src'
GROUP BY s.name, t.name, t.object_id
ORDER BY row_count DESC, t.name;", null);

        var duplicates = new List<string[]>
        {
            new[] { "family", "key_column", "duplicate_keys", "rows_in_duplicate_keys", "conflicting_keys" },
        };
        foreach (var family in profile.Families.Values)
        {
            if (!family.HasTable)
                continue;
            foreach (var role in new[] { "item_id", "def_id", "skill_id", "region_id" })
            {
                var column = family.ColumnByRole(role);
                if (column is null) continue;
                var table = DdlWriter.Quote(family.TableName);
                var col = DdlWriter.Quote(column.Name);
                var dup = Query(conn, $@"
SELECT COUNT(*), COALESCE(SUM(cnt), 0) FROM (
    SELECT {col}, COUNT(*) AS cnt FROM [media_src].{table}
    WHERE import_batch_id=@b AND is_index_file=0 AND {col} IS NOT NULL
    GROUP BY {col} HAVING COUNT(*) > 1) x;", result.BatchId);
                var conflicting = "0";
                if (role == "region_id" && family.ColumnByRole("region_code") is { } codeColumn)
                {
                    conflicting = ScalarString(conn, $@"
SELECT COUNT(*) FROM (
    SELECT {col} FROM [media_src].{table}
    WHERE import_batch_id=@b AND is_index_file=0 AND {col} IS NOT NULL
    GROUP BY {col} HAVING COUNT(DISTINCT {DdlWriter.Quote(codeColumn.Name)}) > 1) x;", result.BatchId) ?? "0";
                }
                if (dup.Count > 0)
                {
                    duplicates.Add(new[]
                    {
                        family.FamilyKey, column.Name, dup[0][0], dup[0][1], conflicting,
                    });
                }
            }
        }

        var crossSkill = Query(conn, @"
SELECT COUNT(*) FROM (
    SELECT skill_id FROM (
        SELECT skill_id FROM [media_src].[skilldata] WHERE import_batch_id=@b AND is_index_file=0
        UNION ALL
        SELECT skill_id FROM [media_src].[skilldata_r] WHERE import_batch_id=@b AND is_index_file=0
    ) u WHERE skill_id IS NOT NULL GROUP BY skill_id HAVING COUNT(*) > 1) x;", result.BatchId);

        var samples = BuildSamples(conn, result.BatchId, profile);

        WriteEvidence(options.EvidenceDir, result, reconciliation, familyCounts, issueSummary,
                      encodingSummary, catalog, duplicates, crossSkill, samples);

        log?.Invoke($"verification {(result.Passed ? "PASSED" : "FAILED")}: source={result.SourceRows} db={result.DatabaseRows}");
        return result;
    }

    private sealed class SourceInfo
    {
        public required string FileName { get; init; }
        public required string Encoding { get; init; }
        public required string Sha256 { get; init; }
        public required int DataRows { get; init; }
        public required bool IsIndex { get; init; }
        public required string Status { get; init; }
    }

    private static Dictionary<string, SourceInfo> LoadSources(SqlConnection conn, int batchId)
    {
        var result = new Dictionary<string, SourceInfo>(StringComparer.OrdinalIgnoreCase);
        using var cmd = conn.CreateCommand();
        cmd.CommandTimeout = 600;
        cmd.CommandText = @"
SELECT file_name, encoding, sha256, data_rows, is_index, status
FROM import.MediaImportSource WHERE batch_id=@b;";
        cmd.Parameters.Add("@b", SqlDbType.Int).Value = batchId;
        using var reader = cmd.ExecuteReader();
        while (reader.Read())
        {
            var info = new SourceInfo
            {
                FileName = reader.GetString(0),
                Encoding = reader.GetString(1),
                Sha256 = reader.GetString(2),
                DataRows = reader.GetInt32(3),
                IsIndex = reader.GetBoolean(4),
                Status = reader.GetString(5),
            };
            result[info.FileName] = info;
        }
        return result;
    }

    private static List<string[]> BuildSamples(SqlConnection conn, int batchId, ProfileResult profile)
    {
        var lines = new List<string[]>();
        void Add(string label, string sql)
        {
            var table = SqlTableOf(sql);
            if (table is not null)
            {
                if (!profile.Families.TryGetValue(table, out var plan) || !plan.HasTable)
                    return;
                foreach (var required in RequiredColumns(sql))
                    if (plan.Columns.All(c => !string.Equals(c.Name, required, StringComparison.OrdinalIgnoreCase)))
                        return;
            }
            var rows = Query(conn, sql, batchId, true);
            lines.Add(new[] { label, rows.Count == 0 ? "(no rows)" : string.Join(" | ", rows[0]) });
            for (var i = 1; i < Math.Min(rows.Count, 5); i++)
                lines.Add(new[] { "", string.Join(" | ", rows[i]) });
        }

        Add("items", "SELECT TOP (5) [item_id], [code], [name], [name_key], [model_path] FROM [media_src].[itemdata] WHERE import_batch_id=@b AND is_index_file=0 ORDER BY [item_id];");
        Add("skills", "SELECT TOP (5) [skill_id], [group_id], [code], [name_key] FROM [media_src].[skilldata] WHERE import_batch_id=@b AND is_index_file=0 ORDER BY [skill_id];");
        Add("skills_r", "SELECT TOP (5) [skill_id], [group_id], [code], [name_key] FROM [media_src].[skilldata_r] WHERE import_batch_id=@b AND is_index_file=0 ORDER BY [skill_id];");
        Add("monsters", "SELECT TOP (5) [def_id], [code], [name] FROM [media_src].[characterdata] WHERE import_batch_id=@b AND is_index_file=0 AND [code] LIKE 'MOB[_]%' ORDER BY [def_id];");
        Add("npcs", "SELECT TOP (5) [def_id], [code], [name] FROM [media_src].[characterdata] WHERE import_batch_id=@b AND is_index_file=0 AND [code] LIKE 'COS[_]%' ORDER BY [def_id];");
        Add("npc_placement", "SELECT TOP (5) [region_id], [npc_def_id], [x], [y], [z] FROM [media_src].[npcpos] WHERE import_batch_id=@b ORDER BY [row_id];");
        Add("regions", "SELECT TOP (5) [source_flag], [region_id], [region_code], [region_name] FROM [media_src].[regioncode] WHERE import_batch_id=@b ORDER BY [region_id];");
        Add("localization", "SELECT TOP (5) [c1], [c2], [c3], [c4] FROM [media_src].[textdata_equip&skill] WHERE import_batch_id=@b AND is_index_file=0 ORDER BY [c2];");
        Add("shop_goods", "SELECT TOP (5) [c1], [c2], [c3] FROM [media_src].[refshopgoods] WHERE import_batch_id=@b ORDER BY [row_id];");
        return lines;
    }

    private static string? SqlTableOf(string sql)
    {
        const string marker = "[media_src].[";
        var start = sql.IndexOf(marker, StringComparison.Ordinal);
        if (start < 0) return null;
        start += marker.Length;
        var end = sql.IndexOf(']', start);
        return end < 0 ? null : sql[start..end].ToLowerInvariant();
    }

    private static IEnumerable<string> RequiredColumns(string sql)
    {
        var start = sql.IndexOf("SELECT TOP (5) ", StringComparison.Ordinal);
        if (start < 0) yield break;
        start += "SELECT TOP (5) ".Length;
        var end = sql.IndexOf(" FROM ", start, StringComparison.Ordinal);
        if (end < 0) yield break;
        var list = sql[start..end];
        foreach (var item in list.Split(','))
        {
            var token = item.Trim();
            if (token.StartsWith('[') && token.EndsWith(']'))
                yield return token[1..^1];
        }
    }

    private static int LatestBatch(SqlConnection conn)
    {
        var value = ScalarString(conn, "SELECT MAX(batch_id) FROM import.MediaImportBatch", null);
        return int.Parse(value ?? "0", CultureInfo.InvariantCulture);
    }

    private static string? ScalarString(SqlConnection conn, string sql, int? parameter)
    {
        using var cmd = conn.CreateCommand();
        cmd.CommandTimeout = 600;
        cmd.CommandText = sql;
        if (parameter is { } p)
            cmd.Parameters.Add("@b", SqlDbType.Int).Value = p;
        var value = cmd.ExecuteScalar();
        return value is null or DBNull ? null : Convert.ToString(value, CultureInfo.InvariantCulture);
    }

    private static long ScalarLong(SqlConnection conn, string sql, int? parameter)
    {
        var value = ScalarString(conn, sql, parameter);
        return value is null ? 0 : long.Parse(value, CultureInfo.InvariantCulture);
    }

    private static List<string[]> Query(SqlConnection conn, string sql, int? parameter, bool truncate = false)
    {
        var rows = new List<string[]>();
        using var cmd = conn.CreateCommand();
        cmd.CommandTimeout = 600;
        cmd.CommandText = sql;
        if (parameter is { } p)
            cmd.Parameters.Add("@b", SqlDbType.Int).Value = p;
        using var reader = cmd.ExecuteReader();
        while (reader.Read())
        {
            var values = new string[reader.FieldCount];
            for (var i = 0; i < reader.FieldCount; i++)
            {
                var value = reader.IsDBNull(i) ? "" : Convert.ToString(reader.GetValue(i), CultureInfo.InvariantCulture) ?? "";
                if (truncate && value.Length > 200) value = value[..200];
                values[i] = value.Replace('\t', ' ').Replace('\r', ' ').Replace('\n', ' ');
            }
            rows.Add(values);
        }
        return rows;
    }

    private static void WriteEvidence(string dir, VerifyResult result,
                                      List<string[]> reconciliation, List<string[]> familyCounts,
                                      List<string[]> issues, List<string[]> encodings,
                                      List<string[]> catalog, List<string[]> duplicates,
                                      List<string[]> crossSkill, List<string[]> samples)
    {
        WriteTsv(Path.Combine(dir, "reconciliation.tsv"), reconciliation);
        WriteTsv(Path.Combine(dir, "family_counts.tsv"), familyCounts);
        WriteTsv(Path.Combine(dir, "issues.tsv"), issues);
        WriteTsv(Path.Combine(dir, "encoding_summary.tsv"), encodings);
        WriteTsv(Path.Combine(dir, "catalog_tables.tsv"), catalog);
        WriteTsv(Path.Combine(dir, "duplicates.tsv"), duplicates);

        var sb = new StringBuilder();
        sb.AppendLine("# Media import verification");
        sb.AppendLine();
        sb.AppendLine($"- Batch: {result.BatchId} ({result.BatchStatus})");
        sb.AppendLine($"- Source files: {result.SourceFiles}");
        sb.AppendLine($"- Matched files: {result.MatchedFiles}");
        sb.AppendLine($"- Mismatched files: {result.MismatchedFiles}");
        sb.AppendLine($"- Source rows: {result.SourceRows}");
        sb.AppendLine($"- Database rows (current batch): {result.DatabaseRows}");
        sb.AppendLine($"- media_src tables: {result.TableCount}");
        sb.AppendLine($"- media_src columns: {result.ColumnCount}");
        sb.AppendLine($"- Family metadata rows: {result.FamilyRows}");
        sb.AppendLine($"- Issues: ERROR={result.ErrorIssues}, WARNING={result.WarningIssues}, INFO={result.InfoIssues}");
        sb.AppendLine($"- Cross-family duplicate skill ids (skilldata UNION skilldata_r): {crossSkill[0][0]}");
        sb.AppendLine($"- Result: {(result.Passed ? "PASSED" : "FAILED")}");
        if (result.Failures.Count > 0)
        {
            sb.AppendLine();
            sb.AppendLine("## Failures");
            foreach (var failure in result.Failures.Take(50))
                sb.AppendLine("- " + failure);
        }
        sb.AppendLine();
        sb.AppendLine("## Samples");
        foreach (var row in samples)
            sb.AppendLine($"- {row[0]}: {row[1]}");
        sb.AppendLine();
        sb.AppendLine("Full per-file reconciliation: reconciliation.tsv");
        sb.AppendLine("Per-family counts: family_counts.tsv");
        sb.AppendLine("SQL catalog: catalog_tables.tsv");
        sb.AppendLine("Duplicates/variants: duplicates.tsv");
        sb.AppendLine("Encoding summary: encoding_summary.tsv");
        sb.AppendLine("Issues: issues.tsv");
        File.WriteAllText(Path.Combine(dir, "verification.md"), sb.ToString(), new UTF8Encoding(false));

        File.WriteAllText(Path.Combine(dir, "samples.txt"),
                          string.Join(Environment.NewLine, samples.Select(r => r[0] + "\t" + r[1])),
                          new UTF8Encoding(false));
    }

    internal static void WriteTsv(string path, List<string[]> rows)
    {
        var sb = new StringBuilder();
        foreach (var row in rows)
            sb.AppendLine(string.Join('\t', row));
        File.WriteAllText(path, sb.ToString(), new UTF8Encoding(false));
    }
}
