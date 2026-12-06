using System.Net;
using System.Net.Http.Headers;
using System.Security.Cryptography;
using System.Text.Json;
using System.Text.RegularExpressions;

namespace Kja.Reporter;

public sealed record ReleaseServiceConfig(string Repository, string PublicKeySpki, string Channel)
{
    public const string FileName = "release_service_v001.json";
    private static readonly JsonSerializerOptions Json = new(JsonSerializerDefaults.Web);

    public static ReleaseServiceConfig Read(string home, string? expectedSha256 = null)
    {
        string path = LocalFiles.Under(home, FileName);
        if (!File.Exists(path)) throw new IOException("The public release service configuration is missing.");
        byte[] raw = LocalFiles.ReadBounded(path, 8192);
        if (expectedSha256 is not null && Checksums.Hash(raw) != expectedSha256)
            throw new IOException("The launcher's installed trust does not match the approved build.");
        var config = JsonSerializer.Deserialize<ReleaseServiceConfig>(raw, Json)
            ?? throw new FormatException("Invalid release service configuration.");
        config.RequireRepository();
        if (!Regex.IsMatch(config.Channel ?? "", @"\A[a-z][a-z0-9-]{0,23}\z"))
            throw new FormatException("Invalid release channel.");
        return config;
    }

    public void RequireRepository()
    {
        if (Repository is not string repo || !Regex.IsMatch(repo, @"\A[A-Za-z0-9][A-Za-z0-9-]{0,38}/[A-Za-z0-9_][A-Za-z0-9_.-]{0,99}\z") ||
            repo.EndsWith('.'))
            throw new FormatException("Set the public GitHub owner/repository in " + FileName + ".");
    }

    public RSA OpenKey()
    {
        var rsa = RSA.Create();
        try
        {
            byte[] spki = Convert.FromBase64String(PublicKeySpki ?? "");
            rsa.ImportSubjectPublicKeyInfo(spki, out int consumed);
            if (consumed != spki.Length || rsa.KeySize != 3072)
                throw new CryptographicException("Expected the configured RSA-3072 public key.");
            return rsa;
        }
        catch (Exception error) when (error is CryptographicException or FormatException)
        {
            rsa.Dispose();
            throw new FormatException("Set the RSA-3072 SPKI public key in " + FileName + ".", error);
        }
    }
}

public sealed record ServiceAsset(string Name, long Bytes, string Sha256, bool Reuse = false)
{
    public const long Limit = 1_900_000_000;
    public string CheckedName()
    {
        if (Name is null || !Checksums.SafeName(Name) || Bytes is < 1 or > Limit ||
            Sha256 is null || !Checksums.IsHash(Sha256) || Sha256 != Sha256.ToLowerInvariant())
            throw new FormatException("Invalid signed asset identity.");
        return Name;
    }
}

public sealed record ServiceManifest(int Schema, string Channel, string Version, string Candidate, string Notes,
    string BaseIndexSha256, ServiceAsset Index, ServiceAsset[] Parts, ServiceAsset Launcher, ServiceAsset Installer)
{
    public const string Name = "update-manifest-v1.json";
    public const string SignatureName = "update-manifest-v1.sig";
    public const int DataLimit = 1024 * 1024;
    public static readonly JsonSerializerOptions Json = new(JsonSerializerDefaults.Web);

    public static ServiceManifest Read(byte[] data, byte[] signature, ReleaseServiceConfig config)
    {
        using var key = config.OpenKey();
        if (data.Length > DataLimit || signature.Length != key.KeySize / 8 ||
            !key.VerifyData(data, signature, HashAlgorithmName.SHA256, RSASignaturePadding.Pkcs1))
            throw new IOException("Release signature verification failed. No update can be applied.");
        var m = JsonSerializer.Deserialize<ServiceManifest>(data, Json) ?? throw new FormatException("Missing signed manifest.");
        if (m.Schema != 1 || m.Channel != config.Channel || m.Index is null || m.Launcher is null || m.Installer is null ||
            m.Parts is null || m.Parts.Length > 990 || m.Candidate is null || !Checksums.SafeName(m.Candidate) ||
            m.Notes is null || m.Notes.Length > 27000 || m.Version is null ||
            m.BaseIndexSha256 is null || !Checksums.IsHash(m.BaseIndexSha256) ||
            m.BaseIndexSha256 != m.BaseIndexSha256.ToLowerInvariant())
            throw new FormatException("Invalid signed manifest or release channel.");
        SemVersion.Parse(m.Version);
        if (m.Index.Name != "release.json" || m.Index.Bytes > 32 * 1024 * 1024 ||
            m.Launcher.Name != "launcher-v1.zip" || m.Launcher.Bytes > 128 * 1024 * 1024 ||
            m.Index.Reuse || m.Launcher.Reuse || m.Installer.Reuse)
            throw new FormatException("Invalid release index, launcher or installer asset.");
        var names = new HashSet<string>(StringComparer.OrdinalIgnoreCase) { Name, SignatureName };
        foreach (var part in m.AllAssets())
            if (part is null || !names.Add(part.CheckedName())) throw new FormatException("Duplicate or invalid signed asset.");
        return m;
    }

    public IEnumerable<ServiceAsset> AllAssets() => Parts.Append(Index).Append(Launcher).Append(Installer);
}

