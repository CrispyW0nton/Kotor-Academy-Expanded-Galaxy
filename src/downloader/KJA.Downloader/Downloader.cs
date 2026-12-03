using System.Collections.Concurrent;

namespace KJA.Downloader;

public sealed class DownloadOptions
{
    /// <summary>Parallel plain downloads (GitHub, Dropbox, Mega).</summary>
    public int DirectParallel { get; init; } = 3;
    /// <summary>Parallel Deadly Stream guest downloads (kept low to be polite to the site).</summary>
    public int DeadlyStreamParallel { get; init; } = 2;
    /// <summary>Try Deadly Stream guest downloads before asking the player to click.</summary>
    public bool DeadlyStreamGuest { get; init; } = true;
    /// <summary>The player's own Nexus personal API key, when they gave one. A Premium account then needs no clicks for Nexus files.</summary>
    public string? NexusKey { get; init; }
}

/// <summary>Fetches every archive the build needs into one folder. Automatic routes run first; whatever needs the player's click
/// (Nexus, sign-in walls, changed pages) is returned for <see cref="BrowserQueueForm"/>.</summary>
public sealed class Downloader : IDisposable
{
    readonly HttpClient http = HttpFetcher.CreateClient();
    public void Dispose() => http.Dispose();

    public async Task<List<ArchiveItem>> RunAutomaticAsync(IEnumerable<ArchiveItem> all, string dir, DownloadOptions opt,
                                                          IProgress<ItemStatus>? progress, CancellationToken ct)
    {
        Directory.CreateDirectory(dir);
        var items = all.Where(a => a.Route != Route.Provided).ToList();
        var present = await PresentAsync(items, dir, progress, ct);
        var todo = items.Where(a => !present.Contains(a)).ToList();
        var needs = new ConcurrentBag<ArchiveItem>();
        var fetcher = new HttpFetcher(http); var ds = new DeadlyStreamFetcher(http, fetcher); var mega = new MegaFetcher();

        async Task Run(IEnumerable<ArchiveItem> list, int parallel, Func<ArchiveItem, Task<string?>> fetch)
        {
            await Parallel.ForEachAsync(list, new ParallelOptions { MaxDegreeOfParallelism = parallel, CancellationToken = ct }, async (a, c) =>
            {
                progress?.Report(new ItemStatus(a, ItemState.Downloading));
                string? why;
                try { why = await fetch(a); } catch (Exception e) when (!c.IsCancellationRequested) { why = e.Message; }
                if (why == null) progress?.Report(new ItemStatus(a, ItemState.Done, a.Bytes));
                else { needs.Add(a); progress?.Report(new ItemStatus(a, ItemState.NeedsBrowser, 0, why)); }
            });
        }
        var direct = todo.Where(a => a.Route == Route.Direct).ToList();
        var megas = todo.Where(a => a.Route == Route.Mega).ToList();
        var dss = todo.Where(a => a.Route == Route.DeadlyStream).ToList();
        var nexus = todo.Where(a => a.Route == Route.Browser && Nexus.IsNexus(a)).ToList();
        if (nexus.Count > 0) await Nexus.ResolveAsync(http, nexus, ct);   // file ids, so each page is one click from its download
        var nexusAuto = !string.IsNullOrWhiteSpace(opt.NexusKey) && nexus.Count > 0;
        foreach (var a in todo.Where(a => (a.Route == Route.Browser && !(nexusAuto && nexus.Contains(a))) || (a.Route == Route.DeadlyStream && !opt.DeadlyStreamGuest)))
        { needs.Add(a); progress?.Report(new ItemStatus(a, ItemState.NeedsBrowser, 0, Nexus.IsNexus(a) ? "press Slow download on the file's Nexus page" : "needs a click on the site's own page")); }
        async Task NexusPremium()
        {
            if (!nexusAuto) return;
            var (left, _) = await NexusApi.FetchAllAsync(http, opt.NexusKey!, nexus, dir, progress, ct);
            foreach (var (a, why) in left) { needs.Add(a); progress?.Report(new ItemStatus(a, ItemState.NeedsBrowser, 0, why)); }
        }
        await Task.WhenAll(
            Run(direct, opt.DirectParallel, a => Catalog.DirectUrl(a) is { } u ? fetcher.FetchAsync(a, u, dir, progress, ct) : Task.FromResult<string?>("no direct link")),
            Run(megas, 1, a => mega.FetchAsync(a, dir, progress, ct)),
            opt.DeadlyStreamGuest ? Run(dss, opt.DeadlyStreamParallel, a => ds.FetchPoliteAsync(a, dir, progress, ct)) : Task.CompletedTask,
            NexusPremium());
        return items.Where(needs.Contains).ToList();   // catalog order
    }

    /// <summary>Archives already in the folder: by exact name, or any file of the same size and checksum (e.g. downloaded by hand
    /// under another name; Setup finds archives by checksum, so it is left where it is).</summary>
    static async Task<HashSet<ArchiveItem>> PresentAsync(List<ArchiveItem> items, string dir, IProgress<ItemStatus>? progress, CancellationToken ct)
    {
        var done = new HashSet<ArchiveItem>();
        var bySize = Directory.EnumerateFiles(dir).Where(f => !f.EndsWith(".kjapart")).GroupBy(f => new FileInfo(f).Length).ToDictionary(g => g.Key, g => g.ToList());
        var hashed = new Dictionary<string, string>();
        foreach (var a in items)
        {
            if (!bySize.TryGetValue(a.Bytes, out var cands)) continue;
            foreach (var f in cands.OrderBy(f => Path.GetFileName(f) == a.FileName ? 0 : 1))
            {
                if (!hashed.TryGetValue(f, out var sha)) hashed[f] = sha = await Files.Sha256Async(f, ct);
                if (sha == a.Sha256) { done.Add(a); progress?.Report(new ItemStatus(a, ItemState.AlreadyPresent, a.Bytes, Path.GetFileName(f))); break; }
            }
        }
        return done;
    }
}
