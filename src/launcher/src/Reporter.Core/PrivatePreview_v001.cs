using System.Globalization;
using System.Net;
using System.Net.Http.Headers;
using System.Security.Cryptography;
using System.Text.Json;
using System.Text.Json.Serialization;
using System.Text.RegularExpressions;

namespace Kja.Reporter;

public sealed record PreviewBaseline(long ReleaseId, string Version, string IndexSha256, string ManifestSha256, ServiceAsset Setup);
public sealed record PreviewSuccessor(long ReleaseId, string Version, string IndexSha256, string DeltaSha256);

public sealed class PrivatePreviewPolicy
{
    public const string Name = "private-preview-v001.json";
    public const string Signature = "private-preview-v001.sig";
    private const int Limit = 8192;
    private static readonly JsonSerializerOptions Json = new(JsonSerializerDefaults.Web)
    {
        PropertyNameCaseInsensitive = false,
        UnmappedMemberHandling = JsonUnmappedMemberHandling.Disallow
    };

    private sealed record Document(int Schema, string PreviewChannel, string Repository, string UpdateChannel,
        PreviewBaseline Baseline, PreviewSuccessor? Future);

    private PrivatePreviewPolicy(ReleaseServiceConfig trust, Document document, string digest)
    {
        Trust = trust;
        Baseline = document.Baseline;
        Future = document.Future;
        Digest = digest;
    }

    public ReleaseServiceConfig Trust { get; }
    public PreviewBaseline Baseline { get; }
    public PreviewSuccessor? Future { get; }
    public string Digest { get; }
    public string Tag(string version) => Trust.Channel + "-" + version;

    public static PrivatePreviewPolicy Read(string directory, ReleaseServiceConfig trust)
    {
        byte[] raw = LocalFiles.ReadBounded(LocalFiles.Under(directory, Name), Limit);
        byte[] signature = LocalFiles.ReadBounded(LocalFiles.Under(directory, Signature), 384);
        using var key = trust.OpenKey();
        if (raw.Length == 0 || signature.Length != 384 ||
            !key.VerifyData(raw, signature, HashAlgorithmName.SHA256, RSASignaturePadding.Pkcs1))
            throw new IOException("Private preview policy signature verification failed.");
        Document? document;
        try
        {
            using var parsed = JsonDocument.Parse(raw);
            RequireUniqueNames(parsed.RootElement);
            document = parsed.RootElement.Deserialize<Document>(Json);
        }
        catch (JsonException)
        {
            throw new IOException("Private preview policy has an invalid document format.");
        }
        if (document is not { Schema: 1, PreviewChannel: "private-preview", Baseline: { } baseline } ||
            document.Repository != trust.Repository || document.UpdateChannel != trust.Channel ||
            trust.Channel is not ("beta" or "hotfix") || baseline.ReleaseId <= 0 ||
            !DeltaManifest.NumericVersion(baseline.Version) || !IsDigest(baseline.IndexSha256) ||
            !IsDigest(baseline.ManifestSha256) || baseline.Setup?.Name is not string setupName ||
            !setupName.EndsWith(".exe", StringComparison.OrdinalIgnoreCase) || baseline.Setup.Reuse)
            throw new IOException("Private preview policy does not match the approved baseline or release trust.");
        trust.RequireRepository();
        try { baseline.Setup.CheckedName(); }
        catch (FormatException) { throw new IOException("Private preview policy has an invalid Setup asset identity."); }
        if (document.Future is { } future &&
            (future.ReleaseId <= 0 || future.ReleaseId == baseline.ReleaseId ||
             !DeltaManifest.NumericVersion(future.Version) ||
             SemVersion.Parse(future.Version).CompareTo(SemVersion.Parse(baseline.Version)) <= 0 ||
             !IsDigest(future.IndexSha256) || future.IndexSha256 == baseline.IndexSha256 || !IsDigest(future.DeltaSha256)))
            throw new IOException("Private preview policy does not identify a newer, distinct draft.");
        return new(trust, document, Checksums.Hash(raw));
    }

    private static void RequireUniqueNames(JsonElement element)
    {
        if (element.ValueKind != JsonValueKind.Object) return;
        var names = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        foreach (var property in element.EnumerateObject())
        {
            if (!names.Add(property.Name)) throw new IOException("Private preview policy contains a duplicate field.");
            RequireUniqueNames(property.Value);
        }
    }