public sealed record InstalledRelease(string Build, string ManifestSha256, string IndexSha256, string? Version, bool CanRollback)
{
    public bool DeltaTrial { get; init; }
    public string? TransactionId { get; init; }

    public static InstalledRelease Read(string root)
    {
        using var pointer = JsonDocument.Parse(LocalFiles.ReadBounded(LocalFiles.Under(root, ".kja/current.json"), 8192));
        var p = pointer.RootElement;
        string relative = p.GetProperty("admission").GetString() ?? "";
        if (!Regex.IsMatch(relative, @"\Atransactions/[0-9a-f]{32}/admission\.json\z") ||
            p.GetProperty("receipt").GetString() != relative.Replace("admission.json", "receipt.json", StringComparison.Ordinal))
            throw new IOException("The installed release pointer is invalid.");
        string path = LocalFiles.Under(root, ".kja/" + relative);
        byte[] bytes = LocalFiles.ReadBounded(path, 65536);
        if (Checksums.Hash(bytes) != p.GetProperty("admission_sha256").GetString())
            throw new IOException("The installed release admission was changed.");
        using var document = JsonDocument.Parse(bytes);
        var r = document.RootElement;
        if (r.GetProperty("status").GetString() != "COMMITTED" ||
            r.GetProperty("transaction").GetString() != relative.Split('/')[1] ||
            r.GetProperty("receipt_sha256").GetString() != p.GetProperty("sha256").GetString() ||
            !string.Equals(Path.TrimEndingDirectorySeparator(Path.GetFullPath(root)), r.GetProperty("root").GetString(), StringComparison.OrdinalIgnoreCase))
            throw new IOException("No committed release for this game folder.");
        string index = r.GetProperty("release_index_sha256").GetString() ?? "";
        string manifest = r.GetProperty("manifest_sha256").GetString() ?? "";
        if (!Checksums.IsHash(index) || !Checksums.IsHash(manifest))
            throw new IOException("This install has no trusted release index. Use the beta installer to enroll it.");
        return new(r.GetProperty("build").GetString() ?? "Unknown", manifest, index,
            r.TryGetProperty("public_version", out var version) ? version.GetString() : null,
            r.TryGetProperty("update_kind", out var action) && action.GetString() == "apply")
        {
            DeltaTrial = r.TryGetProperty("delta_trial", out var trial) && trial.ValueKind == JsonValueKind.True,
            TransactionId = relative.Split('/')[1]
        };
    }
}

public sealed record ServiceCatalog(string Tag, IReadOnlyDictionary<string, long> Assets);
public sealed class AssetStream(Stream stream, long start, long total, IDisposable? owner = null) : IDisposable
{
    public Stream Stream { get; } = stream;
    public long Start { get; } = start;
    public long Total { get; } = total;
    public void Dispose() { Stream.Dispose(); owner?.Dispose(); }
}

public interface IReleaseSource
{
    Task<ServiceCatalog> Catalog(CancellationToken cancel);
    Task<AssetStream> Open(string name, long offset, CancellationToken cancel);
}

