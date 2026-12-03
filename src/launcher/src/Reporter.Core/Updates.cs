using System.Net;
using System.Net.Http.Headers;
using System.Text;
using System.Text.Json;

namespace Kja.Reporter;

public sealed record ReleaseAsset(string Name, long Bytes, Uri Url);
public sealed record ReleaseInfo(string Tag, string Notes, Uri Page, IReadOnlyList<ReleaseAsset> Assets)
{
    public static ReleaseInfo Parse(byte[] bytes)
    {
        using var json = JsonDocument.Parse(bytes); var r = json.RootElement;
        if (r.GetProperty("draft").GetBoolean() || r.GetProperty("prerelease").GetBoolean()) throw new FormatException("Latest channel requires a published stable release.");
        string tag = r.GetProperty("tag_name").GetString()!; SemVersion.Parse(tag);
        var page = new Uri(r.GetProperty("html_url").GetString()!);
        string prefix = $"https://github.com/{IssueUrl.Repository}/releases/";
        if (!page.AbsoluteUri.StartsWith(prefix, StringComparison.Ordinal) || !string.IsNullOrEmpty(page.UserInfo))
            throw new FormatException("Release page does not belong to the configured repository.");
        var assets = new List<ReleaseAsset>();
        var names = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        string assetPrefix = prefix + "download/" + Uri.EscapeDataString(tag) + "/";
        foreach (var a in r.GetProperty("assets").EnumerateArray())
        {
            string name = a.GetProperty("name").GetString()!;
            var uri = new Uri(a.GetProperty("browser_download_url").GetString()!);
            long size = a.GetProperty("size").GetInt64();
            if (!Checksums.SafeName(name) || !names.Add(name) || size <= 0 || size > 4L * 1024 * 1024 * 1024 ||
                uri.AbsoluteUri != assetPrefix + Uri.EscapeDataString(name)) throw new FormatException("Unsafe or unsupported release asset.");
            assets.Add(new(name, size, uri));
        }
        if (assets.Count is < 3 or > 1000) throw new FormatException("Expected checksums, release.json and payload assets.");
        return new(tag, r.TryGetProperty("body", out var body) ? body.GetString() ?? "" : "", page, assets.AsReadOnly());
    }
}
public sealed record CachedRelease(string? ETag, byte[] Body);
public sealed class ReleaseCache(string directory)
{
    public CachedRelease? Read()
    {
        LocalFiles.NoLinks(directory);
        if (!Directory.Exists(directory)) return null;
        foreach (string path in Directory.EnumerateFiles(directory, "release-*.json").OrderDescending().Take(50))
        {
            try
            {
                using var j = JsonDocument.Parse(LocalFiles.ReadBounded(path, 2 * 1024 * 1024));
                return new(j.RootElement.GetProperty("etag").GetString(), Convert.FromBase64String(j.RootElement.GetProperty("body").GetString()!));
            }
            catch (Exception e) when (e is IOException or JsonException or FormatException or InvalidOperationException or KeyNotFoundException) { }
        }
        return null;
    }
    public void Write(CachedRelease value)
    {
        LocalFiles.NoLinks(directory); Directory.CreateDirectory(directory);
        string path = Path.Combine(directory, "release-" + DateTime.UtcNow.Ticks.ToString("D19") + "-" + Guid.NewGuid().ToString("N") + ".json");
        using var file = new FileStream(path, FileMode.CreateNew, FileAccess.Write);
        JsonSerializer.Serialize(file, new { etag = value.ETag, body = Convert.ToBase64String(value.Body) });
    }
}
public enum UpdateStatus { Available, Current, PrivateOrNoRelease, Offline, RateLimited, Invalid }
public sealed record UpdateCheck(UpdateStatus Status, string Message, ReleaseInfo? Release = null, bool Cached = false);

