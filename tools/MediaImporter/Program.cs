using System.Globalization;
using System.Text;
using Microsoft.Data.SqlClient;

namespace Isro.MediaImporter;

internal static class Program
{
    private const string DefaultRoot = @"E:\servergoodme\pk2_extracted\Media\server_dep\silkroad\textdata";
    private const string DefaultEvidence = @"research\phase2_media_import_20261108_191017";
    private const string DefaultDdl = @"sql\SRO_SHARED\V007__media_source_tables.sql";

    private static int Main(string[] args)
    {
        try
        {
            var parsed = Arguments.Parse(args);
            var mode = parsed.Positionals.Count > 0 ? parsed.Positionals[0].ToLowerInvariant() : "help";
            var root = parsed.Get("root") ?? DefaultRoot;
            var evidence = Path.GetFullPath(parsed.Get("evidence") ?? DefaultEvidence);
            Directory.CreateDirectory(evidence);

            switch (mode)
            {
                case "profile":
                {
                    var profile = BuildProfile(root);
                    var ddlPath = Path.GetFullPath(parsed.Get("ddl") ?? DefaultDdl);
                    Directory.CreateDirectory(Path.GetDirectoryName(ddlPath)!);
                    File.WriteAllText(ddlPath, DdlWriter.Build(profile), new UTF8Encoding(false));
                    WriteProfileEvidence(profile, evidence);
                    Console.WriteLine(ProfileBuilder.Describe(profile));
                    Console.WriteLine("DDL written: " + ddlPath);
                    return 0;
                }
                case "import":
                {
                    var profile = BuildProfile(root);
                    var options = new ImportOptions
                    {
                        Root = root,
                        ConnectionString = BuildConnectionString(parsed),
                        EvidenceDir = evidence,
                        BatchId = parsed.GetInt("batch-id"),
                        MaxIssues = parsed.GetInt("max-issues") ?? 200,
                    };
                    var outcome = Importer.Run(options, profile, m => Console.WriteLine(m));
                    WriteImportEvidence(outcome, evidence);
                    PrintImportSummary(outcome);
                    return outcome.ErrorIssues == 0 && outcome.FailedFiles == 0 ? 0 : 6;
                }
                case "probe":
                {
                    var profile = BuildProfile(root);
                    var failures = new List<string[]>
                    {
                        new[] { "family", "file", "line", "ordinal", "column", "sql_type", "value", "error" },
                    };
                    long checkedRows = 0, checkedFields = 0;
                    foreach (var family in profile.Families.Values)
                    {
                        if (!family.HasTable)
                            continue;
                        foreach (var file in family.Files)
                        {
                            if (file.Encoding is "empty" or "unsupported" or "ambiguous")
                                continue;
                            var fileParsed = MediaScanner.Parse(file);
                            foreach (var row in fileParsed.Rows)
                            {
                                checkedRows++;
                                var limit = Math.Min(row.Fields.Length, family.Columns.Count);
                                for (var i = 0; i < limit; i++)
                                {
                                    var value = row.Fields[i];
                                    if (value.Length == 0)
                                        continue;
                                    checkedFields++;
                                    var column = family.Columns[i];
                                    try
                                    {
                                        Importer.ConvertValue(value, column);
                                    }
                                    catch (Exception ex)
                                    {
                                        failures.Add(new[]
                                        {
                                            family.FamilyKey, file.FileName,
                                            row.LineNo.ToString(CultureInfo.InvariantCulture),
                                            column.Ordinal.ToString(CultureInfo.InvariantCulture),
                                            column.Name, column.SqlType,
                                            value.Length > 120 ? value[..120] : value,
                                            ex.GetType().Name + ": " + ex.Message,
                                        });
                                    }
                                }
                            }
                        }
                    }
                    Verifier.WriteTsv(Path.Combine(evidence, "probe_failures.tsv"), failures);
                    Console.WriteLine($"probe: rows={checkedRows} fields={checkedFields} failures={failures.Count - 1}");
                    if (failures.Count > 1)
                    {
                        foreach (var failure in failures.Skip(1).Take(20))
                            Console.WriteLine($"  {failure[0]}/{failure[1]}:{failure[2]} {failure[4]} ({failure[5]}) = '{failure[6]}' -> {failure[7]}");
                    }
                    return failures.Count == 1 ? 0 : 6;
                }
                case "verify":
                {
                    var profile = BuildProfile(root);
                    var options = new VerifyOptions
                    {
                        ConnectionString = BuildConnectionString(parsed),
                        EvidenceDir = evidence,
                        BatchId = parsed.GetInt("batch-id"),
                    };
                    var result = Verifier.Run(options, profile, m => Console.WriteLine(m));
                    Console.WriteLine(File.ReadAllText(Path.Combine(evidence, "verification.md")));
                    return result.Passed ? 0 : 6;
                }
                case "all":
                {
                    var profile = BuildProfile(root);
                    var ddlPath = Path.GetFullPath(parsed.Get("ddl") ?? DefaultDdl);
                    Directory.CreateDirectory(Path.GetDirectoryName(ddlPath)!);
                    var ddl = DdlWriter.Build(profile);
                    File.WriteAllText(ddlPath, ddl, new UTF8Encoding(false));
                    WriteProfileEvidence(profile, evidence);
                    var connectionString = BuildConnectionString(parsed);
                    if (parsed.Has("apply-ddl"))
                    {
                        Console.WriteLine("Applying DDL: " + ddlPath);
                        DdlApplier.Apply(connectionString, ddl);
                    }
                    var importOptions = new ImportOptions
                    {
                        Root = root,
                        ConnectionString = connectionString,
                        EvidenceDir = evidence,
                        BatchId = parsed.GetInt("batch-id"),
                        MaxIssues = parsed.GetInt("max-issues") ?? 200,
                    };
                    var outcome = Importer.Run(importOptions, profile, m => Console.WriteLine(m));
                    WriteImportEvidence(outcome, evidence);
                    PrintImportSummary(outcome);

                    var verifyOptions = new VerifyOptions
                    {
                        ConnectionString = connectionString,
                        EvidenceDir = evidence,
                        BatchId = outcome.BatchId,
                    };
                    var verify = Verifier.Run(verifyOptions, profile, m => Console.WriteLine(m));
                    Console.WriteLine(File.ReadAllText(Path.Combine(evidence, "verification.md")));
                    return verify.Passed && outcome.ErrorIssues == 0 ? 0 : 6;
                }
                default:
                    PrintHelp();
                    return 1;
            }
        }
        catch (Exception ex)
        {
            Console.Error.WriteLine("MediaImporter failed: " + ex.Message);
            Console.Error.WriteLine(ex.StackTrace);
            return 2;
        }
    }

