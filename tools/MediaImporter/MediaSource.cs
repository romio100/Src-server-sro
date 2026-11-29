using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;

namespace Isro.MediaImporter;

internal sealed class FileRecord
{
    public required string FullPath { get; init; }
    public required string FileName { get; init; }
    public required string Stem { get; init; }
    public required string FamilyKey { get; init; }
    public required string Encoding { get; init; }
    public required long ByteSize { get; init; }
    public required string Sha256 { get; init; }
    public int PhysicalLines { get; set; }
    public int BlankLines { get; set; }
    public int DataRows { get; set; }
    public int RejectedLines { get; set; }
    public int FieldCountMin { get; set; }
    public int FieldCountMax { get; set; }
    public bool IsIndexShape => FieldCountMax <= 1;
    public bool IsEmpty => Encoding == "empty";
    public string? Error { get; set; }
    public Dictionary<int, int> ShapeHistogram { get; } = new();
}

internal sealed class SourceRow
{
    public required int LineNo { get; init; }
    public required string[] Fields { get; init; }
    public string RawText => string.Join('\t', Fields);
}

internal sealed class ParsedFile
{
    public required FileRecord Record { get; init; }
    public List<SourceRow> Rows { get; } = new();
    public List<string> Errors { get; } = new();
}

internal static class MediaScanner
{
    private static readonly Regex FamilySuffix = new(@"_(\d+)$", RegexOptions.Compiled);

    private static readonly Encoding Utf8Strict = new UTF8Encoding(false, true);
    private static Encoding? _cp949;

    private static Encoding Cp949
    {
        get
        {
            if (_cp949 is null)
            {
                Encoding.RegisterProvider(CodePagesEncodingProvider.Instance);
                _cp949 = Encoding.GetEncoding(949, EncoderFallback.ExceptionFallback,
                                              DecoderFallback.ExceptionFallback);
            }
            return _cp949;
        }
    }

    public static List<FileRecord> Enumerate(string root)
    {
        var result = new List<FileRecord>();
        foreach (var path in Directory.GetFiles(root, "*", SearchOption.TopDirectoryOnly)
                     .OrderBy(p => p, StringComparer.OrdinalIgnoreCase))
        {
            var fileName = Path.GetFileName(path);
            if (!fileName.EndsWith(".txt", StringComparison.OrdinalIgnoreCase) &&
                !fileName.EndsWith(".bak", StringComparison.OrdinalIgnoreCase))
                continue;

            var stem = DeriveStem(fileName);
            var bytes = File.ReadAllBytes(path);
            var sha = Convert.ToHexString(SHA256.HashData(bytes)).ToLowerInvariant();
            var encoding = DetectEncoding(bytes, out var encodingError);
            result.Add(new FileRecord
            {
                FullPath = path,
                FileName = fileName,
                Stem = stem,
                FamilyKey = stem.ToLowerInvariant(),
                Encoding = encoding,
                ByteSize = bytes.LongLength,
                Sha256 = sha,
                Error = encodingError,
            });
        }
        return result;
    }

    private static string DeriveStem(string fileName)
    {
        var name = fileName;
        if (name.EndsWith(".bak", StringComparison.OrdinalIgnoreCase))
            name = name[..^4];
        var stem = Path.GetFileNameWithoutExtension(name);
        return FamilySuffix.Replace(stem, string.Empty, 1);
    }

    private static string DetectEncoding(byte[] bytes, out string? error)
    {
        error = null;
        if (bytes.Length == 0) return "empty";
        if (bytes.Length >= 2 && bytes[0] == 0xFF && bytes[1] == 0xFE) return "utf-16le";
        if (bytes.Length >= 2 && bytes[0] == 0xFE && bytes[1] == 0xFF)
        {
            error = "UTF-16BE is not supported";
            return "unsupported";
        }
        if (bytes.Length >= 3 && bytes[0] == 0xEF && bytes[1] == 0xBB && bytes[2] == 0xBF)
            return "utf-8";
        if (bytes.All(b => b < 0x80)) return "ascii";

        try
        {
            Utf8Strict.GetString(bytes);
            return "utf-8";
        }
        catch (DecoderFallbackException)
        {
        }
        try
        {
            Cp949.GetString(bytes);
            return "cp949";
        }
        catch (DecoderFallbackException)
        {
            error = "neither strict UTF-8 nor CP949 decoding succeeded";
            return "ambiguous";
        }
    }

    public static ParsedFile Parse(FileRecord record)
    {
        var parsed = new ParsedFile { Record = record };
        record.PhysicalLines = 0;
        record.BlankLines = 0;
        record.DataRows = 0;
        record.RejectedLines = 0;
        record.FieldCountMin = 0;
        record.FieldCountMax = 0;
        record.ShapeHistogram.Clear();

        if (record.Encoding is "empty" or "unsupported" or "ambiguous")
            return parsed;

        var bytes = File.ReadAllBytes(record.FullPath);
        string text;
        try
        {
            text = record.Encoding switch
            {
                "utf-16le" => new UnicodeEncoding(false, false, true)
                    .GetString(bytes, 2, bytes.Length - 2),
                "cp949" => Cp949.GetString(bytes),
                "ascii" => Encoding.ASCII.GetString(bytes),
                "utf-8" => Utf8Strict.GetString(TrimUtf8Bom(bytes)),
                _ => throw new InvalidOperationException("unsupported encoding " + record.Encoding),
            };
        }
        catch (Exception ex) when (ex is DecoderFallbackException or ArgumentException)
        {
            parsed.Errors.Add("decode failed: " + ex.Message);
            return parsed;
        }

        if (text.Length > 0 && text[0] == '\uFEFF') text = text[1..];

        var rawLines = text.Split('\n');
        var lineCount = rawLines.Length;
        if (lineCount > 0 && rawLines[^1].Length == 0) lineCount--;

        var min = int.MaxValue;
        var max = 0;
        var blank = 0;
        var rejected = 0;

        for (var i = 0; i < lineCount; i++)
        {
            var line = rawLines[i];
            if (line.EndsWith('\r')) line = line[..^1];
            if (line.Length == 0)
            {
                blank++;
                continue;
            }
            if (line.IndexOf('\r') >= 0)
            {
                parsed.Errors.Add($"line {i + 1}: bare CR");
                rejected++;
                continue;
            }
            if (line.IndexOf('\0') >= 0)
            {
                parsed.Errors.Add($"line {i + 1}: NUL character");
                rejected++;
                continue;
            }
            var fields = line.Split('\t');
            parsed.Rows.Add(new SourceRow { LineNo = i + 1, Fields = fields });
            var n = fields.Length;
            record.ShapeHistogram[n] = record.ShapeHistogram.GetValueOrDefault(n) + 1;
            if (n < min) min = n;
            if (n > max) max = n;
        }

        record.PhysicalLines = lineCount;
        record.BlankLines = blank;
        record.RejectedLines = rejected;
        record.DataRows = parsed.Rows.Count;
        record.FieldCountMin = min == int.MaxValue ? 0 : min;
        record.FieldCountMax = max;
        return parsed;
    }

    private static byte[] TrimUtf8Bom(byte[] bytes) =>
        bytes.Length >= 3 && bytes[0] == 0xEF && bytes[1] == 0xBB && bytes[2] == 0xBF
            ? bytes[3..]
            : bytes;
}
