// Nexus Mods support for the Kotor Academy downloader.
//
// Parts of this file are adapted from Wabbajack (https://github.com/wabbajack-tools/wabbajack), Copyright (C) the Wabbajack
// contributors, licensed under the GNU General Public License version 3:
//   - Wabbajack.DTOs/DownloadStates/ManualDownloadUrls.cs   (the per-file download page a free account is sent to)
//   - Wabbajack.Downloaders.Nexus/NexusDownloader.cs         (Premium = automatic link, otherwise the site's own page)
// This program as a whole is therefore distributed under the GNU General Public License, version 3 or (at your option) any later
// version. See LICENSE-GPL-3.0.txt and THIRD_PARTY_NOTICES.md next to the source.
using System.Collections.Concurrent;
using System.Reflection;
using System.Net.Http.Json;
using System.Text.Json;
using System.Text.RegularExpressions;

namespace KJA.Downloader;

/// <summary>One file on Nexus Mods. FileId 0 = not known (the mod's Files tab is the best page then).</summary>
public sealed record NexusRef(string Domain, int GameId, long ModId, long FileId)
{
    /// <summary>The file's own page: the slow / fast download choice for exactly this file, one click from the download.
    /// (Nexus's DownloadPopUp widget address redirects here.)</summary>
    public string Page => FileId > 0 ? $"https://www.nexusmods.com/{Domain}/mods/{ModId}?tab=files&file_id={FileId}"
                                     : $"https://www.nexusmods.com/{Domain}/mods/{ModId}?tab=files";
}

public static class Nexus
{
    /// <summary>Nexus game domain -> numeric game id, for the games this project downloads from.</summary>
    static readonly Dictionary<string, int> GameIds = new(StringComparer.OrdinalIgnoreCase) { ["kotor"] = 234, ["kotor2"] = 198 };
    static readonly Regex Cdn = new(@"cf-files\.nexusmods\.com/cdn/(?<g>\d+)/(?<mod>\d+)/", RegexOptions.IgnoreCase);
    static readonly Regex ModPage = new(@"nexusmods\.com/(?<d>[a-z0-9]+)/mods/(?<mod>\d+)(?:[^#]*?[?&]file_id=(?<f>\d+))?", RegexOptions.IgnoreCase);
    static readonly ConcurrentDictionary<string, NexusRef> known = new();   // archive sha256 -> file, once looked up

    public static bool IsNexus(ArchiveItem a) => a.Page.Contains("nexusmods.com", StringComparison.OrdinalIgnoreCase);

    /// <summary>What the catalog row itself says (old CDN link or mod page, with or without file_id).</summary>
    public static NexusRef? Parse(ArchiveItem a)
    {
        if (!IsNexus(a)) return null;
        var m = Cdn.Match(a.Page);
        if (m.Success)
        {
            int g = int.Parse(m.Groups["g"].Value);
            var d = GameIds.FirstOrDefault(kv => kv.Value == g).Key;
            return d == null ? null : new NexusRef(d, g, long.Parse(m.Groups["mod"].Value), 0);
        }
        m = ModPage.Match(a.Page);
        if (!m.Success) return null;
        var dom = m.Groups["d"].Value.ToLowerInvariant();
        return new NexusRef(dom, GameIds.GetValueOrDefault(dom), long.Parse(m.Groups["mod"].Value), m.Groups["f"].Success ? long.Parse(m.Groups["f"].Value) : 0);
    }

    /// <summary>The best reference known so far (after <see cref="ResolveAsync"/>: with the file id).</summary>
    public static NexusRef? Lookup(ArchiveItem a) => known.TryGetValue(a.Sha256, out var r) ? r : Parse(a);

    /// <summary>0.1.16: Nexus Mods' API policy asks every application to name itself on each API request (Application-Name and
    /// Application-Version headers). Sent on the one API request kja-dl makes (the public GraphQL file lookup); still no key, no sign-in.</summary>
    const string AppName = "KotorAcademySetup";
    static readonly string AppVersion = (typeof(Nexus).Assembly.GetCustomAttribute<AssemblyInformationalVersionAttribute>()?.InformationalVersion
                                         ?? typeof(Nexus).Assembly.GetName().Version?.ToString(3) ?? "0.0.0").Split('+')[0];

    const string FilesQuery = "query($m:ID!,$g:ID!){modFiles(modId:$m,gameId:$g){fileId uri sizeInBytes}}";

    /// <summary>Finds the file id of every Nexus row through Nexus's public GraphQL API (no sign-in): the file whose stored name is
    /// exactly the archive's name. Rows that cannot be matched keep what the catalog says.</summary>
    public static async Task ResolveAsync(HttpClient http, IEnumerable<ArchiveItem> items, CancellationToken ct)
    {
        var todo = items.Where(a => !known.ContainsKey(a.Sha256)).Select(a => (a, r: Parse(a))).Where(x => x.r is { GameId: > 0 }).ToList();
        foreach (var grp in todo.GroupBy(x => (x.r!.GameId, x.r.ModId)))
        {
            try
            {
                using var req = new HttpRequestMessage(HttpMethod.Post, "https://api.nexusmods.com/v2/graphql")
                {
                    Content = JsonContent.Create(new { query = FilesQuery, variables = new { m = grp.Key.ModId.ToString(), g = grp.Key.GameId.ToString() } })
                };
                req.Headers.Add("Application-Name", AppName);
                req.Headers.Add("Application-Version", AppVersion);
                using var resp = await http.SendAsync(req, ct);
                if (!resp.IsSuccessStatusCode) continue;
                using var doc = JsonDocument.Parse(await resp.Content.ReadAsStringAsync(ct));
                if (!doc.RootElement.TryGetProperty("data", out var data) || !data.TryGetProperty("modFiles", out var files) || files.ValueKind != JsonValueKind.Array) continue;
                foreach (var (a, r) in grp)
                {
                    long id = 0;
                    foreach (var f in files.EnumerateArray())
                    {
                        if (f.GetProperty("uri").GetString() != a.FileName) continue;
                        id = f.GetProperty("fileId").GetInt64();
                        if (f.TryGetProperty("sizeInBytes", out var s) && s.ValueKind == JsonValueKind.String && s.GetString() == a.Bytes.ToString()) break;
                    }
                    if (id > 0) known[a.Sha256] = r! with { FileId = id };
                }
            }
            catch (Exception e) when (e is HttpRequestException or JsonException or KeyNotFoundException or InvalidOperationException
                                      || (e is OperationCanceledException && !ct.IsCancellationRequested)) { }   // 0.4: a time-out keeps the catalog's page
        }
    }
}