    private static bool IsDigest(string? value) => value is not null && Checksums.IsHash(value) &&
        value == value.ToLowerInvariant();

    public PreviewSuccessor? RequestedUpdate(InstalledRelease installed)
    {
        if (Future is { } successor && installed.Version == successor.Version && installed.IndexSha256 == successor.IndexSha256)
            return null;
        if (installed.Version != Baseline.Version || installed.IndexSha256 != Baseline.IndexSha256 ||
            installed.ManifestSha256 != Baseline.ManifestSha256)
            throw new IOException("The installed release is outside this private preview. Use the approved baseline Setup.");
        return Future;
    }

    public async Task<DeltaOffer?> Check(DeltaFeed feed, InstalledRelease installed, HttpClient http, string token,
        CancellationToken cancel)
    {
        if (RequestedUpdate(installed) is not { } successor) return null;
        var source = new PrivateDraftSource(http, this, successor.ReleaseId, successor.Version, token);
        var catalog = await source.Catalog(cancel).ConfigureAwait(false);
        var offer = await feed.Check(installed, [(catalog, source)], cancel).ConfigureAwait(false);
        if (offer is null || offer.Manifest.Version != successor.Version || offer.Manifest.Index.Sha256 != successor.IndexSha256 ||
            Checksums.Hash(offer.Raw) != successor.DeltaSha256)
            throw new IOException("The selected private draft does not contain the approved signed update.");
        return offer;
    }

    public void RequirePending(InstalledRelease installed, DeltaReady pending, string folder)
    {
        if (RequestedUpdate(installed) is not { } successor || pending.Index != successor.IndexSha256 ||
            pending.Base != Baseline.IndexSha256 || pending.ManifestBase != Baseline.ManifestSha256 ||
            Checksums.Hash(LocalFiles.ReadBounded(LocalFiles.Under(folder, DeltaManifest.Name), DeltaManifest.MaxManifest)) != successor.DeltaSha256)
            throw new IOException("The queued update no longer matches the approved private preview.");
    }
}

// Instantiate the production client here so transport redirects and cookies are never implicit.
public static class PreviewHttp
{
    public static HttpClient Create() => new(new HttpClientHandler
    {
        AllowAutoRedirect = false,
        UseCookies = false,
        AutomaticDecompression = DecompressionMethods.None
    }) { Timeout = TimeSpan.FromSeconds(30) };
}

public sealed class PrivateDraftSource : IReleaseSource
{
    private readonly HttpClient http;
    private readonly string repository, tag, token;
    private readonly long releaseId;
    private IReadOnlyDictionary<string, (long Id, long Size)>? assets;

    public PrivateDraftSource(HttpClient http, PrivatePreviewPolicy policy, long releaseId, string version, string token)
    {
        if (!((releaseId == policy.Baseline.ReleaseId && version == policy.Baseline.Version) ||
              (policy.Future is { } future && releaseId == future.ReleaseId && version == future.Version)))
            throw new IOException("This release is outside the approved private preview.");
        if (token is null || !Regex.IsMatch(token, @"\A[A-Za-z0-9_]{1,512}\z"))
            throw new IOException("Enter the authorized GitHub access token.");
        this.http = http;
        this.releaseId = releaseId;
        this.token = token;
        repository = policy.Trust.Repository;
        tag = policy.Tag(version);
    }

    private Uri Api(string route, long id) => new("https://api.github.com/repos/" + repository +
        "/releases/" + route + id.ToString(CultureInfo.InvariantCulture));

