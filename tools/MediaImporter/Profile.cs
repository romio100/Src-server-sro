using System.Globalization;
using System.Text;
using System.Text.RegularExpressions;

namespace Isro.MediaImporter;

internal enum ColumnKind
{
    Empty,
    Integer,
    Decimal,
    Text,
}

internal sealed class ColumnStats
{
    private static readonly Regex IntegerPattern = new(@"^-?(0|[1-9][0-9]*)$", RegexOptions.Compiled);
    private static readonly Regex LeadingZeroPattern = new(@"^-?0[0-9]", RegexOptions.Compiled);

    public int Ordinal { get; init; }
    public string Name { get; set; } = string.Empty;
    public string? Role { get; set; }
    public long NullCount { get; private set; }
    public long ValueCount { get; private set; }
    public int MaxLength { get; private set; }
    public int MaxScale { get; private set; }
    public string? Sample { get; private set; }
    public ColumnKind Kind { get; private set; } = ColumnKind.Empty;
    public string SqlType { get; private set; } = "NVARCHAR(255)";

    private bool _allInteger = true;
    private bool _allDecimal = true;
    private bool _fitsInt64 = true;
    private bool _forceText;

    public void SetNullCount(long count) => NullCount = count;

    public void Observe(string value)
    {
        if (value.Length == 0)
        {
            NullCount++;
            return;
        }

        ValueCount++;
        if (Sample is null)
            Sample = value.Length > 300 ? value[..300] : value;
        if (value.Length > MaxLength)
            MaxLength = value.Length;

        if (value.IndexOf('+') >= 0 || LeadingZeroPattern.IsMatch(value))
            _forceText = true;

        if (IntegerPattern.IsMatch(value))
        {
            if (!long.TryParse(value, NumberStyles.AllowLeadingSign, CultureInfo.InvariantCulture, out _))
                _fitsInt64 = false;
        }
        else
        {
            _allInteger = false;
        }

        if (decimal.TryParse(value,
                NumberStyles.AllowLeadingSign | NumberStyles.AllowDecimalPoint | NumberStyles.AllowExponent,
                CultureInfo.InvariantCulture, out var parsed))
        {
            var scale = (decimal.GetBits(parsed)[3] >> 16) & 0x7F;
            if (scale > MaxScale) MaxScale = scale;
        }
        else
        {
            _allDecimal = false;
        }
    }

    public void FinalizeType()
    {
        if (ValueCount == 0)
        {
            Kind = ColumnKind.Empty;
            SqlType = "NVARCHAR(255)";
            return;
        }
        if (!_forceText && _allInteger && _fitsInt64)
        {
            Kind = ColumnKind.Integer;
            SqlType = "BIGINT";
            return;
        }
        if (!_forceText && _allDecimal && MaxScale <= 28)
        {
            Kind = ColumnKind.Decimal;
            SqlType = "DECIMAL(38," + MaxScale.ToString(CultureInfo.InvariantCulture) + ")";
            return;
        }
        Kind = ColumnKind.Text;
        SqlType = MaxLength <= 0
            ? "NVARCHAR(255)"
            : MaxLength <= 4000
                ? "NVARCHAR(" + MaxLength.ToString(CultureInfo.InvariantCulture) + ")"
                : "NVARCHAR(MAX)";
    }
}

internal sealed class FamilyPlan
{
    private static readonly Dictionary<string, Dictionary<int, string>> AliasTable = new(StringComparer.Ordinal)
    {
        ["itemdata"] = new()
        {
            [1] = "record_flag",
            [2] = "item_id",
            [3] = "code",
            [4] = "name",
            [5] = "alt_code",
            [6] = "name_key",
            [7] = "description_key",
            [53] = "model_path",
            [54] = "model_path_alt1",
            [55] = "model_path_alt2",
            [56] = "icon_path",
        },
        ["characterdata"] = new()
        {
            [2] = "def_id",
            [3] = "code",
            [4] = "name",
            [6] = "name_key",
            [7] = "description_key",
        },
        ["skilldata"] = new()
        {
            [2] = "skill_id",
            [3] = "group_id",
            [4] = "code",
            [6] = "group_code",
            [62] = "resource_path",
            [63] = "name_key",
            [65] = "tooltip_key",
            [66] = "study_key",
        },
        ["skilldata_r"] = new()
        {
            [2] = "skill_id",
            [3] = "group_id",
            [4] = "code",
            [6] = "group_code",
            [62] = "resource_path",
            [63] = "name_key",
            [65] = "tooltip_key",
            [66] = "study_key",
        },
        ["regioncode"] = new()
        {
            [1] = "source_flag",
            [2] = "region_id",
            [3] = "region_code",
            [4] = "region_name",
        },
        ["npcpos"] = new()
        {
            [1] = "region_id",
            [2] = "npc_def_id",
            [3] = "x",
            [4] = "y",
            [5] = "z",
        },
    };

    public required string FamilyKey { get; init; }
    public string TableName => FamilyKey;
    public List<FileRecord> Files { get; } = new();
    public List<ColumnStats> Columns { get; } = new();
    public long RowCount { get; set; }
    public long IndexRowCount { get; set; }
    public bool HasTable => RowCount > 0;