public sealed class GitHubReleaseSource(HttpClient http, ReleaseServiceConfig config, ReleaseCache cache, ServiceCatalog? fixedCatalog = null) : IReleaseSource
{
    private string? tag = fixedCatalog?.Tag;
    private DateTimeOffset retryAfter;
    public async Task<ServiceCatalog> Catalog(CancellationToken cancel)
    {
        if (fixedCatalog is not null) return fixedCatalog;
        config.RequireRepository();
        const int max = 4 * 1024 * 1024;
        var cached = cache.Read();
        using var request = new HttpRequestMessage(HttpMethod.Get, $"https://api.github.com/repos/{config.Repository}/releases/latest");
        request.Headers.Accept.ParseAdd("application/vnd.github+json");
        request.Headers.Add("X-GitHub-Api-Version", "2022-11-28");
        if (EntityTagHeaderValue.TryParse(cached?.ETag, out var etag)) request.Headers.IfNoneMatch.Add(etag);
        using var response = await Send(request, cancel).ConfigureAwait(false);
        byte[] data;
        if (response.StatusCode == HttpStatusCode.NotModified && cached is not null) data = cached.Body;
        else
        {
            if (response.StatusCode == HttpStatusCode.NotFound)
                throw new IOException("No public latest release. Check the configured repository and its release settings.");
            response.EnsureSuccessStatusCode();
            data = await HttpBytes.Read(response.Content, max, cancel).ConfigureAwait(false);
        }
        using var doc = JsonDocument.Parse(data);
        var root = doc.RootElement;
        string candidateTag = root.GetProperty("tag_name").GetString() ?? "";
        SemVersion.Parse(candidateTag);
        if (root.GetProperty("draft").GetBoolean() || root.GetProperty("prerelease").GetBoolean())
            throw new FormatException("Publish beta as a normal GitHub release to expose it at the latest endpoint.");
        var assets = new Dictionary<string, long>(StringComparer.OrdinalIgnoreCase);
        foreach (var entry in root.GetProperty("assets").EnumerateArray())
        {
            string name = entry.GetProperty("name").GetString() ?? "";
            long size = entry.GetProperty("size").GetInt64();
            if (!Checksums.SafeName(name) || size is < 1 or > ServiceAsset.Limit ||
                entry.GetProperty("browser_download_url").GetString() != AssetUrl(name, candidateTag).AbsoluteUri ||
                !assets.TryAdd(name, size) || assets.Count > 1000)
                throw new FormatException("Unexpected asset in the configured latest release.");
        }
        tag = candidateTag;
        if (response.StatusCode != HttpStatusCode.NotModified)
            cache.Write(new(response.Headers.ETag?.ToString(), data));
        return new(candidateTag, assets);
    }

    public async Task<ServiceCatalog[]> DeltaCandidates(CancellationToken cancel, bool publicOnly = true)
    {
        config.RequireRepository();
        string prefix = config.Channel + "-";
        var releases = new List<ServiceCatalog>();
        var seen = new HashSet<string>(StringComparer.Ordinal);
        // v028: 100 per page and every next page (GitHub Link header), up to 10 pages; launchers before v028 read only the newest 30.
        Uri? next = new($"https://api.github.com/repos/{config.Repository}/releases?per_page={PerPage()}");
        for (int page = 0; next is not null && page < 10; page++)
        {
        using var request = new HttpRequestMessage(HttpMethod.Get, next);
        request.Headers.Accept.ParseAdd("application/vnd.github+json");
        request.Headers.Add("X-GitHub-Api-Version", "2022-11-28");
        using var response = await Send(request, cancel).ConfigureAwait(false);
        response.EnsureSuccessStatusCode();
        next = NextPage(response);
        using var doc = JsonDocument.Parse(await HttpBytes.Read(response.Content, 16 * 1024 * 1024, cancel).ConfigureAwait(false));
        foreach (var item in doc.RootElement.EnumerateArray())
        {
            string name = item.GetProperty("tag_name").GetString() ?? "";
            if (item.GetProperty("draft").GetBoolean() || (publicOnly && item.GetProperty("prerelease").GetBoolean()) ||
                !name.StartsWith(prefix, StringComparison.Ordinal) ||
                !DeltaManifest.NumericVersion(name[prefix.Length..]) || !seen.Add(name)) continue;
            var assets = new Dictionary<string, long>(StringComparer.OrdinalIgnoreCase);
            foreach (var asset in item.GetProperty("assets").EnumerateArray())
            {
                string file = asset.GetProperty("name").GetString() ?? "";
                long length = asset.GetProperty("size").GetInt64();
                // A full installation set sits beside the update files; only files an update can use are listed here.
                if (!Checksums.SafeName(file) || length is < 1 or > ServiceAsset.Limit ||
                    asset.GetProperty("browser_download_url").GetString() != AssetUrl(file, name).AbsoluteUri) continue;
                if (!assets.TryAdd(file, length) || assets.Count > 1000)
                    throw new FormatException("Unexpected asset in the signed update feed.");
            }
            releases.Add(new(name, assets));
        }
        }
        return releases.OrderByDescending(r => SemVersion.Parse(r.Tag[prefix.Length..])).ToArray();
    }