    public async Task<ServiceCatalog> Catalog(CancellationToken cancel)
    {
        assets = null;
        using var response = await Send(Api("", releaseId), true, false, 0, cancel).ConfigureAwait(false);
        if (response.StatusCode != HttpStatusCode.OK) throw Refused(response.StatusCode);
        try
        {
            byte[] data = await HttpBytes.Read(response.Content, 4 * 1024 * 1024, cancel).ConfigureAwait(false);
            using var document = JsonDocument.Parse(data);
            var release = document.RootElement;
            if (release.GetProperty("id").GetInt64() != releaseId ||
                release.GetProperty("url").GetString() != Api("", releaseId).AbsoluteUri ||
                release.GetProperty("tag_name").GetString() != tag || !release.GetProperty("draft").GetBoolean())
                throw new IOException("GitHub did not return the approved private draft.");
            var found = new Dictionary<string, (long Id, long Size)>(StringComparer.Ordinal);
            var names = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            var ids = new HashSet<long>();
            foreach (var asset in release.GetProperty("assets").EnumerateArray())
            {
                string name = asset.GetProperty("name").GetString() ?? "";
                long id = asset.GetProperty("id").GetInt64();
                long size = asset.GetProperty("size").GetInt64();
                if (!Checksums.SafeName(name) || size is < 1 or > ServiceAsset.Limit || id <= 0 ||
                    asset.GetProperty("state").GetString() != "uploaded" ||
                    asset.GetProperty("url").GetString() != Api("assets/", id).AbsoluteUri ||
                    !ids.Add(id) || !names.Add(name) || found.Count >= 1000)
                    throw new IOException("Unexpected asset in the approved private draft.");
                found.Add(name, (id, size));
            }
            assets = found;
            return new(tag, found.ToDictionary(pair => pair.Key, pair => pair.Value.Size, StringComparer.Ordinal));
        }
        catch (Exception error) when (error is JsonException or KeyNotFoundException or InvalidOperationException or FormatException)
        {
            throw new IOException("GitHub returned invalid private draft metadata.");
        }
    }

    public async Task<AssetStream> Open(string name, long offset, CancellationToken cancel)
    {
        if (assets is null || !assets.TryGetValue(name, out var asset) || offset < 0 || offset >= asset.Size)
            throw new IOException("Asset is outside the approved private draft catalog.");
        var response = await Send(Api("assets/", asset.Id), true, true, offset, cancel).ConfigureAwait(false);
        try
        {
            if (response.StatusCode == HttpStatusCode.Found)
            {
                var next = response.Headers.Location;
                if (next is null || !next.IsAbsoluteUri || next.Scheme != "https" || !next.IsDefaultPort ||
                    next.UserInfo.Length != 0 || next.Fragment.Length != 0 ||
                    next.Host is not ("release-assets.githubusercontent.com" or "objects.githubusercontent.com"))
                    throw new IOException("GitHub returned an unexpected private asset redirect.");
                response.Dispose();
                response = await Send(next, false, true, offset, cancel).ConfigureAwait(false);
            }
            long start;
            if (response.StatusCode == HttpStatusCode.OK &&
                (response.Content.Headers.ContentLength is null || response.Content.Headers.ContentLength == asset.Size))
                start = 0;
            else if (response.StatusCode == HttpStatusCode.PartialContent && offset > 0 &&
                     response.Content.Headers.ContentRange is { Unit: "bytes" } range && range.From == offset &&
                     range.Length == asset.Size && range.To == asset.Size - 1 &&
                     (response.Content.Headers.ContentLength is null || response.Content.Headers.ContentLength == asset.Size - offset))
                start = offset;
            else
                throw Refused(response.StatusCode);
            if (response.Content.Headers.ContentEncoding.Count != 0)
                throw new IOException("GitHub did not return the requested private asset bytes.");
            var stream = await response.Content.ReadAsStreamAsync(cancel).ConfigureAwait(false);
            var opened = new AssetStream(stream, start, asset.Size, response);
            response = null!;
            return opened;
        }
        finally { response?.Dispose(); }
    }

    private async Task<HttpResponseMessage> Send(Uri uri, bool api, bool binary, long offset, CancellationToken cancel)
    {
        using var request = new HttpRequestMessage(HttpMethod.Get, uri);
        request.Headers.UserAgent.ParseAdd("KotorAcademyLauncher/1");
        request.Headers.Accept.ParseAdd(binary ? "application/octet-stream" : "application/vnd.github+json");
        if (api)
        {
            request.Headers.Authorization = new AuthenticationHeaderValue("Bearer", token);
            request.Headers.Add("X-GitHub-Api-Version", "2026-03-10");
        }
        if (offset > 0) request.Headers.Range = new RangeHeaderValue(offset, null);
        try
        {
            return await http.SendAsync(request, HttpCompletionOption.ResponseHeadersRead, cancel).ConfigureAwait(false);
        }
        catch (HttpRequestException)
        {
            // A signed CDN URL is sensitive. Do not propagate network exception details.
            throw new IOException("The private GitHub request could not be completed.");
        }
    }

    private static IOException Refused(HttpStatusCode code) => code switch
    {
        HttpStatusCode.Unauthorized or HttpStatusCode.Forbidden or HttpStatusCode.NotFound =>
            new IOException("GitHub did not grant access to the approved draft or asset."),
        _ => new IOException($"Unexpected private GitHub response ({(int)code}).")
    };
}
