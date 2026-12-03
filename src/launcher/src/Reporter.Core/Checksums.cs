using System.Security.Cryptography;
using System.Text.RegularExpressions;

namespace Kja.Reporter;

public static class Checksums
{
    public static string Hash(ReadOnlySpan<byte> bytes) => Convert.ToHexStringLower(SHA256.HashData(bytes));
    public static string HashFile(string path)
    { LocalFiles.NoLinks(path); using var file = File.OpenRead(path); return Convert.ToHexStringLower(SHA256.HashData(file)); }
    public static bool IsHash(string value) => value.Length == 64 && value.All(char.IsAsciiHexDigit);
    public static void Verify(string path, string expected)
    {
        if (!IsHash(expected) || !CryptographicOperations.FixedTimeEquals(Convert.FromHexString(HashFile(path)), Convert.FromHexString(expected)))
            throw new IOException("SHA256 verification failed. No installer handoff is allowed.");
    }
    public static bool SafeName(string name) =>
        name.Length is > 0 and <= 100 && Regex.IsMatch(name, @"^[a-zA-Z0-9][a-zA-Z0-9._-]*$") &&
        !name.EndsWith('.') && !new[] { "CON", "PRN", "AUX", "NUL", "COM1", "COM2", "COM3", "COM4", "COM5", "COM6", "COM7", "COM8", "COM9", "LPT1", "LPT2", "LPT3", "LPT4", "LPT5", "LPT6", "LPT7", "LPT8", "LPT9" }.Contains(name.Split('.')[0].ToUpperInvariant());
    public static IReadOnlyDictionary<string, string> Parse(string text)
    {
        if (text.Length > 256 * 1024) throw new FormatException("Checksum file exceeds limit.");
        var result = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        foreach (string line in text.Split('\n'))
        {
            string row = line.TrimEnd('\r');
            if (string.IsNullOrWhiteSpace(row)) continue;
            var m = Regex.Match(row, @"^([a-fA-F0-9]{64}) [ *]([a-zA-Z0-9][a-zA-Z0-9._-]*)$");
            if (!m.Success || !SafeName(m.Groups[2].Value) || !result.TryAdd(m.Groups[2].Value, m.Groups[1].Value.ToLowerInvariant()))
                throw new FormatException("Invalid, duplicate or unsafe checksum entry.");
        }
        if (result.Count == 0) throw new FormatException("No checksums found.");
        return result;
    }
}