    private static int PerPage()
    {
#if KJA_GATE28
        if (int.TryParse(Environment.GetEnvironmentVariable("KJA_GATE28_PER_PAGE"), out int n) && n is > 0 and <= 100) return n;
#endif
        return 100;
    }

    // v028: the rel="next" link of a GitHub list response; only https://api.github.com links are followed.
    private static Uri? NextPage(HttpResponseMessage response)
    {
        if (!response.Headers.TryGetValues("Link", out var values)) return null;
        foreach (string part in string.Join(",", values).Split(','))
        {
            var m = System.Text.RegularExpressions.Regex.Match(part, @"^\s*<([^>]+)>\s*;\s*rel=""next""\s*$");
            if (m.Success && Uri.TryCreate(m.Groups[1].Value, UriKind.Absolute, out var uri) && uri.Scheme == Uri.UriSchemeHttps &&
                uri.Host == "api.github.com" && uri.IsDefaultPort && string.IsNullOrEmpty(uri.UserInfo)) return uri;
        }
        return null;
    }

    private Uri AssetUrl(string name, string releaseTag) =>
        new($"https://github.com/{config.Repository}/releases/download/{Uri.EscapeDataString(releaseTag)}/{Uri.EscapeDataString(name)}");

    public async Task<AssetStream> Open(string name, long offset, CancellationToken cancel)
    {
        if (!Checksums.SafeName(name) || tag is null) throw new InvalidOperationException("Check the release first.");
        Uri uri = AssetUrl(name, tag);
        for (int redirects = 0; redirects < 4; redirects++)
        {
            using var request = new HttpRequestMessage(HttpMethod.Get, uri);
            if (offset > 0) request.Headers.Range = new RangeHeaderValue(offset, null);
            var response = await Send(request, cancel).ConfigureAwait(false);
            try
            {
                if ((int)response.StatusCode is >= 300 and <= 399 && response.Headers.Location is Uri next)
                {
                    if (!next.IsAbsoluteUri || next.Scheme != "https" || !next.IsDefaultPort ||
                        !string.IsNullOrEmpty(next.UserInfo) || next.Host is not ("release-assets.githubusercontent.com" or "objects.githubusercontent.com"))
                        throw new IOException("GitHub returned an unexpected asset redirect.");
                    uri = next;
                    continue;
                }
                if (response.StatusCode == HttpStatusCode.NotFound) throw new IOException("Release asset missing: " + name);
                response.EnsureSuccessStatusCode();
                var range = response.Content.Headers.ContentRange;
                long start = 0, total = response.Content.Headers.ContentLength ?? -1;
                if (response.StatusCode == HttpStatusCode.PartialContent)
                {
                    if (range?.Unit != "bytes" || range.From != offset || range.Length is not long length ||
                        range.To != length - 1 || response.Content.Headers.ContentLength != length - offset)
                        throw new IOException("The server returned an invalid resume range.");
                    start = offset;
                    total = length;
                }
                else if (response.StatusCode != HttpStatusCode.OK) throw new IOException("Unexpected asset response.");
                var body = await response.Content.ReadAsStreamAsync(cancel).ConfigureAwait(false);
                var result = new AssetStream(body, start, total, response);
                response = null!;
                return result;
            }
            finally { response?.Dispose(); }
        }
        throw new IOException("Too many asset redirects.");
    }

