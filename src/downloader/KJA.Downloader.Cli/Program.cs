using System.Text;
using System.Text.Json;
using KJA.Downloader;

// Machine interface (Setup drives this):
//   kja-dl --list <list.json> | --csv <PLAYER_DOWNLOADS.csv>  --dest <archive dir>  [--report <report.json>] [--json] [--no-browser]
//          [--route direct,mega,deadlystream,browser] [--only <name part>] [--max <n>] [--nexus-key-file <file>]
//   --nexus-key-file: a text file holding the player's own Nexus personal API key (or the KJA_NEXUS_APIKEY environment variable).
//     With a Premium account the Nexus files then download without clicks. The key is never printed, logged or stored.
//   list.json = [{"name": "...", "sha256": "...", "bytes": 123, "page": "https://..."}]
//   --json: one JSON object per line on stdout, flushed:
//     {"event":"queued|progress|verified|needs-click|window-open|waiting-for-clicks|failed|done","name":..,"bytes":..,"total":..,"route":..,"reason":..}
//   0.4: the click window opens at the FIRST needs-click (event window-open comes just before it) while the automatic routes carry
//   on; later needs-click files join the same window. When the automatic part is over and files still wait for the player, one
//   waiting-for-clicks event says how many ("missing"); the program then waits, without a time limit, until the window closes.
//   An automatic download that gets no data for 60 seconds is retried from where it stopped; after 5 stalls the file goes to the window.
//   Exit code: 0 = every archive verified, 2 = some missing (the report lists them with the reason), 1 = could not start.
// By hand:
//   kja-dl classify <PLAYER_DOWNLOADS.csv>
//   kja-dl get <PLAYER_DOWNLOADS.csv> <archive dir> [--route r,r] [--only text] [--max n] [--browser] [--probe]
string? Opt(string k) { int i = Array.IndexOf(args, k); return i >= 0 && i + 1 < args.Length ? args[i + 1] : null; }
Console.OutputEncoding = new UTF8Encoding(false);
// A slow or unstable connection can raise the stall limit (seconds without any data before a download is retried): KJA_DL_STALL_SECONDS
if (int.TryParse(Environment.GetEnvironmentVariable("KJA_DL_STALL_SECONDS"), out var stallSeconds) && stallSeconds is >= 5 and <= 3600) HttpFetcher.StallLimit = TimeSpan.FromSeconds(stallSeconds);

string? NexusKey()
{
    try { if (Opt("--nexus-key-file") is { } f && File.Exists(f)) return File.ReadLines(f).FirstOrDefault()?.Trim(); } catch (IOException) { }
    return Environment.GetEnvironmentVariable("KJA_NEXUS_APIKEY") is { Length: > 0 } k ? k.Trim() : null;
}
if (Opt("--dest") is { } dest) return await Machine(dest);

if (args.Length < 2) { Console.WriteLine("usage: kja-dl --list <json> | --csv <csv> --dest <dir> [--report <json>] [--json] [--no-browser]\n       kja-dl classify <csv> | get <csv> <dir> [--route r,r] [--only text] [--max n] [--browser]"); return 1; }
var items = Catalog.LoadCsv(args[1]);

if (args[0] == "classify")
{
    foreach (var g in items.GroupBy(a => a.Route)) Console.WriteLine($"{g.Key,-13} {g.Count(),4} archives  {g.Sum(a => a.Bytes) / 1e9,6:N2} GB");
    using (var http = HttpFetcher.CreateClient()) await Nexus.ResolveAsync(http, items.Where(Nexus.IsNexus), CancellationToken.None);
    foreach (var a in items.Where(a => a.Route is Route.Direct or Route.Browser))
        Console.WriteLine($"  {a.Route,-8} {a.FileName}  ->  {(a.Route == Route.Direct ? Catalog.DirectUrl(a) ?? "(no direct link)" : Catalog.BrowserPage(a))}");
    return 0;
}
if (args[0] != "get" || args.Length < 3) return 1;
var dir = args[2];
var pick = Filter(items);
Console.WriteLine($"{pick.Count} archives, {pick.Sum(a => a.Bytes) / 1e6:N0} MB -> {dir}");
var progress = new Progress<ItemStatus>(s =>
{
    if (s.State is ItemState.Downloading && s.BytesDone > 0) return;
    Console.WriteLine($"{DateTime.Now:HH:mm:ss} {s.State,-14} {s.Item.FileName}{(s.Detail != null ? "  - " + s.Detail : "")}");
});
HttpFetcher.ProbeOnly = args.Contains("--probe");
using var dl = new Downloader();
var t0 = DateTime.Now;
var needs = await dl.RunAutomaticAsync(pick, dir, new DownloadOptions { NexusKey = NexusKey() }, progress, CancellationToken.None);
Console.WriteLine($"automatic part done in {(DateTime.Now - t0).TotalSeconds:N0} s; {needs.Count} need a click");
if (needs.Count > 0 && args.Contains("--browser"))
{
    var left = await BrowserQueueForm.ShowQueueAsync(needs, dir, progress);
    Console.WriteLine($"browser window closed; {left.Count} still missing");
}
return 0;

