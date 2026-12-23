using System.Net;
using System.Net.Http.Headers;
using System.Security.Cryptography;
using System.Text.RegularExpressions;
using CG.Web.MegaApiClient;

namespace KJA.Downloader;

public enum ItemState { Queued, Downloading, Verifying, Done, AlreadyPresent, NeedsBrowser, Failed, Interrupted, Note }   // 0.1.13: Interrupted (browser download stopped; resumed or re-queued)

/// <summary>Progress / result for one archive. Bytes are of the archive being written.</summary>
public sealed record ItemStatus(ArchiveItem Item, ItemState State, long BytesDone = 0, string? Detail = null);

public static class Files
{
    public static string FinalPath(string dir, ArchiveItem a) => Path.Combine(dir, a.FileName);
    public static string PartPath(string dir, ArchiveItem a) => Path.Combine(dir, a.FileName + ".kjapart");

    public static async Task<string> Sha256Async(string path, CancellationToken ct)
    {
        await using var fs = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.Read, 1 << 20, true);
        return Convert.ToHexStringLower(await SHA256.HashDataAsync(fs, ct));
    }

    /// <summary>True when the file exists with the expected size and SHA-256.</summary>
    public static async Task<bool> IsGoodAsync(string path, ArchiveItem a, CancellationToken ct) =>
        File.Exists(path) && new FileInfo(path).Length == a.Bytes && await Sha256Async(path, ct) == a.Sha256;

    /// <summary>Verify a finished .kjapart and move it to the final name. Returns null on success, else the reason.</summary>
    public static async Task<string?> FinishAsync(string part, string final, ArchiveItem a, CancellationToken ct)
    {
        long n = new FileInfo(part).Length;
        if (n != a.Bytes) { File.Delete(part); return $"size {n:N0} bytes, expected {a.Bytes:N0} (the mod page may have changed)"; }
        var sha = await Sha256Async(part, ct);
        if (sha != a.Sha256) { File.Delete(part); return "checksum differs from the build's (the mod page may have changed)"; }
        File.Move(part, final, true);
        return null;
    }
}

/// <summary>Resumable HTTPS download with Range, retries and checksum verify.</summary>
public sealed class HttpFetcher(HttpClient http)
{
    /// <summary>Probe mode (tests): stop after the response headers and only compare the announced size.</summary>
    public static bool ProbeOnly { get; set; }
    /// <summary>A download that receives no bytes for this long is treated as stalled: it resumes from its partial file, and after
    /// five tries the file goes to the click window instead of holding everything up.</summary>
    public static TimeSpan StallLimit { get; set; } = TimeSpan.FromSeconds(60);

    public static HttpClient CreateClient(CookieContainer? cookies = null)
    {
        var h = new SocketsHttpHandler { AutomaticDecompression = DecompressionMethods.All, CookieContainer = cookies ?? new CookieContainer(),
                                         UseCookies = true, AllowAutoRedirect = true, MaxAutomaticRedirections = 10,
                                         PooledConnectionLifetime = TimeSpan.FromMinutes(5) };
        // 0.4: a request that gets no answer (headers, or a whole small page) ends after 100 s instead of hanging Setup for ever.
        // File bodies are read with ResponseHeadersRead, so this never limits a long download; those have StallLimit below.
        var c = new HttpClient(h) { Timeout = TimeSpan.FromSeconds(100) };
        c.DefaultRequestHeaders.UserAgent.ParseAdd("KJA-Setup/0.3 (+https://github.com/CrispyW0nton/Kotor-Academy-Expanded-Galaxy)");
        return c;
    }

    /// <summary>The size the server announces for url (null when it is a page, an error, or no size is announced).</summary>
    public async Task<long?> LengthAsync(string url, string? referer, CancellationToken ct)
    {
        using var req = new HttpRequestMessage(HttpMethod.Get, url);
        if (referer != null) req.Headers.Referrer = new Uri(referer);
        using var resp = await http.SendAsync(req, HttpCompletionOption.ResponseHeadersRead, ct);
        return resp.IsSuccessStatusCode && resp.Content.Headers.ContentType?.MediaType is not "text/html" ? resp.Content.Headers.ContentLength : null;
    }