    private async Task<HttpResponseMessage> Send(HttpRequestMessage request, CancellationToken cancel)
    {
        if (DateTimeOffset.UtcNow < retryAfter) throw new IOException("GitHub is rate limiting this connection. Retry after " + retryAfter.LocalDateTime + ".");
        request.Headers.UserAgent.ParseAdd("KotorAcademyLauncher/1");
        var response = await http.SendAsync(request, HttpCompletionOption.ResponseHeadersRead, cancel).ConfigureAwait(false);
        bool exhausted = response.Headers.TryGetValues("X-RateLimit-Remaining", out var values) && values.Contains("0");
        var retry = response.Headers.RetryAfter;
        if ((int)response.StatusCode == 429 || (response.StatusCode == HttpStatusCode.Forbidden && (exhausted || retry is not null)))
        {
            retryAfter = retry?.Date ?? DateTimeOffset.UtcNow.Add(retry?.Delta ?? TimeSpan.FromMinutes(1));
            if (exhausted && response.Headers.TryGetValues("X-RateLimit-Reset", out var resets) &&
                long.TryParse(resets.FirstOrDefault(), out long unix) && unix is > 0 and < 253402300799L)
                retryAfter = DateTimeOffset.FromUnixTimeSeconds(unix);
            response.Dispose();
            throw new IOException("GitHub is rate limiting this connection. Retry after " + retryAfter.LocalDateTime + ".");
        }
        return response;
    }
}

public sealed record ServiceOffer(ServiceManifest Manifest, byte[] Data, byte[] Signature, bool IsCurrent);
public sealed class PublicUpdateClient(IReleaseSource source, ReleaseServiceConfig config, string cache)
{
    public async Task<ServiceOffer> Check(InstalledRelease installed, CancellationToken cancel)
    {
        var catalog = await source.Catalog(cancel).ConfigureAwait(false);
        var data = await Metadata(catalog, ServiceManifest.Name, ServiceManifest.DataLimit, cancel).ConfigureAwait(false);
        var signature = await Metadata(catalog, ServiceManifest.SignatureName, 384, cancel).ConfigureAwait(false);
        var m = ServiceManifest.Read(data, signature, config);
        if (catalog.Tag != m.Version) throw new IOException("Release tag disagrees with the signed version.");
        foreach (ServiceAsset asset in m.AllAssets())
            if (!catalog.Assets.TryGetValue(asset.Name, out long length) || asset.Bytes != length)
                throw new IOException("The release is missing the expected asset: " + asset.Name);
        if (installed.IndexSha256 == m.Index.Sha256) return new(m, data, signature, true);
        if (installed.IndexSha256 != m.BaseIndexSha256)
            throw new IOException("This update needs a different installed predecessor. Use the reviewed full installer.");
        if (installed.Version is not null && SemVersion.Parse(m.Version).CompareTo(SemVersion.Parse(installed.Version)) <= 0)
            throw new IOException("Latest release does not advance the installed version.");
        return new(m, data, signature, false);
    }

    private async Task<byte[]> Metadata(ServiceCatalog catalog, string name, int limit, CancellationToken cancel)
    {
        if (!catalog.Assets.TryGetValue(name, out long size) || size < 1 || size > limit)
            throw new IOException("Missing or oversized release metadata: " + name);
        using var opened = await source.Open(name, 0, cancel).ConfigureAwait(false);
        if (opened.Start != 0 || opened.Total != size) throw new IOException("Release metadata size changed.");
        using var output = new MemoryStream();
        await CopyBounded(opened.Stream, output, size, cancel).ConfigureAwait(false);
        return output.ToArray();
    }

    public async Task<string> Prepare(ServiceOffer offer, bool needsLauncher, Action<string> progress, CancellationToken cancel)
    {
        var m = ServiceManifest.Read(offer.Data, offer.Signature, config);
        string directory = LocalFiles.Under(cache, m.Index.Sha256);
        Directory.CreateDirectory(directory);
        var download = m.Parts.Where(p => !p.Reuse).Prepend(m.Index);
        if (needsLauncher) download = download.Append(m.Launcher);
        foreach (ServiceAsset asset in download)
        {
            progress("Checking " + asset.Name + "…");
            string objectPath = await Download(asset, cancel).ConfigureAwait(false);
            string destination = LocalFiles.Under(directory, asset.Name);
            if (!File.Exists(destination)) File.Copy(objectPath, destination);
            else if (new FileInfo(destination).Length != asset.Bytes || Checksums.HashFile(destination) != asset.Sha256)
            {
                File.Delete(destination);
                File.Copy(objectPath, destination);
            }
            Checksums.Verify(destination, asset.Sha256);
        }
        VerifyIndex(LocalFiles.Under(directory, m.Index.Name), m);
        return directory;
    }

