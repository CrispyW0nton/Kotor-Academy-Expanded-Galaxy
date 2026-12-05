using System.Text;
using System.Text.RegularExpressions;

namespace KJA.Downloader;

/// <summary>How an archive is fetched.</summary>
public enum Route
{
    /// <summary>Shipped with the release; nothing to download.</summary>
    Provided,
    /// <summary>Plain HTTPS download (GitHub release asset / raw file / repo archive, Dropbox).</summary>
    Direct,
    /// <summary>Public Mega link, fetched with MegaApiClient.</summary>
    Mega,
    /// <summary>Deadly Stream file page: guest download first, browser window if the site wants a click or a sign-in.</summary>
    DeadlyStream,
    /// <summary>Needs the player's click on the site's own page (Nexus, GameFront, ...), inside the browser window.</summary>
    Browser,
}

/// <summary>One row of PLAYER_DOWNLOADS_v*.csv: the exact archive the build expects.</summary>
public sealed record ArchiveItem(string FileName, long Bytes, string Sha256, string Page)
{
    public Route Route => Catalog.RouteOf(this);
    public override string ToString() => $"{FileName} ({Bytes:N0} bytes, {Route})";
}

public static class Catalog
{
    /// <summary>Reads PLAYER_DOWNLOADS_v*.csv (columns: file name, bytes, sha256, download page).</summary>
    public static List<ArchiveItem> LoadCsv(string path)
    {
        var lines = File.ReadAllLines(path, Encoding.UTF8);
        var head = SplitCsv(lines[0].TrimStart('﻿')).Select(h => h.Trim().ToLowerInvariant()).ToList();
        int iName = head.IndexOf("file name"), iBytes = head.IndexOf("bytes"), iSha = head.IndexOf("sha256"), iPage = head.IndexOf("download page");
        if (iName < 0 || iBytes < 0 || iSha < 0 || iPage < 0) throw new InvalidDataException("unexpected PLAYER_DOWNLOADS columns");
        var items = new List<ArchiveItem>();
        foreach (var line in lines.Skip(1))
        {
            if (string.IsNullOrWhiteSpace(line)) continue;
            var f = SplitCsv(line);
            items.Add(new ArchiveItem(CleanName(f[iName]), long.Parse(f[iBytes]), f[iSha].Trim().ToLowerInvariant(), f[iPage].Trim()));
        }
        return items;
    }

    /// <summary>Reads Setup's list: a JSON array of {"name", "sha256", "bytes", "page"}.</summary>
    public static List<ArchiveItem> LoadList(string path)
    {
        using var doc = System.Text.Json.JsonDocument.Parse(File.ReadAllText(path, Encoding.UTF8));
        var items = new List<ArchiveItem>();
        foreach (var e in doc.RootElement.EnumerateArray())
            items.Add(new ArchiveItem(CleanName(e.GetProperty("name").GetString()!), e.GetProperty("bytes").GetInt64(),
                                      e.GetProperty("sha256").GetString()!.Trim().ToLowerInvariant(),
                                      e.TryGetProperty("page", out var p) && p.ValueKind == System.Text.Json.JsonValueKind.String ? p.GetString()!.Trim() : ""));
        return items;
    }

    /// <summary>A name copied from a web page may carry HTML entities (Vurt&amp;#39;s): the archive on disk has the plain character.</summary>
    static string CleanName(string n) => n.Contains('&') ? System.Net.WebUtility.HtmlDecode(n).Trim() : n.Trim();

    static List<string> SplitCsv(string line)
    {
        var res = new List<string>(); var sb = new StringBuilder(); bool q = false;
        for (int i = 0; i < line.Length; i++)
        {
            char c = line[i];
            if (q) { if (c == '"') { if (i + 1 < line.Length && line[i + 1] == '"') { sb.Append('"'); i++; } else q = false; } else sb.Append(c); }
            else if (c == '"') q = true;
            else if (c == ',') { res.Add(sb.ToString()); sb.Clear(); }
            else sb.Append(c);
        }
        res.Add(sb.ToString());
        return res;
    }