    /// <summary>Downloads url into dir as item.FileName. Returns null on success or the failure reason.
    /// When acceptHtml is false, an HTML response is treated as "not a file" (returns "html").</summary>
    public async Task<string?> FetchAsync(ArchiveItem a, string url, string dir, IProgress<ItemStatus>? progress, CancellationToken ct,
                                         string? referer = null, bool acceptHtml = false)
    {
        string part = Files.PartPath(dir, a), final = Files.FinalPath(dir, a);
        for (int attempt = 1; ; attempt++)
        {
            using var stall = CancellationTokenSource.CreateLinkedTokenSource(ct); stall.CancelAfter(StallLimit); var st = stall.Token;
            try
            {
                long have = File.Exists(part) ? new FileInfo(part).Length : 0;
                if (have > a.Bytes) { File.Delete(part); have = 0; }
                using var req = new HttpRequestMessage(HttpMethod.Get, url);
                if (have > 0) req.Headers.Range = new RangeHeaderValue(have, null);
                if (referer != null) req.Headers.Referrer = new Uri(referer);
                using var resp = await http.SendAsync(req, HttpCompletionOption.ResponseHeadersRead, st);
                stall.CancelAfter(StallLimit);
                if (resp.StatusCode == HttpStatusCode.RequestedRangeNotSatisfiable && have == a.Bytes) return await Files.FinishAsync(part, final, a, ct);
                if (!resp.IsSuccessStatusCode) return $"HTTP {(int)resp.StatusCode}";
                if (!acceptHtml && resp.Content.Headers.ContentType?.MediaType is "text/html") return "html";
                if (ProbeOnly)
                {
                    long? total = resp.Content.Headers.ContentRange?.Length ?? resp.Content.Headers.ContentLength;
                    return total == a.Bytes ? null : $"probe: server announces {total?.ToString() ?? "no size"}, build expects {a.Bytes}";
                }
                // a file of another size is not the build's: say so before downloading it (a changed mod can be gigabytes)
                long? announced = resp.Content.Headers.ContentRange?.Length ?? (resp.StatusCode == HttpStatusCode.OK ? resp.Content.Headers.ContentLength : null);
                if (announced is { } total2 && total2 != a.Bytes)
                    return $"size {total2:N0} bytes, expected {a.Bytes:N0} (the mod page may have changed)";
                bool append = have > 0 && resp.StatusCode == HttpStatusCode.PartialContent;
                if (!append) have = 0;
                await using (var src = await resp.Content.ReadAsStreamAsync(st))
                await using (var dst = new FileStream(part, append ? FileMode.Append : FileMode.Create, FileAccess.Write, FileShare.None, 1 << 20, true))
                {
                    var buf = new byte[1 << 20]; int r; long done = have, last = 0;
                    while ((r = await src.ReadAsync(buf, st)) > 0)
                    {
                        stall.CancelAfter(StallLimit);   // bytes arrived: the stall clock starts again
                        await dst.WriteAsync(buf.AsMemory(0, r), ct); done += r;
                        if (done - last > (4 << 20)) { last = done; progress?.Report(new ItemStatus(a, ItemState.Downloading, done)); }
                        if (done > a.Bytes) return "the server sent more bytes than the build's archive (the mod page may have changed)";
                    }
                }
                progress?.Report(new ItemStatus(a, ItemState.Verifying, a.Bytes));
                return await Files.FinishAsync(part, final, a, ct);
            }
            catch (Exception e) when (e is HttpRequestException or IOException && !ct.IsCancellationRequested && attempt < 5)
            {
                await Task.Delay(TimeSpan.FromSeconds(3 * attempt), ct);   // resume from the .kjapart on the next attempt
            }
            catch (OperationCanceledException) when (!ct.IsCancellationRequested)   // 0.4: stalled (no answer, or no bytes for StallLimit)
            {
                if (attempt >= 5) return $"the download stalled {attempt} times (no data for {StallLimit.TotalSeconds:N0} seconds)";
                await Task.Delay(TimeSpan.FromSeconds(3 * attempt), ct);
            }
        }
    }
}

