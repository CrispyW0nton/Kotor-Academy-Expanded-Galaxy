// Nexus Mods support for the Kotor Academy downloader.
//
// Parts of this file are adapted from Wabbajack (https://github.com/wabbajack-tools/wabbajack), Copyright (C) the Wabbajack
// contributors, licensed under the GNU General Public License version 3:
//   - Wabbajack.DTOs/DownloadStates/ManualDownloadUrls.cs   (the per-file download page a free account is sent to)
//   - Wabbajack.Networking.NexusApi/NexusApi.cs, Endpoints.cs (validate / download_link calls and their headers)
//   - Wabbajack.Downloaders.Nexus/NexusDownloader.cs         (Premium = automatic link, otherwise the site's own page)
// This program as a whole is therefore distributed under the GNU General Public License, version 3 or (at your option) any later
// version. See LICENSE-GPL-3.0.txt and THIRD_PARTY_NOTICES.md next to the source.
using System.Collections.Concurrent;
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
                using var resp = await http.PostAsJsonAsync("https://api.nexusmods.com/v2/graphql",
                    new { query = FilesQuery, variables = new { m = grp.Key.ModId.ToString(), g = grp.Key.GameId.ToString() } }, ct);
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

/// <summary>Nexus's API with the player's own personal API key. Premium accounts get a direct link for every file, so their Nexus
/// downloads need no clicks; other accounts are refused by Nexus and use the site's own page. The key is only ever sent to
/// api.nexusmods.com, in the request header, and is never written to disk or to the log.</summary>
public sealed class NexusApi(HttpClient http, string key)
{
    HttpRequestMessage Message(string path)
    {
        var msg = new HttpRequestMessage(HttpMethod.Get, "https://api.nexusmods.com/" + path);
        msg.Headers.Add("apikey", key);
        msg.Headers.Add("Application-Name", "KotorAcademySetup");
        msg.Headers.Add("Application-Version", "0.4");
        msg.Headers.Accept.ParseAdd("application/json");
        return msg;
    }

    /// <summary>(key accepted, account is Premium, account name).</summary>
    public async Task<(bool Ok, bool Premium, string? Name)> ValidateAsync(CancellationToken ct)
    {
        using var resp = await http.SendAsync(Message("v1/users/validate.json"), ct);
        if (!resp.IsSuccessStatusCode) return (false, false, null);
        using var doc = JsonDocument.Parse(await resp.Content.ReadAsStringAsync(ct));
        var root = doc.RootElement;
        bool premium = root.TryGetProperty("is_premium", out var p) && p.ValueKind == JsonValueKind.True;
        return (true, premium, root.TryGetProperty("name", out var n) ? n.GetString() : null);
    }

    /// <summary>A direct link for the file, or null when Nexus gives none (not Premium, file removed, ...).</summary>
    public async Task<string?> DownloadLinkAsync(NexusRef r, CancellationToken ct)
    {
        if (r.FileId <= 0) return null;
        using var resp = await http.SendAsync(Message($"v1/games/{r.Domain}/mods/{r.ModId}/files/{r.FileId}/download_link.json"), ct);
        if (!resp.IsSuccessStatusCode) return null;
        using var doc = JsonDocument.Parse(await resp.Content.ReadAsStringAsync(ct));
        if (doc.RootElement.ValueKind != JsonValueKind.Array) return null;
        foreach (var e in doc.RootElement.EnumerateArray())
            if (e.TryGetProperty("URI", out var u) && u.GetString() is { Length: > 0 } s) return s;
        return null;
    }

    /// <summary>Downloads every Nexus item it can with the key. Returns the items still open (each with the reason) and a line for
    /// the player. Reports Downloading / Done; the caller reports what is left.</summary>
    public static async Task<(Dictionary<ArchiveItem, string> Left, string Message)> FetchAllAsync(HttpClient http, string key, IReadOnlyList<ArchiveItem> items, string dir,
                                                                                                  IProgress<ItemStatus>? progress, CancellationToken ct)
    {
        Dictionary<ArchiveItem, string> All(string why) => items.ToDictionary(a => a, _ => why);
        var api = new NexusApi(http, key.Trim());
        (bool ok, bool premium, string? name) v;
        try { v = await api.ValidateAsync(ct); }
        catch (Exception e) when (e is HttpRequestException or JsonException) { return (All("Nexus could not be reached"), "Nexus could not be reached: " + e.Message); }
        if (!v.ok) return (All("Nexus did not accept the API key"), "Nexus did not accept that API key.");
        if (!v.premium) return (All("the Nexus account is not Premium: press Slow download on the file's Nexus page"),
                                "This Nexus account is not Premium. Nexus only gives direct links to Premium members, so press Slow download on each file's page.");
        await Nexus.ResolveAsync(http, items, ct);
        var fetcher = new HttpFetcher(http); var left = new ConcurrentDictionary<ArchiveItem, string>();
        await Parallel.ForEachAsync(items, new ParallelOptions { MaxDegreeOfParallelism = 3, CancellationToken = ct }, async (a, c) =>
        {
            string? why;
            try
            {
                var link = Nexus.Lookup(a) is { } r ? await api.DownloadLinkAsync(r, c) : null;
                if (link == null) why = "Nexus gave no direct link for this file";
                else { progress?.Report(new ItemStatus(a, ItemState.Downloading)); why = await fetcher.FetchAsync(a, link, dir, progress, c); }
            }
            catch (Exception e) when (!c.IsCancellationRequested) { why = e.Message; }
            if (why == null) progress?.Report(new ItemStatus(a, ItemState.Done, a.Bytes)); else left[a] = why;
        });
        return (new Dictionary<ArchiveItem, string>(left), left.IsEmpty ? $"Nexus Premium ({v.name}): all Nexus files downloaded."
                                                                         : $"Nexus Premium ({v.name}): {items.Count - left.Count} downloaded, {left.Count} still need the page.");
    }
}