    private static ProfileResult BuildProfile(string root)
    {
        Console.WriteLine("Scanning " + root);
        var last = 0;
        return ProfileBuilder.Build(root, (done, total) =>
        {
            if (done == total || done - last >= 250)
            {
                last = done;
                Console.WriteLine($"  scanned {done}/{total} files");
            }
        });
    }

    private static string BuildConnectionString(Arguments parsed)
    {
        if (parsed.Get("connection-string") is { } explicitCs)
            return explicitCs;

        var builder = new SqlConnectionStringBuilder
        {
            DataSource = parsed.Get("server") ?? "tcp:127.0.0.1,54827",
            InitialCatalog = parsed.Get("database") ?? "SRO_SHARED",
            TrustServerCertificate = true,
            Encrypt = false,
            ConnectTimeout = 20,
            Pooling = false,
            ApplicationName = "MediaImporter",
        };
        if (parsed.Get("user") is { } user)
        {
            builder.IntegratedSecurity = false;
            builder.UserID = user;
            builder.Password = parsed.Get("password") ?? string.Empty;
        }
        else
        {
            builder.IntegratedSecurity = true;
        }
        return builder.ConnectionString;
    }

    private static void WriteProfileEvidence(ProfileResult profile, string dir)
    {
        var files = new List<string[]>
        {
            new[] { "family", "file", "encoding", "byte_size", "sha256", "physical_lines", "blank_lines", "rejected_lines", "data_rows", "min_columns", "max_columns", "index_file", "error" },
        };
        foreach (var file in profile.Files)
        {
            files.Add(new[]
            {
                file.FamilyKey, file.FileName, file.Encoding,
                file.ByteSize.ToString(CultureInfo.InvariantCulture), file.Sha256,
                file.PhysicalLines.ToString(CultureInfo.InvariantCulture),
                file.BlankLines.ToString(CultureInfo.InvariantCulture),
                file.RejectedLines.ToString(CultureInfo.InvariantCulture),
                file.DataRows.ToString(CultureInfo.InvariantCulture),
                file.FieldCountMin.ToString(CultureInfo.InvariantCulture),
                file.FieldCountMax.ToString(CultureInfo.InvariantCulture),
                file.IsIndexShape ? "1" : "0",
                file.Error ?? "",
            });
        }
        Verifier.WriteTsv(Path.Combine(dir, "profile_files.tsv"), files);

        var families = new List<string[]>
        {
            new[] { "family", "table_name", "files", "rows", "index_rows", "columns", "table_created", "encodings" },
        };
        foreach (var family in profile.Families.Values)
        {
            var familyEncodings = string.Join(",", family.Files.Select(f => f.Encoding).Distinct().OrderBy(e => e));
            families.Add(new[]
            {
                family.FamilyKey,
                family.HasTable ? family.TableName : "",
                family.Files.Count.ToString(CultureInfo.InvariantCulture),
                family.RowCount.ToString(CultureInfo.InvariantCulture),
                family.IndexRowCount.ToString(CultureInfo.InvariantCulture),
                family.Columns.Count.ToString(CultureInfo.InvariantCulture),
                family.HasTable ? "1" : "0",
                familyEncodings,
            });
        }
        Verifier.WriteTsv(Path.Combine(dir, "profile_families.tsv"), families);

        var columns = new List<string[]>
        {
            new[] { "family", "ordinal", "column_name", "sql_type", "semantic_role", "nulls", "values", "max_length", "sample" },
        };
        foreach (var family in profile.Families.Values)
        {
            foreach (var column in family.Columns.OrderBy(c => c.Ordinal))
            {
                columns.Add(new[]
                {
                    family.FamilyKey,
                    column.Ordinal.ToString(CultureInfo.InvariantCulture),
                    column.Name,
                    column.SqlType,
                    column.Role ?? "",
                    column.NullCount.ToString(CultureInfo.InvariantCulture),
                    column.ValueCount.ToString(CultureInfo.InvariantCulture),
                    column.MaxLength.ToString(CultureInfo.InvariantCulture),
                    (column.Sample ?? "").Replace('\t', ' ').Replace('\r', ' ').Replace('\n', ' '),
                });
            }
        }
        Verifier.WriteTsv(Path.Combine(dir, "profile_columns.tsv"), columns);

        var map = new List<string[]> { new[] { "file", "family", "table" } };
        foreach (var file in profile.Files)
            map.Add(new[] { file.FileName, file.FamilyKey, profile.Families[file.FamilyKey].HasTable ? file.FamilyKey : "" });
        Verifier.WriteTsv(Path.Combine(dir, "file_table_map.tsv"), map);

        var encodings = profile.Files
            .GroupBy(f => f.Encoding)
            .Select(g => $"{g.Key}\t{g.Count()}")
            .OrderBy(s => s);
        var sb = new StringBuilder();
        sb.AppendLine(ProfileBuilder.Describe(profile));
        sb.AppendLine("encodings:");
        foreach (var line in encodings)
            sb.AppendLine("  " + line);
        if (profile.FailedFiles.Count > 0)
        {
            sb.AppendLine("files with parse/decode errors:");
            foreach (var failed in profile.FailedFiles.Take(50))
                sb.AppendLine($"  {failed.Record.FileName}: {string.Join("; ", failed.Errors.Take(3))}");
        }
        File.WriteAllText(Path.Combine(dir, "profile_summary.txt"), sb.ToString(), new UTF8Encoding(false));
    }

