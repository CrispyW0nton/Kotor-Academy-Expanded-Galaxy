using System.Numerics;
using System.Text.RegularExpressions;

namespace Kja.Reporter;

public sealed class SemVersion : IComparable<SemVersion>
{
    private readonly BigInteger major, minor, patch;
    private readonly string[] prerelease;
    public string Text { get; }
    private SemVersion(string text, BigInteger major, BigInteger minor, BigInteger patch, string[] prerelease)
    { Text = text; this.major = major; this.minor = minor; this.patch = patch; this.prerelease = prerelease; }
    public static SemVersion Parse(string value)
    {
        var match = Regex.Match(value, @"\Av?(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)(?:-([0-9A-Za-z-]+(?:\.[0-9A-Za-z-]+)*))?(?:\+([0-9A-Za-z-]+(?:\.[0-9A-Za-z-]+)*))?\z",
            RegexOptions.CultureInvariant, TimeSpan.FromSeconds(1));
        if (!match.Success || value.Length > 128) throw new FormatException("Use a semantic version such as 1.2.3 or 1.2.3-beta.1.");
        string[] pre = match.Groups[4].Success ? match.Groups[4].Value.Split('.') : [];
        if (pre.Any(x => x.All(char.IsAsciiDigit) && x.Length > 1 && x[0] == '0')) throw new FormatException("Numeric prerelease identifier has a leading zero.");
        return new(value, BigInteger.Parse(match.Groups[1].Value), BigInteger.Parse(match.Groups[2].Value), BigInteger.Parse(match.Groups[3].Value), pre);
    }
    public int CompareTo(SemVersion? other)
    {
        if (other == null) return 1;
        foreach (int c in new[] { major.CompareTo(other.major), minor.CompareTo(other.minor), patch.CompareTo(other.patch) })
            if (c != 0) return c;
        if (prerelease.Length == 0) return other.prerelease.Length == 0 ? 0 : 1;
        if (other.prerelease.Length == 0) return -1;
        for (int i = 0; i < Math.Min(prerelease.Length, other.prerelease.Length); i++)
        {
            string a = prerelease[i], b = other.prerelease[i];
            bool na = a.All(char.IsAsciiDigit), nb = b.All(char.IsAsciiDigit);
            int c = na && nb ? BigInteger.Parse(a).CompareTo(BigInteger.Parse(b)) :
                na != nb ? (na ? -1 : 1) : string.CompareOrdinal(a, b);
            if (c != 0) return c;
        }
        return prerelease.Length.CompareTo(other.prerelease.Length);
    }
}
