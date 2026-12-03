using System.Net;
using System.Text.RegularExpressions;

namespace Kja.Reporter;

public sealed class PrivacyScrubber
{
    private readonly string[] identities;
    private static readonly TimeSpan Timeout = TimeSpan.FromSeconds(2);
    public PrivacyScrubber(IEnumerable<string>? names = null) =>
        identities = (names ?? [Environment.UserName]).Where(s => !string.IsNullOrWhiteSpace(s))
            .Distinct(StringComparer.OrdinalIgnoreCase).OrderByDescending(s => s.Length).ToArray();
    private static string Replace(string text, string pattern, string value) =>
        Regex.Replace(text, pattern, value, RegexOptions.IgnoreCase | RegexOptions.CultureInvariant, Timeout);

    public string Scrub(string? input)
    {
        string text = (input ?? "").Replace("\0", "");
        if (text.Length > 131072) text = text[..131072] + "\n[truncated]";
        // Whole sensitive lines: never collect these files, also suppress accidental log echoes.
        text = Replace(text, @"(?m)^.*(?:config\.vdf|loginusers\.vdf|\bssfn\S*|authorization\s*[:=]|access_token|refresh_token|password\s*[:=]|cookie\s*[:=]).*$", "[private line removed]");
        text = Replace(text, @"\b(?:gh[pousr]_[A-Za-z0-9_]+|github_pat_[A-Za-z0-9_]+)\b", "[secret]");
        text = Replace(text, @"\bSTEAM_[0-5]:[01]:\d+\b|\[U:\d+:\d+\]|\b7656119\d{10}\b", "[steam-id]");
        text = Replace(text, @"\b[A-Z]:[\\/][^\r\n""'<>|]*|\\\\[^\r\n""'<>|]+", "[path]");
        // POSIX paths including file URI and Windows forward-slash paths.
        text = Replace(text, @"file://[^\s""'<>]+|(?<![\w:/])/(?:[^/\s""'<>]+/)*[^\s""'<>]*", "[path]");
        text = Replace(text, @"\b(?:\d{1,3}\.){3}\d{1,3}(?::\d+)?\b", "[ip]");
        // Conservative IPv6 candidate detection; IPAddress verifies candidates before redacting.
        text = Regex.Replace(text, @"(?<![\w])\[?(?:[0-9a-f]*:){2,}[0-9a-f:.]*(?:%[a-z0-9]+)?\]?(?::\d+)?",
            m => IPAddress.TryParse(m.Value.Trim('[', ']'), out _) || m.Value.Count(c => c == ':') >= 2 ? "[ip]" : m.Value,
            RegexOptions.IgnoreCase | RegexOptions.CultureInvariant, Timeout);
        foreach (string name in identities) text = Replace(text, Regex.Escape(name), "[user]");
        // Control characters cannot hide content in the visible preview.
        return new string(text.Where(c => c is '\n' or '\r' or '\t' || !char.IsControl(c)).ToArray());
    }
}

public static class LocalFiles
{
    public static void NoLinks(string path)
    {
        var item = new FileInfo(Path.GetFullPath(path)) as FileSystemInfo;
        while (item != null)
        {
            if ((item.Exists || Directory.Exists(item.FullName)) &&
                (File.GetAttributes(item.FullName) & FileAttributes.ReparsePoint) != 0)
                throw new IOException("Linked paths are not accepted.");
            item = Directory.GetParent(item.FullName);
        }
    }
    public static string Under(string root, string relative)
    {
        if (Path.IsPathRooted(relative) || relative.Split('/', '\\').Any(x => x is ".." or ""))
            throw new ArgumentException("Expected a relative managed path.");
        string path = Path.GetFullPath(Path.Combine(root, relative));
        string prefix = Path.TrimEndingDirectorySeparator(Path.GetFullPath(root)) + Path.DirectorySeparatorChar;
        if (!path.StartsWith(prefix, StringComparison.OrdinalIgnoreCase)) throw new IOException("Path leaves root.");
        NoLinks(path);
        if (Path.GetFileName(path).Equals("config.vdf", StringComparison.OrdinalIgnoreCase) ||
            Path.GetFileName(path).Equals("loginusers.vdf", StringComparison.OrdinalIgnoreCase) ||
            Path.GetFileName(path).StartsWith("ssfn", StringComparison.OrdinalIgnoreCase))
            throw new IOException("Account files are forbidden.");
        return path;
    }
    public static byte[] ReadBounded(string path, int maximum)
    {
        string name = Path.GetFileName(path);
        if (name.Equals("config.vdf", StringComparison.OrdinalIgnoreCase) || name.Equals("loginusers.vdf", StringComparison.OrdinalIgnoreCase) ||
            name.StartsWith("ssfn", StringComparison.OrdinalIgnoreCase)) throw new IOException("Account files are forbidden.");
        NoLinks(path);
        using var input = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.ReadWrite);
        if (input.Length > maximum) throw new IOException("File exceeds read limit.");
        using var output = new MemoryStream();
        byte[] buffer = new byte[8192]; int count;
        while ((count = input.Read(buffer)) > 0)
        {
            if (output.Length + count > maximum) throw new IOException("File exceeds read limit.");
            output.Write(buffer, 0, count);
        }
        return output.ToArray();
    }
}