public sealed class UpdateClient(HttpClient http, ReleaseCache cache)
{
    public const string Api = "https://api.github.com/repos/" + IssueUrl.Repository + "/releases/latest";
    public async Task<UpdateCheck> CheckAsync(string installedVersion, CancellationToken cancel)
    {
        SemVersion installed;
        try { installed = SemVersion.Parse(installedVersion); }
        catch (FormatException) { return new(UpdateStatus.Invalid, "Installed manifest has no valid semantic version. The release owner must supply it before updating."); }
        CachedRelease? saved = cache.Read();
        try
        {
            using var timeout = CancellationTokenSource.CreateLinkedTokenSource(cancel);
            timeout.CancelAfter(TimeSpan.FromSeconds(15));
            using var request = new HttpRequestMessage(HttpMethod.Get, Api);
            request.Headers.UserAgent.ParseAdd("KJA-Launcher/1.0");
            request.Headers.Accept.ParseAdd("application/vnd.github+json");
            if (saved?.ETag != null && EntityTagHeaderValue.TryParse(saved.ETag, out var etag)) request.Headers.IfNoneMatch.Add(etag);
            using var response = await http.SendAsync(request, HttpCompletionOption.ResponseHeadersRead, timeout.Token).ConfigureAwait(false);
            if (response.StatusCode == HttpStatusCode.NotFound || response.StatusCode == HttpStatusCode.Unauthorized)
                return new(UpdateStatus.PrivateOrNoRelease, "This repository is currently private, or no public release has been published. Public updates become available only when the director publishes them. No sign-in or token is requested.");
            if ((int)response.StatusCode is 403 or 429) return new(UpdateStatus.RateLimited, "GitHub temporarily limited update checks. Try again later.");
            if (response.StatusCode == HttpStatusCode.NotModified && saved == null) throw new IOException("Missing ETag cache.");
            if (response.StatusCode != HttpStatusCode.NotModified) response.EnsureSuccessStatusCode();
            byte[] bytes = response.StatusCode == HttpStatusCode.NotModified ? saved!.Body :
                await HttpBytes.Read(response.Content, 1024 * 1024, timeout.Token).ConfigureAwait(false);
            var release = ReleaseInfo.Parse(bytes);
            if (response.StatusCode != HttpStatusCode.NotModified) cache.Write(new(response.Headers.ETag?.ToString(), bytes));
            bool newer = SemVersion.Parse(release.Tag).CompareTo(installed) > 0;
            return new(newer ? UpdateStatus.Available : UpdateStatus.Current,
                newer ? "A newer release is available. Review the notes before downloading." : "Your installed version is current (or newer).", release, response.StatusCode == HttpStatusCode.NotModified);
        }
        catch (Exception e) when (e is HttpRequestException or IOException || e is OperationCanceledException && !cancel.IsCancellationRequested)
        {
            ReleaseInfo? release = null;
            try { if (saved != null) release = ReleaseInfo.Parse(saved.Body); }
            catch (Exception bad) when (bad is FormatException or JsonException or KeyNotFoundException or InvalidOperationException or UriFormatException) { }
            return new(UpdateStatus.Offline, "Update check unavailable. Installed files are unchanged. Cached notes, if shown, are informational; reconnect before downloading.", release, release != null);
        }
        catch (Exception e) when (e is FormatException or JsonException or KeyNotFoundException or InvalidOperationException or UriFormatException)
        { return new(UpdateStatus.Invalid, "Release metadata is invalid. No download or install is allowed."); }
    }

