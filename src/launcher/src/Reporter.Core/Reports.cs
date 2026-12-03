using System.IO.Compression;
using System.Text;
using System.Text.Json;

namespace Kja.Reporter;

public sealed record ReportDraft(string Title, string Category, string Description, string Steps);
public sealed record LogExcerpt(string Source, string Text);
public sealed record ReportContext(string Build, string ManifestSha256, string Campaign, string Module,
    string Mode, string LatestSave, string Os, string Gpu, long RamGiB, IReadOnlyList<LogExcerpt> Logs);
public sealed record ScreenshotInfo(string File, string Sha256, int Bytes);
public sealed record ReportDocument(int Schema, ReportDraft Report, ReportContext Context, ScreenshotInfo? Screenshot);

// Immutable wire snapshot: UI cannot mutate already reviewed text/attachment bytes.
public sealed class FrozenReport
{
    public string Title { get; }
    public string Markdown { get; }
    public string Json { get; }
    public IReadOnlyList<string> Labels { get; }
    private readonly byte[]? screenshot;
    public byte[]? ScreenshotPng => screenshot?.ToArray();
    internal FrozenReport(string title, string markdown, string json, IEnumerable<string> labels, byte[]? png)
    { Title = title; Markdown = markdown; Json = json; Labels = Array.AsReadOnly(labels.ToArray()); screenshot = png?.ToArray(); }
}

public static class ReportFactory
{
    public static readonly string[] Categories = ["Gameplay", "UI", "Graphics", "Audio", "Save / Load", "Crash", "Other"];
    public static FrozenReport Freeze(ReportDraft draft, ReportContext context, PrivacyScrubber scrubber, byte[]? sanitizedPng = null)
    {
        if (string.IsNullOrWhiteSpace(draft.Description)) throw new ArgumentException("Describe the problem.");
        if (!Categories.Contains(draft.Category)) throw new ArgumentException("Choose a category.");
        if (draft.Title.Length > 100 || draft.Description.Length > 6000 || draft.Steps.Length > 6000)
            throw new ArgumentException("Report text exceeds the visible field limit.");
        if (context.Campaign is not ("K1" or "K2" or "Unknown") || context.Mode is not ("JKA" or "KOTOR" or "Unknown"))
            throw new ArgumentException("Unknown campaign or mode.");
        if (sanitizedPng != null && (sanitizedPng.Length > 4 * 1024 * 1024 || sanitizedPng.Length < 8 ||
            !sanitizedPng.AsSpan(0, 8).SequenceEqual(new byte[] { 137,80,78,71,13,10,26,10 })))
            throw new ArgumentException("Screenshot must be a re-encoded PNG up to 4 MiB.");
        string S(string? value) => scrubber.Scrub(value);
        var report = new ReportDraft(S(string.IsNullOrWhiteSpace(draft.Title) ? "Bug report" : draft.Title).Replace("\r", "").Replace("\n", " "),
            draft.Category, S(draft.Description), S(draft.Steps));
        var clean = context with { Build = S(context.Build), ManifestSha256 = S(context.ManifestSha256), Module = S(context.Module),
            LatestSave = S(context.LatestSave), Os = S(context.Os), Gpu = S(context.Gpu),
            Logs = Array.AsReadOnly(context.Logs.Select(l => new LogExcerpt(S(l.Source), S(l.Text))).ToArray()) };
        var image = sanitizedPng == null ? null : new ScreenshotInfo("screenshot.png", Checksums.Hash(sanitizedPng), sanitizedPng.Length);
        string json = JsonSerializer.Serialize(new ReportDocument(1, report, clean, image), new JsonSerializerOptions { WriteIndented = true });
        var body = new StringBuilder();
        body.AppendLine("## Description").AppendLine(report.Description).AppendLine("\n## Category").AppendLine(report.Category)
            .AppendLine("\n## Steps to reproduce").AppendLine(report.Steps).AppendLine("\n## Automatic context")
            .AppendLine($"Build: {clean.Build}\nManifest SHA256: {clean.ManifestSha256}\nCampaign: {clean.Campaign}\nModule: {clean.Module}\nMode: {clean.Mode}\nLatest save: {clean.LatestSave}\nOS: {clean.Os}\nGPU: {clean.Gpu}\nRAM GiB: {clean.RamGiB}");
        foreach (var log in clean.Logs)
            body.AppendLine("\n### " + log.Source).AppendLine("~~~~text").AppendLine(log.Text.Replace("~~~~", "[fence]")).AppendLine("~~~~");
        if (image != null) body.AppendLine($"\nOptional screenshot: screenshot.png ({image.Bytes} bytes), SHA256 {image.Sha256}");
        body.AppendLine("\nGenerated with the KJA reporter. Player reviewed this text and any attachment before delivery.");
        if (body.Length > 55000) throw new ArgumentException("Report exceeds GitHub issue text budget; reduce log lines.");
        var labels = new List<string> { "bug" };
        if (clean.Campaign != "Unknown") labels.Add(clean.Campaign.ToLowerInvariant());
        if (clean.Mode == "JKA") labels.Add("jka-mode");
        if (report.Category == "Crash") labels.Add("crash");
        return new(report.Title, body.ToString(), json, labels, sanitizedPng);
    }
}

public static class IssueUrl
{
    public const string Repository = "CrispyW0nton/Kotor-Academy-Expanded-Galaxy";
    public static string Build(FrozenReport report)
    {
        // Browser command lines / URLs are bounded. Full report always lives in the bundle.
        string body = report.Markdown.Length <= 500 ? report.Markdown :
            "Please attach kja-report.zip from the folder opened by the reporter. It contains the full reviewed report and optional screenshot.\n\n" +
            report.Markdown[..Math.Min(350, report.Markdown.Length)] + "\n[Full report in bundle]";
        string Query(string key, string value) => key + "=" + Uri.EscapeDataString(value);
        string result = $"https://github.com/{Repository}/issues/new?" +
            string.Join("&", Query("template", "kja_bug_report.md"), Query("title", report.Title),
                Query("labels", string.Join(",", report.Labels)), Query("body", body));
        // Worst-case Unicode percent encoding can exceed a Windows browser launch budget.
        if (result.Length > 7000)
            result = $"https://github.com/{Repository}/issues/new?template=kja_bug_report.md&labels=" +
                Uri.EscapeDataString(string.Join(",", report.Labels)) + "&body=" + Uri.EscapeDataString("Attach kja-report.zip from the reporter folder.");
        return result;
    }
}

public static class BundleWriter
{
    public static string Write(FrozenReport report, string outputRoot)
    {
        LocalFiles.NoLinks(outputRoot);
        Directory.CreateDirectory(outputRoot);
        string folder = Path.Combine(outputRoot, "report-" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(folder);
        string zipPath = Path.Combine(folder, "kja-report.zip");
        using (var stream = new FileStream(zipPath, FileMode.CreateNew, FileAccess.Write))
        using (var archive = new ZipArchive(stream, ZipArchiveMode.Create))
        {
            void Add(string name, byte[] data)
            { using var entry = archive.CreateEntry(name, CompressionLevel.Optimal).Open(); entry.Write(data); }
            Add("report.md", Encoding.UTF8.GetBytes(report.Markdown));
            Add("context.json", Encoding.UTF8.GetBytes(report.Json));
            if (report.ScreenshotPng is byte[] png) Add("screenshot.png", png);
        }
        return folder;
    }
}