    public static readonly HashSet<string> ProvenanceColumns = new(StringComparer.OrdinalIgnoreCase)
    {
        "row_id",
        "source_file",
        "source_sha256",
        "source_line",
        "source_encoding",
        "is_index_file",
        "import_batch_id",
    };

    public static readonly HashSet<string> IndexedRoles = new(StringComparer.OrdinalIgnoreCase)
    {
        "item_id",
        "def_id",
        "skill_id",
        "group_id",
        "region_id",
        "npc_def_id",
        "region_code",
        "code",
        "name_key",
    };

    public void Observe(SourceRow row)
    {
        while (Columns.Count < row.Fields.Length)
            Columns.Add(new ColumnStats { Ordinal = Columns.Count + 1 });

        for (var i = 0; i < row.Fields.Length; i++)
            Columns[i].Observe(row.Fields[i]);
    }

    public void FinalizeSchema()
    {
        var used = new HashSet<string>(ProvenanceColumns, StringComparer.OrdinalIgnoreCase);
        AliasTable.TryGetValue(FamilyKey, out var aliases);

        foreach (var column in Columns.OrderBy(c => c.Ordinal))
        {
            string? role = null;
            if (aliases is not null && aliases.TryGetValue(column.Ordinal, out var alias))
                role = alias;

            var name = role ?? "c" + column.Ordinal.ToString(CultureInfo.InvariantCulture);
            if (!used.Add(name))
            {
                name = "c" + column.Ordinal.ToString(CultureInfo.InvariantCulture);
                role = null;
                used.Add(name);
            }
            column.Name = name;
            column.Role = role;
            column.FinalizeType();
            column.SetNullCount(RowCount - column.ValueCount);
        }
    }

    public ColumnStats? ColumnByRole(string role) =>
        Columns.FirstOrDefault(c => string.Equals(c.Role, role, StringComparison.OrdinalIgnoreCase));
}

internal sealed class ProfileResult
{
    public required List<FileRecord> Files { get; init; }
    public required SortedDictionary<string, FamilyPlan> Families { get; init; }
    public int TotalPhysicalLines { get; set; }
    public int TotalBlankLines { get; set; }
    public int TotalRejectedLines { get; set; }
    public long TotalRows { get; set; }
    public long TotalIndexRows { get; set; }
    public long TotalDataRows { get; set; }
    public long TotalBytes { get; set; }
    public List<ParsedFile> FailedFiles { get; } = new();
}

internal static class ProfileBuilder
{
    public static ProfileResult Build(string root, Action<int, int>? progress = null)
    {
        var files = MediaScanner.Enumerate(root);
        var families = new SortedDictionary<string, FamilyPlan>(StringComparer.Ordinal);
        var result = new ProfileResult { Files = files, Families = families };

        var index = 0;
        foreach (var file in files)
        {
            index++;
            result.TotalBytes += file.ByteSize;

            if (!families.TryGetValue(file.FamilyKey, out var family))
            {
                family = new FamilyPlan { FamilyKey = file.FamilyKey };
                families.Add(file.FamilyKey, family);
            }
            family.Files.Add(file);

            if (file.Encoding is "empty" or "unsupported" or "ambiguous")
            {
                if (file.Error is not null)
                    result.FailedFiles.Add(new ParsedFile { Record = file });
                progress?.Invoke(index, files.Count);
                continue;
            }

            var parsed = MediaScanner.Parse(file);
            if (parsed.Errors.Count > 0)
                result.FailedFiles.Add(parsed);

            result.TotalPhysicalLines += file.PhysicalLines;
            result.TotalBlankLines += file.BlankLines;
            result.TotalRejectedLines += file.RejectedLines;
            result.TotalRows += file.DataRows;

            foreach (var row in parsed.Rows)
                family.Observe(row);

            family.RowCount += file.DataRows;
            if (file.IsIndexShape)
                family.IndexRowCount += file.DataRows;

            progress?.Invoke(index, files.Count);
        }

        result.TotalIndexRows = files.Where(f => f.DataRows > 0 && f.IsIndexShape).Sum(f => (long)f.DataRows);
        result.TotalDataRows = result.TotalRows - result.TotalIndexRows;

        foreach (var family in families.Values)
            family.FinalizeSchema();

        return result;
    }

    public static string Describe(ProfileResult profile)
    {
        var sb = new StringBuilder();
        sb.AppendLine($"files            : {profile.Files.Count}");
        sb.AppendLine($"bytes            : {profile.TotalBytes}");
        sb.AppendLine($"physical lines   : {profile.TotalPhysicalLines}");
        sb.AppendLine($"blank lines      : {profile.TotalBlankLines}");
        sb.AppendLine($"rejected lines   : {profile.TotalRejectedLines}");
        sb.AppendLine($"data rows        : {profile.TotalRows}");
        sb.AppendLine($"index-shaped rows: {profile.TotalIndexRows}");
        sb.AppendLine($"non-index rows   : {profile.TotalDataRows}");
        sb.AppendLine($"families         : {profile.Families.Count}");
        sb.AppendLine($"tables planned   : {profile.Families.Values.Count(f => f.HasTable)}");
        return sb.ToString();
    }
}