/// <summary>Public Mega links (old "#!id!key" and new "file/id#key"), anonymous session.</summary>
public sealed class MegaFetcher
{
    static readonly TimeSpan MegaStall = TimeSpan.FromSeconds(120);
    public async Task<string?> FetchAsync(ArchiveItem a, string dir, IProgress<ItemStatus>? progress, CancellationToken ct)
    {
        string part = Files.PartPath(dir, a), final = Files.FinalPath(dir, a);
        var client = new MegaApiClient();
        try
        {
            await client.LoginAnonymousAsync().WaitAsync(TimeSpan.FromSeconds(100), ct);   // 0.4: no answer from Mega ends here instead of hanging
            if (File.Exists(part)) File.Delete(part);   // MegaApiClient has no resume; Mega files here are small
            using var stall = CancellationTokenSource.CreateLinkedTokenSource(ct); stall.CancelAfter(MegaStall);   // 0.4: no progress for 2 minutes = stalled
            var p = new Progress<double>(pct =>
            {
                try { stall.CancelAfter(MegaStall); } catch (ObjectDisposedException) { }
                progress?.Report(new ItemStatus(a, ItemState.Downloading, (long)(a.Bytes * pct / 100)));
            });
            await client.DownloadFileAsync(new Uri(a.Page), part, p, stall.Token);
            progress?.Report(new ItemStatus(a, ItemState.Verifying, a.Bytes));
            return await Files.FinishAsync(part, final, a, ct);
        }
        catch (OperationCanceledException) when (!ct.IsCancellationRequested) { return "Mega: the download stalled (no data for 2 minutes)"; }
        catch (TimeoutException) { return "Mega did not answer"; }
        catch (Exception e) when (!ct.IsCancellationRequested) { return "Mega: " + e.Message; }
        finally { try { if (client.IsLoggedIn) await client.LogoutAsync().WaitAsync(TimeSpan.FromSeconds(20)); } catch (Exception) { } }
    }
}

/// <summary>Deadly Stream (Invision Community) guest download: the file page carries a guest csrfKey; ?do=download either sends
/// the file or a list of the page's files, from which the build's file is picked by name. Anything else (sign-in wall, terms,
/// changed page) returns a reason and the item goes to the browser window.</summary>
public sealed class DeadlyStreamFetcher(HttpClient http, HttpFetcher fetcher)
{
    const string Echoes95dSha256 = "e2ea5023b07d352f3f1559c4b84c3b274dbf49282a2a6233f84b1db41baedb7d";
    static readonly Regex Csrf = new(@"csrfKey[""']?\s*[:=]\s*[""'](?<k>[0-9a-f]{32})[""']", RegexOptions.IgnoreCase);
    static readonly Regex FileLink = new(@"<a[^>]+href=[""'](?<u>[^""']*do=download[^""']*r=\d+[^""']*)[""'][^>]*>.*?</a>", RegexOptions.IgnoreCase | RegexOptions.Singleline);

    public async Task<string?> FetchAsync(ArchiveItem a, string dir, IProgress<ItemStatus>? progress, CancellationToken ct)
    {
        // "<page>?changelog=<id>" names the build's own version (release data): try that version before the current one.
        var pm = VersionId.Match(a.Page);
        var pinned = pm.Success && pm.Groups["v"].Value != "0" ? pm.Groups["v"].Value : null;
        var page = (a.Page.Contains('?') ? a.Page[..a.Page.IndexOf('?')] : a.Page).TrimEnd('/') + "/";
        string html;
        try { html = await http.GetStringAsync(page, ct); }
        catch (HttpRequestException e) { return "page: " + e.Message; }
        catch (OperationCanceledException) when (!ct.IsCancellationRequested) { return "page: the site did not answer in 100 seconds"; }
        var k = Csrf.Match(html);
        if (!k.Success) return "no download key on the page";
        if (pinned != null)
        {
            var p = await FetchVersionAsync(a, page, k.Groups["k"].Value, pinned, dir, progress, ct);
            if (p == null || !Changed(p)) return p;
        }
        var why = await FetchVersionAsync(a, page, k.Groups["k"].Value, null, dir, progress, ct);
        if (why == null || !Changed(why)) return why;
        // The author has updated the mod since the build was made. The page keeps its earlier versions ("See changelog for
        // version x" -> ?changelog=<id>), each with its own download: take the one that is the build's file.
        var older = VersionId.Matches(html).Select(m => m.Groups["v"].Value).Where(v => v != "0").Distinct().Take(15).ToList();
        foreach (var v in older)
        {
            var r = await FetchVersionAsync(a, page, k.Groups["k"].Value, v, dir, progress, ct);
            if (r == null) return null;
            if (!Changed(r)) return r;   // refused / rate limited / sign-in wall: say so instead of trying the rest
        }
        return older.Count == 0 ? why : why + $"; none of the {older.Count} earlier versions on the page is the build's file either";
    }