List<ArchiveItem> Filter(List<ArchiveItem> all)
{
    var routes = Opt("--route")?.Split(',').Select(r => Enum.Parse<Route>(r, true)).ToHashSet();
    return all.Where(a => (routes == null || routes.Contains(a.Route)) && (Opt("--only") is not { } o || a.FileName.Contains(o, StringComparison.OrdinalIgnoreCase)))
              .Take(int.TryParse(Opt("--max"), out var mx) ? mx : int.MaxValue).ToList();
}

async Task<int> Machine(string destDir)
{
    bool json = args.Contains("--json");
    destDir = Path.GetFullPath(destDir);
    var gate = new object();
    void Emit(string ev, ArchiveItem? a, long bytes = 0, string? reason = null, Dictionary<string, object?>? extra = null)
    {
        lock (gate)
        {
            if (json)
            {
                var o = new Dictionary<string, object?> { ["event"] = ev, ["name"] = a?.FileName, ["bytes"] = bytes, ["total"] = a?.Bytes ?? 0,
                                                          ["route"] = a?.Route.ToString().ToLowerInvariant(), ["reason"] = reason };
                if (extra != null) foreach (var kv in extra) o[kv.Key] = kv.Value;
                Console.Out.WriteLine(JsonSerializer.Serialize(o));
            }
            else if (ev != "progress") Console.Out.WriteLine($"{DateTime.Now:HH:mm:ss} {ev,-11} {a?.FileName}{(reason != null ? "  - " + reason : "")}");
            Console.Out.Flush();
        }
    }

    List<ArchiveItem> todo;
    try
    {
        var all = Opt("--list") is { } lp ? Catalog.LoadList(lp) : Opt("--csv") is { } cp ? Catalog.LoadCsv(cp) : throw new ArgumentException("give --list <json> or --csv <csv>");
        todo = Filter(all).Where(a => a.Route != Route.Provided).ToList();
        Directory.CreateDirectory(destDir);
    }
    catch (Exception e) { Emit("failed", null, 0, "could not start: " + e.Message); return 1; }

    // per archive: how it ended (null = verified) and how it got there
    var reason = todo.ToDictionary(a => a, a => (string?)"not downloaded");
    var how = new Dictionary<ArchiveItem, string>();
    var lastTick = new Dictionary<ArchiveItem, long>();
    LiveQueue? live = null; var late = new List<ArchiveItem>(); bool noBrowser = args.Contains("--no-browser");
    Sink sink = null!;
    sink = new Sink(s =>
    {
        var a = s.Item;
        switch (s.State)
        {
            case ItemState.Downloading:
            case ItemState.Verifying:
                lock (gate)
                {
                    long now = Environment.TickCount64;                                  // at most one progress line per archive per second
                    if (s.BytesDone > 0 && s.State == ItemState.Downloading && lastTick.TryGetValue(a, out var t) && now - t < 1000) return;
                    lastTick[a] = now;
                }
                Emit("progress", a, s.BytesDone, s.State == ItemState.Verifying ? "verifying" : null); break;
            case ItemState.Done:
                lock (gate) { reason[a] = null; how[a] = s.Detail == "browser" ? "browser" : "downloaded"; }
                Emit("verified", a, a.Bytes, s.Detail == "browser" ? "browser" : null); break;
            case ItemState.AlreadyPresent:
                lock (gate) { reason[a] = null; how[a] = "already present"; }
                Emit("verified", a, a.Bytes, "already present"); break;
            case ItemState.NeedsBrowser:
                bool opened = false;
                lock (gate)
                {
                    reason[a] = s.Detail ?? "needs a click on the site's own page";
                    if (!noBrowser)
                    {
                        if (live == null) { live = BrowserQueueForm.ShowLive(destDir, sink); opened = true; }
                        if (!live.Add(a)) late.Add(a);   // the player closed the window before this one came up
                    }
                }
                if (opened) Emit("window-open", null, 0, "the download window is open");
                Emit("needs-click", a, 0, s.Detail); break;
            case ItemState.Failed:
                lock (gate) reason[a] = s.Detail ?? "failed"; break;
        }
    });

    foreach (var a in todo) Emit("queued", a);
    try
    {
        using var d = new Downloader();
        var click = await d.RunAutomaticAsync(todo, destDir, new DownloadOptions { NexusKey = NexusKey() }, sink, CancellationToken.None);
        if (live != null)
        {
            List<ArchiveItem> Open() { lock (gate) return click.Where(a => reason[a] != null).ToList(); }
            live.Complete();
            if (Open() is { Count: > 0 } open && !live.Closed.IsCompleted)
                Emit("waiting-for-clicks", null, 0, $"{open.Count} file{(open.Count == 1 ? "" : "s")} still need{(open.Count == 1 ? "s" : "")} your click in the download window",
                     new Dictionary<string, object?> { ["missing"] = open.Count });
            await live.Closed;
            bool reopen; lock (gate) reopen = live.Error == null && late.Any(a => reason[a] != null);
            if (reopen)   // files came up for a click after the player had closed the window: show it once more
            {
                Emit("window-open", null, 0, "the download window is open again");
                await BrowserQueueForm.ShowQueueAsync(Open(), destDir, sink);
            }
            lock (gate)
                foreach (var a in click)
                    if (reason[a] != null && !reason[a]!.StartsWith("the download window"))
                        reason[a] = live.Error ?? "the download window was closed before this file arrived (" + reason[a] + ")";
        }
    }
    catch (Exception e)
    {
        lock (gate) foreach (var a in todo.Where(a => reason[a] != null).ToList()) reason[a] = "stopped: " + e.Message;
    }

    var missing = todo.Where(a => reason[a] != null).ToList();
    foreach (var a in missing) Emit("failed", a, 0, reason[a]);
    if (Opt("--report") is { } rp)
    {
        var rep = new
        {
            dest = Path.GetFullPath(destDir), finished = DateTime.UtcNow.ToString("yyyy-MM-ddTHH:mm:ssZ"),
            verified = todo.Where(a => reason[a] == null).Select(a => new { name = a.FileName, bytes = a.Bytes, sha256 = a.Sha256, route = a.Route.ToString().ToLowerInvariant(), how = how.GetValueOrDefault(a, "downloaded") }),
            missing = missing.Select(a => new { name = a.FileName, bytes = a.Bytes, sha256 = a.Sha256, page = Catalog.BrowserPage(a), route = a.Route.ToString().ToLowerInvariant(), reason = reason[a] }),
        };
        try { File.WriteAllText(rp, JsonSerializer.Serialize(rep, new JsonSerializerOptions { WriteIndented = true }), new UTF8Encoding(false)); }
        catch (Exception e) { Emit("failed", null, 0, "report not written: " + e.Message); }
    }
    Emit("done", null, 0, null, new Dictionary<string, object?> { ["verified"] = todo.Count - missing.Count, ["missing"] = missing.Count, ["total"] = todo.Sum(a => a.Bytes) });
    return missing.Count == 0 ? 0 : 2;
}

/// <summary>Progress sink that runs the handler on the reporting thread, so events keep their order (Progress&lt;T&gt; posts to the pool).</summary>
sealed class Sink(Action<ItemStatus> handler) : IProgress<ItemStatus>
{
    public void Report(ItemStatus value) => handler(value);
}