    private static void WriteImportEvidence(ImportOutcome outcome, string dir)
    {
        var rows = new List<string[]>
        {
            new[] { "family", "file", "encoding", "sha256", "physical_lines", "blank_lines", "rejected_lines", "parsed_rows", "inserted_rows", "index_file", "status", "detail" },
        };
        foreach (var file in outcome.Files)
        {
            rows.Add(new[]
            {
                file.FamilyKey, file.FileName, file.Encoding, file.Sha256,
                file.PhysicalLines.ToString(CultureInfo.InvariantCulture),
                file.BlankLines.ToString(CultureInfo.InvariantCulture),
                file.RejectedLines.ToString(CultureInfo.InvariantCulture),
                file.ParsedRows.ToString(CultureInfo.InvariantCulture),
                file.InsertedRows.ToString(CultureInfo.InvariantCulture),
                file.IsIndexFile ? "1" : "0",
                file.Status,
                file.Detail ?? "",
            });
        }
        Verifier.WriteTsv(Path.Combine(dir, "import_files.tsv"), rows);

        var sb = new StringBuilder();
        sb.AppendLine("MediaImporter import summary");
        sb.AppendLine($"batch_id         : {outcome.BatchId}");
        sb.AppendLine($"discovered files : {outcome.DiscoveredFiles}");
        sb.AppendLine($"loaded files     : {outcome.LoadedFiles}");
        sb.AppendLine($"skipped files    : {outcome.SkippedFiles}");
        sb.AppendLine($"failed files     : {outcome.FailedFiles}");
        sb.AppendLine($"raw rows staged  : {outcome.RawRows}");
        sb.AppendLine($"raw rows reused  : {outcome.ReusedRawRows}");
        sb.AppendLine($"typed rows       : {outcome.TypedRows}");
        sb.AppendLine($"index rows       : {outcome.IndexRows}");
        sb.AppendLine($"rejected lines   : {outcome.RejectedRows}");
        sb.AppendLine($"ERROR issues     : {outcome.ErrorIssues}");
        sb.AppendLine($"WARNING issues   : {outcome.WarningIssues}");
        File.WriteAllText(Path.Combine(dir, "import_summary.txt"), sb.ToString(), new UTF8Encoding(false));
    }