    // HttpClient must have automatic redirects disabled. Validate every redirect before issuing it.
    private async Task<HttpResponseMessage> AssetResponse(Uri uri, CancellationToken cancel)
    {
        for (int hops = 0; hops <= 4; hops++)
        {
            bool allowed = uri.Scheme == "https" && string.IsNullOrEmpty(uri.UserInfo) &&
                (uri.Host == "github.com" || uri.Host == "release-assets.githubusercontent.com" || uri.Host == "objects.githubusercontent.com");
            if (!allowed) throw new IOException("Asset redirect was not an allowed HTTPS GitHub download.");
            using var request = new HttpRequestMessage(HttpMethod.Get, uri); request.Headers.UserAgent.ParseAdd("KJA-Launcher/1.0");
            var response = await http.SendAsync(request, HttpCompletionOption.ResponseHeadersRead, cancel).ConfigureAwait(false);
            if ((int)response.StatusCode is 301 or 302 or 303 or 307 or 308)
            {
                var location = response.Headers.Location; response.Dispose();
                if (location == null) throw new IOException("Empty asset redirect.");
                uri = location.IsAbsoluteUri ? location : new Uri(uri, location); continue;
            }
            try { response.EnsureSuccessStatusCode(); return response; } catch { response.Dispose(); throw; }
        }
        throw new IOException("Too many asset redirects.");
    }
    private async Task Download(ReleaseAsset asset, string path, CancellationToken cancel)
    {
        using var response = await AssetResponse(asset.Url, cancel).ConfigureAwait(false);
        if (response.Content.Headers.ContentLength is long length && length != asset.Bytes) throw new IOException("Asset size changed.");
        using var input = await response.Content.ReadAsStreamAsync(cancel).ConfigureAwait(false);
        using var output = new FileStream(path, FileMode.CreateNew, FileAccess.Write, FileShare.None, 65536, true);
        byte[] buffer = new byte[65536]; long total = 0; int n;
        while ((n = await input.ReadAsync(buffer, cancel).ConfigureAwait(false)) > 0)
        { total += n; if (total > asset.Bytes) throw new IOException("Asset exceeds declared size."); await output.WriteAsync(buffer.AsMemory(0, n), cancel).ConfigureAwait(false); }
        if (total != asset.Bytes) throw new IOException("Incomplete asset download.");
    }
    public async Task<VerifiedUpdate> DownloadAsync(ReleaseInfo release, string stagingRoot, IReadOnlyList<string> protectedRoots, CancellationToken cancel)
    {
        SemVersion.Parse(release.Tag);
        string expectedPrefix = $"https://github.com/{IssueUrl.Repository}/releases/download/{Uri.EscapeDataString(release.Tag)}/";
        if (release.Assets.Count is < 3 or > 1000 || release.Assets.Select(x => x.Name).Distinct(StringComparer.OrdinalIgnoreCase).Count() != release.Assets.Count ||
            release.Assets.Any(x => !Checksums.SafeName(x.Name) || x.Bytes <= 0 || x.Bytes > 4L * 1024 * 1024 * 1024 || x.Url.AbsoluteUri != expectedPrefix + Uri.EscapeDataString(x.Name)))
            throw new IOException("Release assets do not match the repository download contract.");
        string root = Path.GetFullPath(stagingRoot);
        LocalFiles.NoLinks(root);
        foreach (string protectedRoot in protectedRoots)
            if (Overlaps(root, Path.GetFullPath(protectedRoot))) throw new IOException("Choose update staging outside game installations.");
        if (release.Assets.Sum(x => x.Bytes) > 64L * 1024 * 1024 * 1024) throw new IOException("Release exceeds 64 GiB download budget.");
        string volume = Path.GetPathRoot(root) ?? throw new IOException("Staging has no volume.");
        if (new DriveInfo(volume).AvailableFreeSpace < release.Assets.Sum(x => x.Bytes) + 256L * 1024 * 1024)
            throw new IOException("Not enough free space for the release staging budget. Installer scratch needs additional capacity.");
        var sums = release.Assets.SingleOrDefault(x => x.Name == "SHA256SUMS") ?? throw new IOException("Release has no SHA256SUMS.");
        if (sums.Bytes > 256 * 1024 || !release.Assets.Any(x => x.Name == "release.json")) throw new IOException("Release contract is incomplete.");
        Directory.CreateDirectory(root);
        string folder = Path.Combine(root, "update-" + Guid.NewGuid().ToString("N")); Directory.CreateDirectory(folder);
        await Download(sums, Path.Combine(folder, sums.Name), cancel).ConfigureAwait(false);
        var hashes = Checksums.Parse(File.ReadAllText(Path.Combine(folder, sums.Name), Encoding.UTF8));
        var payloads = release.Assets.Where(x => x.Name != sums.Name).ToArray();
        if (hashes.Count != payloads.Length || payloads.Any(x => !hashes.ContainsKey(x.Name))) throw new IOException("Every release asset must have exactly one SHA256SUMS entry.");
        foreach (var asset in payloads)
        {
            string path = Path.Combine(folder, asset.Name);
            await Download(asset, path, cancel).ConfigureAwait(false);
            Checksums.Verify(path, hashes[asset.Name]);
        }
        // Cross-check the installer's declared complete part set against the release assets.
        using var index = JsonDocument.Parse(LocalFiles.ReadBounded(Path.Combine(folder, "release.json"), 4 * 1024 * 1024));
        var spec = index.RootElement;
        if (spec.GetProperty("mode").GetString() != "release" || !spec.GetProperty("release_ready").GetBoolean()) throw new IOException("Installer index is not a release.");
        string version = spec.TryGetProperty("version", out var v) ? v.GetString()! : spec.GetProperty("build").GetString()!;
        if (SemVersion.Parse(version).CompareTo(SemVersion.Parse(release.Tag)) != 0) throw new IOException("Release tag and manifest version differ.");
        var parts = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        foreach (var part in spec.GetProperty("assets").EnumerateArray())
        {
            string name = part.GetProperty("name").GetString()!;
            if (!parts.Add(name) || !hashes.TryGetValue(name, out string? hash) || part.GetProperty("sha256").GetString() != hash ||
                new FileInfo(Path.Combine(folder, name)).Length != part.GetProperty("bytes").GetInt64()) throw new IOException("Installer part set differs from the verified downloads.");
        }
        if (parts.Count == 0 || payloads.Any(a => a.Name.StartsWith("payload-", StringComparison.OrdinalIgnoreCase) && !parts.Contains(a.Name)))
            throw new IOException("Missing or undeclared installer payload.");
        return new(folder, release.Tag, hashes.ToDictionary(x => x.Key, x => x.Value, StringComparer.OrdinalIgnoreCase));
    }
    public static bool Overlaps(string a, string b)
    {
        a = Path.TrimEndingDirectorySeparator(Path.GetFullPath(a)); b = Path.TrimEndingDirectorySeparator(Path.GetFullPath(b));
        return string.Equals(a, b, StringComparison.OrdinalIgnoreCase) || a.StartsWith(b + Path.DirectorySeparatorChar, StringComparison.OrdinalIgnoreCase) ||
            b.StartsWith(a + Path.DirectorySeparatorChar, StringComparison.OrdinalIgnoreCase);
    }
}
public sealed class VerifiedUpdate
{
    public string Directory { get; }
    public string Version { get; }
    private readonly IReadOnlyDictionary<string, string> hashes;
    internal VerifiedUpdate(string directory, string version, Dictionary<string, string> hashes)
    { Directory = directory; Version = version; this.hashes = new System.Collections.ObjectModel.ReadOnlyDictionary<string,string>(hashes); }
    public string IndexPath => Path.Combine(Directory, "release.json");
    public string IndexSha256 => hashes["release.json"];
    public void Reverify() { foreach (var pair in hashes) Checksums.Verify(Path.Combine(Directory, pair.Key), pair.Value); }
}