    private static void VerifyIndex(string path, ServiceManifest manifest)
    {
        using var json = JsonDocument.Parse(LocalFiles.ReadBounded(path, 32 * 1024 * 1024));
        var r = json.RootElement;
        if (r.GetProperty("build").GetString() != manifest.Candidate ||
            r.GetProperty("public_version").GetString() != manifest.Version)
            throw new IOException("The signed update and installer index disagree.");
        var parts = manifest.Parts.ToDictionary(p => p.Name, StringComparer.Ordinal);
        foreach (var row in r.GetProperty("assets").EnumerateArray())
            if (!parts.Remove(row.GetProperty("name").GetString() ?? "", out var part) ||
                part.Bytes != row.GetProperty("bytes").GetInt64() || part.Sha256 != row.GetProperty("sha256").GetString())
                throw new IOException("The signed part list and installer index disagree.");
        if (parts.Count != 0) throw new IOException("The installer index omits a signed part.");
    }

    public async Task<string> Download(ServiceAsset asset, CancellationToken cancel)
    {
        asset.CheckedName();
        string objectRoot = LocalFiles.Under(cache, "objects");
        Directory.CreateDirectory(objectRoot);
        string complete = LocalFiles.Under(objectRoot, asset.Sha256);
        string partial = LocalFiles.Under(objectRoot, asset.Sha256 + ".partial");
        if (File.Exists(complete))
        {
            if (new FileInfo(complete).Length == asset.Bytes && Checksums.HashFile(complete) == asset.Sha256) return complete;
            File.Delete(complete);
        }
        long offset = File.Exists(partial) ? new FileInfo(partial).Length : 0;
        if (offset >= asset.Bytes)
        {
            if (offset == asset.Bytes && Checksums.HashFile(partial) == asset.Sha256)
            { File.Move(partial, complete); return complete; }
            File.Delete(partial);
            offset = 0;
        }
        using (var opened = await source.Open(asset.Name, offset, cancel).ConfigureAwait(false))
        {
            if (opened.Total != asset.Bytes || (opened.Start != 0 && opened.Start != offset))
                throw new IOException("Incorrect asset length or resume offset.");
            using var destination = new FileStream(partial, FileMode.OpenOrCreate, FileAccess.Write, FileShare.None, 65536, useAsync: true);
            if (opened.Start == 0) destination.SetLength(0);
            else if (destination.Length != offset) throw new IOException("The partial download changed. Close any other updater.");
            destination.Position = opened.Start;
            await CopyBounded(opened.Stream, destination, asset.Bytes - opened.Start, cancel).ConfigureAwait(false);
            destination.Flush(flushToDisk: true);
        }
        if (Checksums.HashFile(partial) != asset.Sha256)
        {
            File.Delete(partial);
            throw new IOException("SHA256 verification failed for " + asset.Name + ".");
        }
        File.Move(partial, complete);
        return complete;
    }

    private static async Task CopyBounded(Stream input, Stream output, long remaining, CancellationToken cancel)
    {
        byte[] buffer = new byte[65536];
        while (remaining > 0)
        {
            int n = await input.ReadAsync(buffer.AsMemory(0, (int)Math.Min(remaining, buffer.Length)), cancel).ConfigureAwait(false);
            if (n == 0) throw new IOException("The transfer ended early. Reopen Check for Updates to resume.");
            await output.WriteAsync(buffer.AsMemory(0, n), cancel).ConfigureAwait(false);
            remaining -= n;
        }
        if (await input.ReadAsync(buffer.AsMemory(0, 1), cancel).ConfigureAwait(false) != 0)
            throw new IOException("The transfer exceeded the signed length.");
    }
}
