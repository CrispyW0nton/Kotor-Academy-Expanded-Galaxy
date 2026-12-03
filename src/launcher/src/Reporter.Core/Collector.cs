using System.Text;
using System.Text.Json;

namespace Kja.Reporter;

public sealed record CollectionPlan(string GameRoot, string ManifestRelativePath, IReadOnlyDictionary<string, string> LogPaths,
    string SavesRelativePath, int TailLines = 80);
public sealed record SessionContext(string Campaign = "Unknown", string Module = "Unknown", string Mode = "Unknown");
public sealed record HardwareContext(string Os, string Gpu, long RamGiB);

public static class ContextCollector
{
    public static ReportContext Collect(CollectionPlan plan, SessionContext session, HardwareContext hardware, PrivacyScrubber scrubber)
    {
        if (plan.TailLines is < 0 or > 200 || plan.LogPaths.Count > 3) throw new ArgumentException("Log budget is 0–200 lines for at most three logs.");
        string build = "Unknown", manifest = "Unavailable";
        try
        {
            var bytes = LocalFiles.ReadBounded(LocalFiles.Under(plan.GameRoot, plan.ManifestRelativePath), 2 * 1024 * 1024);
            manifest = Checksums.Hash(bytes);
            using var json = JsonDocument.Parse(bytes);
            if (json.RootElement.TryGetProperty("manifest_sha256", out var manifestField) &&
                manifestField.ValueKind == JsonValueKind.String && Checksums.IsHash(manifestField.GetString()!))
                manifest = manifestField.GetString()!.ToLowerInvariant();
            // Extract only a build/version scalar. Never attach the manifest or account/config data.
            foreach (string key in new[] { "version", "build" })
                if (json.RootElement.TryGetProperty(key, out var value) && value.ValueKind == JsonValueKind.String)
                { build = value.GetString()!; break; }
        }
        catch (Exception e) when (e is IOException or UnauthorizedAccessException or JsonException or ArgumentException) { }
        var logs = new List<LogExcerpt>();
        foreach (var (role, relative) in plan.LogPaths)
        {
            if (role is not ("KJA" or "bridge" or "JA") || !relative.EndsWith(".log", StringComparison.OrdinalIgnoreCase))
                throw new ArgumentException("Only explicit KJA, bridge and JA .log paths may be collected.");
            string excerpt;
            try { excerpt = Tail(LocalFiles.Under(plan.GameRoot, relative), plan.TailLines); }
            catch (Exception e) when (e is IOException or UnauthorizedAccessException or ArgumentException) { excerpt = "[unavailable]"; }
            logs.Add(new(role, scrubber.Scrub(excerpt)));
        }
        string save = "Unavailable";
        try
        {
            string root = LocalFiles.Under(plan.GameRoot, plan.SavesRelativePath);
            // Names/timestamps only, no save contents and no recursion. Cap metadata enumeration.
            var candidates = new DirectoryInfo(root).EnumerateDirectories().Take(1000)
                .Where(d => (d.Attributes & FileAttributes.ReparsePoint) == 0);
            DateTime Modified(DirectoryInfo d)
            {
                DateTime newest = d.LastWriteTimeUtc;
                foreach (string name in new[] { "savegame.sav", "savenfo.res" })
                {
                    var file = new FileInfo(Path.Combine(d.FullName, name));
                    if (file.Exists && (file.Attributes & FileAttributes.ReparsePoint) == 0 && file.LastWriteTimeUtc > newest)
                        newest = file.LastWriteTimeUtc;
                }
                return newest;
            }
            save = candidates.OrderByDescending(Modified).FirstOrDefault()?.Name ?? "None";
        }
        catch (Exception e) when (e is IOException or UnauthorizedAccessException or ArgumentException) { }
        return new(scrubber.Scrub(build), manifest, session.Campaign, scrubber.Scrub(session.Module), session.Mode,
            scrubber.Scrub(save), scrubber.Scrub(hardware.Os), scrubber.Scrub(hardware.Gpu), hardware.RamGiB, logs.AsReadOnly());
    }
    public static string Tail(string path, int lines)
    {
        if (lines is < 0 or > 200) throw new ArgumentException("Invalid tail line count.");
        if (lines == 0) return "";
        LocalFiles.NoLinks(path);
        using var file = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete);
        int length = (int)Math.Min(file.Length, 64 * 1024);
        bool partial = file.Length > length;
        file.Seek(-length, SeekOrigin.End);
        byte[] bytes = new byte[length]; int read = 0, count;
        while (read < length && (count = file.Read(bytes, read, length - read)) > 0) read += count;
        string text = Encoding.UTF8.GetString(bytes, 0, read).Replace("\r\n", "\n");
        if (partial) { int newline = text.IndexOf('\n'); text = newline < 0 ? "" : text[(newline + 1)..]; }
        return string.Join("\n", text.TrimEnd('\n').Split('\n').TakeLast(lines));
    }
}