    public static Route RouteOf(ArchiveItem a)
    {
        if (!a.Page.StartsWith("http", StringComparison.OrdinalIgnoreCase)) return Route.Provided;
        var host = new Uri(a.Page).Host.ToLowerInvariant();
        if (new Uri(a.Page).IsLoopback) return Route.Direct;   // a local web server (rehearsals): the address is the file itself
        if (host.EndsWith("mega.nz") || host.EndsWith("mega.co.nz")) return Route.Mega;
        if (host.EndsWith("deadlystream.com")) return Route.DeadlyStream;
        if (host == "github.com" || host.EndsWith("dropbox.com") || host.EndsWith("githubusercontent.com")) return Route.Direct;
        return Route.Browser;   // nexusmods (incl. old cf-files CDN links, which need a signed link now), gamefront, anything else
    }

    static readonly Regex GhRepo = new(@"^https://github\.com/(?<o>[^/]+)/(?<r>[^/#?]+)/?$", RegexOptions.IgnoreCase);
    static readonly Regex GhTag = new(@"^https://github\.com/(?<o>[^/]+)/(?<r>[^/]+)/releases/tag/(?<t>[^/#?]+)", RegexOptions.IgnoreCase);
    static readonly Regex GhBlob = new(@"^https://github\.com/(?<o>[^/]+)/(?<r>[^/]+)/blob/(?<rest>.+)$", RegexOptions.IgnoreCase);
    static readonly Regex GhFile = new(@"^https://github\.com/[^/]+/[^/]+/(?:releases/download|raw|archive)/", RegexOptions.IgnoreCase);
    static readonly Regex RepoArchiveName =new(@"^(?<r>.+)-(?<c>[0-9a-f]{7,40})\.zip$", RegexOptions.IgnoreCase);

    /// <summary>The URL to fetch for a Direct item (null when the page does not map to a file).</summary>
    public static string? DirectUrl(ArchiveItem a)
    {
        var p = a.Page;
        Match m;
        if (GhFile.IsMatch(p)) return p;   // already a file link: release asset, raw file or archive
        if (new Uri(p).IsLoopback) return p;   // a local web server (rehearsals) serves the file itself
        if ((m = GhBlob.Match(p)).Success) return $"https://github.com/{m.Groups["o"]}/{m.Groups["r"]}/raw/{m.Groups["rest"]}";
        if ((m = GhTag.Match(p)).Success)
            return $"https://github.com/{m.Groups["o"]}/{m.Groups["r"]}/releases/download/{m.Groups["t"]}/{Uri.EscapeDataString(a.FileName)}";
        if ((m = GhRepo.Match(p)).Success)
        {
            var n = RepoArchiveName.Match(a.FileName);   // "<repo>-<commit>.zip" = GitHub's archive of that commit
            return n.Success ? $"https://codeload.github.com/{m.Groups["o"]}/{m.Groups["r"]}/zip/{n.Groups["c"]}" : null;
        }
        if (new Uri(p).Host.EndsWith("dropbox.com", StringComparison.OrdinalIgnoreCase))
        {
            var u = Regex.Replace(p, @"([?&])dl=0", "$1dl=1");
            return u.Contains("dl=1") ? u : u + (u.Contains('?') ? "&dl=1" : "?dl=1");
        }
        return p.Contains("githubusercontent.com") ? p : null;
    }

    /// <summary>The page the player sees in the browser window for a Browser / DeadlyStream item. For Nexus this is the file's own
    /// page (one click from the download) once <see cref="Nexus.ResolveAsync"/> has found the file id.</summary>
    /// <summary>0.1.11: the click page for a GitHub commit archive ("&lt;repo&gt;-&lt;commit&gt;.zip" given with the repo's page) is the tree at
    /// that commit, whose "Download ZIP" gives exactly that file; the repo's front page gives "&lt;repo&gt;-main.zip" (other bytes).</summary>
    static string? GitHubCommitPage(ArchiveItem a)
    {
        var m = GhRepo.Match(a.Page);
        if (!m.Success) return null;
        var n = RepoArchiveName.Match(a.FileName);
        return n.Success ? $"https://github.com/{m.Groups["o"]}/{m.Groups["r"]}/tree/{n.Groups["c"]}" : null;
    }

    public static string BrowserPage(ArchiveItem a) => Nexus.Lookup(a)?.Page ?? GitHubCommitPage(a) ?? a.Page;
}