    private static void PrintImportSummary(ImportOutcome outcome)
    {
        Console.WriteLine();
        Console.WriteLine($"batch        : {outcome.BatchId}");
        Console.WriteLine($"files        : loaded={outcome.LoadedFiles} skipped={outcome.SkippedFiles} failed={outcome.FailedFiles}");
        Console.WriteLine($"rows         : raw={outcome.RawRows} typed={outcome.TypedRows} index={outcome.IndexRows} rejected={outcome.RejectedRows}");
        Console.WriteLine($"ERROR issues : {outcome.ErrorIssues}");
    }

    private static void PrintHelp()
    {
        Console.WriteLine("MediaImporter <profile|probe|import|verify|all> [options]");
        Console.WriteLine("  --root <dir>              textdata root (default: extracted Media textdata)");
        Console.WriteLine("  --server <host,port>      SQL Server (default tcp:127.0.0.1,54827)");
        Console.WriteLine("  --database <name>         must be SRO_SHARED (default)");
        Console.WriteLine("  --trusted                 Windows authentication (default)");
        Console.WriteLine("  --user <u> --password <p> SQL authentication");
        Console.WriteLine("  --connection-string <cs>  full connection string override");
        Console.WriteLine("  --evidence <dir>          evidence output directory");
        Console.WriteLine("  --ddl <path>              generated migration path");
        Console.WriteLine("  --batch-id <n>            resume/verify an existing batch");
        Console.WriteLine("  --max-issues <n>          stop after n ERROR issues");
        Console.WriteLine("  --apply-ddl               apply generated DDL (all mode)");
    }

    internal sealed class Arguments
    {
        private readonly Dictionary<string, string?> _values = new(StringComparer.OrdinalIgnoreCase);
        public List<string> Positionals { get; } = new();

        public static Arguments Parse(string[] args)
        {
            var parsed = new Arguments();
            for (var i = 0; i < args.Length; i++)
            {
                var arg = args[i];
                if (!arg.StartsWith("--", StringComparison.Ordinal))
                {
                    parsed.Positionals.Add(arg);
                    continue;
                }
                var key = arg[2..];
                string? value = null;
                var eq = key.IndexOf('=');
                if (eq >= 0)
                {
                    value = key[(eq + 1)..];
                    key = key[..eq];
                }
                else if (i + 1 < args.Length && !args[i + 1].StartsWith("--", StringComparison.Ordinal))
                {
                    value = args[++i];
                }
                parsed._values[key] = value;
            }
            return parsed;
        }

        public string? Get(string name) => _values.TryGetValue(name, out var value) ? value : null;
        public bool Has(string name) => _values.ContainsKey(name);
        public int? GetInt(string name) =>
            int.TryParse(Get(name), NumberStyles.Integer, CultureInfo.InvariantCulture, out var value)
                ? value
                : null;
    }
}

internal static class DdlApplier
{
    public static void Apply(string connectionString, string script)
    {
        using var conn = new SqlConnection(connectionString);
        conn.Open();
        var batch = new StringBuilder();
        foreach (var line in script.Split('\n'))
        {
            var trimmed = line.TrimEnd('\r');
            if (string.Equals(trimmed.Trim(), "GO", StringComparison.OrdinalIgnoreCase))
            {
                Execute(conn, batch.ToString());
                batch.Clear();
            }
            else
            {
                batch.AppendLine(trimmed);
            }
        }
        Execute(conn, batch.ToString());
    }

    private static void Execute(SqlConnection conn, string sql)
    {
        if (string.IsNullOrWhiteSpace(sql))
            return;
        using var cmd = conn.CreateCommand();
        cmd.CommandText = sql;
        cmd.CommandTimeout = 120;
        cmd.ExecuteNonQuery();
    }
}
