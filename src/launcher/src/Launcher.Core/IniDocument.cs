using System.Globalization;

namespace KotorAcademy.Launcher.Core;

// Line-preserving INI editing. Only explicit Save changes values; loading is read-only.
public sealed class IniDocument
{
    public const int MaxBytes = 1024 * 1024;
    private readonly List<string> lines;
    private readonly string newline;
    private readonly bool trailingNewline;

    public IniDocument(string text)
    {
        if (text.Length > MaxBytes || text.Contains('\0'))
            throw new InvalidDataException("INI is too large or contains a NUL character.");
        newline = text.Contains("\r\n", StringComparison.Ordinal) ? "\r\n" : "\n";
        trailingNewline = text.EndsWith('\n');
        lines = text.Replace("\r\n", "\n", StringComparison.Ordinal).Split('\n').ToList();
        if (trailingNewline) lines.RemoveAt(lines.Count - 1);
        if (lines.Count > 16384 || lines.Any(l => l.Length > 16384))
            throw new InvalidDataException("INI line limit exceeded.");
    }

    private static bool Section(string line, out string name)
    {
        var s = line.Trim();
        name = "";
        if (!s.StartsWith('[')) return false;
        int end = s.IndexOf(']');
        if (end < 2) return false;
        string suffix = s[(end + 1)..].TrimStart();
        if (suffix.Length > 0 && suffix[0] != ';' && suffix[0] != '#') return false;
        name = s[1..end].Trim();
        return true;
    }

    private static bool Entry(string line, out string key, out string value)
    {
        key = value = "";
        var s = line.TrimStart();
        if (s.Length == 0 || s[0] is ';' or '#' or '[') return false;
        int equals = line.IndexOf('=');
        if (equals < 1) return false;
        key = line[..equals].Trim();
        value = line[(equals + 1)..].Trim();
        return key.Length != 0;
    }

    public string? Get(string section, string key)
    {
        string current = "";
        foreach (string line in lines)
        {
            if (Section(line, out var s)) current = s;
            else if (current.Equals(section, StringComparison.OrdinalIgnoreCase) &&
                     Entry(line, out var k, out var v) && k.Equals(key, StringComparison.OrdinalIgnoreCase))
                return v; // First occurrence, as with the game's Windows profile reader.
        }
        return null;
    }

    public int Integer(string section, string key, int fallback, int min, int max)
    {
        return int.TryParse(Get(section, key), NumberStyles.Integer, CultureInfo.InvariantCulture, out int value) &&
               value >= min && value <= max ? value : fallback;
    }

    public bool Boolean(string section, string key, bool fallback)
    {
        // The native bridge consumes integer switches, not words such as "true".
        return Get(section, key)?.Trim() switch { "0" => false, "1" => true, _ => fallback };
    }

    public void Set(string section, string key, string value)
    {
        if (string.IsNullOrWhiteSpace(section) || string.IsNullOrWhiteSpace(key) ||
            section.IndexOfAny(['\r', '\n', '[', ']', '\0']) >= 0 ||
            key.IndexOfAny(['\r', '\n', '=', '[', ']', '\0', ';', '#']) >= 0 ||
            value.IndexOfAny(['\r', '\n', '\0']) >= 0)
            throw new ArgumentException("Invalid INI entry.");
        string current = "";
        int insert = -1;
        bool found = false;
        for (int i = 0; i < lines.Count; i++)
        {
            if (Section(lines[i], out var s))
            {
                if (current.Equals(section, StringComparison.OrdinalIgnoreCase) && insert == lines.Count) insert = i;
                current = s;
                if (current.Equals(section, StringComparison.OrdinalIgnoreCase) && insert < 0) insert = lines.Count;
            }
            else if (current.Equals(section, StringComparison.OrdinalIgnoreCase) &&
                     Entry(lines[i], out var k, out _) && k.Equals(key, StringComparison.OrdinalIgnoreCase))
            {
                // Canonicalize every duplicate owned key, including repeated sections.
                // Unknown keys, comments, and sections stay in their original order.
                lines[i] = lines[i][..(lines[i].IndexOf('=') + 1)] + value;
                found = true;
            }
        }
        if (found) return;
        if (insert >= 0) lines.Insert(insert, key + "=" + value);
        else
        {
            if (lines.Count > 0 && lines[^1].Length != 0) lines.Add("");
            lines.Add("[" + section + "]");
            lines.Add(key + "=" + value);
        }
    }

    public override string ToString() => string.Join(newline, lines) + (trailingNewline ? newline : "");
}