    static readonly Regex VersionId = new(@"[?&](?:amp;)?changelog=(?<v>\d+)", RegexOptions.IgnoreCase);
    /// <summary>True when the reason means "this is a different file than the build's", so another version may be the right one.</summary>
    static bool Changed(string why) => why.StartsWith("size ") || why.StartsWith("checksum differs") || why.StartsWith("the server sent more bytes") || why.StartsWith("the page no longer lists");

    /// <summary>Downloads the build's file from one version of the page (null = the current one).</summary>
    async Task<string?> FetchVersionAsync(ArchiveItem a, string page, string key, string? version, string dir, IProgress<ItemStatus>? progress, CancellationToken ct)
    {
        var k = new { Value = key };
        var dl = page + "?do=download" + (version != null ? "&version=" + version : "") + "&csrfKey=" + key;
        var r = await fetcher.FetchAsync(a, dl, dir, progress, ct, page);
        if (r != "html") return r;
        // several files on the page: pick the one whose row names our archive
        var list = await http.GetStringAsync(dl, ct);
        string Full(string u)
        {
            u = WebUtility.HtmlDecode(u);
            if (!u.Contains("csrfKey")) u += "&csrfKey=" + k.Value;
            if (version != null && !u.Contains("version=")) u += "&version=" + version;
            if (!u.Contains("confirm=1")) u += "&confirm=1";
            return new Uri(new Uri(page), u).ToString();
        }
        static string Norm(string s) => Regex.Replace(WebUtility.HtmlDecode(s), @"\s+", " ");
        string? pick = null; int prevEnd = 0; var want = Norm(a.FileName); var links = new List<string>();
        foreach (Match m in FileLink.Matches(list))   // each file's name sits between the previous download link and its own
        {
            var seg = Norm(list[prevEnd..m.Index]); prevEnd = m.Index + m.Length;   // entities decoded: the page writes Vurt&#039;s
            links.Add(Full(m.Groups["u"].Value));
            if (seg.Contains(want, StringComparison.OrdinalIgnoreCase)) { pick = links[^1]; break; }
        }
        if (pick == null)   // the author renamed the file: take the one whose announced size is the build's; the checksum decides
            foreach (var u in links.Distinct().Take(12))
                if (await PickerLengthAsync(a, u, dl, ct) == a.Bytes) { pick = u; break; }
        if (pick == null) return "the page no longer lists the build's file (name and size both differ)";
        return await fetcher.FetchAsync(a, pick, dir, progress, ct, dl);
    }

    async Task<long?> PickerLengthAsync(ArchiveItem a, string url, string referer, CancellationToken ct)
    {
        // Only the Echoes .95d pin has a verified Range HEAD route.
        if (!string.Equals(a.Sha256, Echoes95dSha256, StringComparison.OrdinalIgnoreCase))
            return await fetcher.LengthAsync(url, referer, ct);

        // Deadly Stream picker responses can report the archive size only in Content-Range.
        using var req = new HttpRequestMessage(HttpMethod.Head, url);
        req.Headers.Referrer = new Uri(referer);
        req.Headers.Range = new RangeHeaderValue(0, 0);
        using var resp = await http.SendAsync(req, HttpCompletionOption.ResponseHeadersRead, ct);
        if (!resp.IsSuccessStatusCode || string.Equals(resp.Content.Headers.ContentType?.MediaType, "text/html", StringComparison.OrdinalIgnoreCase))
            return null;

        var range = resp.Content.Headers.ContentRange;
        if (range is { From: 0, To: 0, Length: > 0 } && string.Equals(range.Unit, "bytes", StringComparison.OrdinalIgnoreCase))
            return range.Length;
        // An HTTP 200 with no Content-Range may be the server's normal HEAD response.
        var length = resp.Content.Headers.ContentLength;
        return resp.StatusCode == HttpStatusCode.OK && range == null && length is > 0 ? length : null;
    }

    /// <summary>As <see cref="FetchAsync"/>, retrying twice after a pause when the site answers 403 / 429 (rate limiting: the same
    /// page served the file to a single request in the Dec 2 probe).</summary>
    public async Task<string?> FetchPoliteAsync(ArchiveItem a, string dir, IProgress<ItemStatus>? progress, CancellationToken ct)
    {
        string? why = null;
        for (int i = 0; i < 3; i++)
        {
            if (i > 0) await Task.Delay(TimeSpan.FromSeconds(15 * i), ct);
            why = await FetchAsync(a, dir, progress, ct);
            if (why is not ("HTTP 403" or "HTTP 429")) return why;
        }
        return why;
    }
}
