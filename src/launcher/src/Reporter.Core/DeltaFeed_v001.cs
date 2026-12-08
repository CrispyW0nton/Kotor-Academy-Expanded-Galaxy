using System.Security.Cryptography;
using System.Text.Json;
using System.Text.RegularExpressions;

namespace Kja.Reporter;

public sealed record DeltaManifest(int Schema, string Repository, string Channel, string Version, string Candidate,
    string Notes, string BaseIndexSha256, string BaseManifestSha256, ServiceAsset Index, ServiceAsset Recipe,
    ServiceAsset[] Packs)
{
    public const string Name = "update-manifest-v2.json";
    public const string Signature = "update-manifest-v2.sig";
    public const int MaxManifest = 1024 * 1024;
    public IEnumerable<ServiceAsset> Assets => Packs.Prepend(Recipe).Prepend(Index);

    public static DeltaManifest Read(byte[] raw, byte[] sig, ReleaseServiceConfig trust)
    {
        using var key = trust.OpenKey();
        if (raw.Length is < 1 or > MaxManifest || sig.Length != 384 ||
            !key.VerifyData(raw, sig, HashAlgorithmName.SHA256, RSASignaturePadding.Pkcs1))
            throw new IOException("Update signature verification failed.");
        var manifest = JsonSerializer.Deserialize<DeltaManifest>(raw, ServiceManifest.Json) ??
            throw new IOException("Signed update manifest is missing.");
        if (manifest.Schema != 2 || manifest.Repository != trust.Repository || manifest.Channel != trust.Channel ||
            manifest.Channel is not ("beta" or "hotfix") || manifest.Notes is null || manifest.Notes.Length > 27000 ||
            !NumericVersion(manifest.Version) || manifest.Candidate is null || !Checksums.SafeName(manifest.Candidate) ||
            !Digest(manifest.BaseIndexSha256) || !Digest(manifest.BaseManifestSha256) ||
            manifest.Index is null || manifest.Index.Name != "release.json" || manifest.Index.Bytes > 32 * 1024 * 1024 ||
            manifest.Recipe is null || manifest.Recipe.Name != "chunk-recipe-v2.json" || manifest.Recipe.Bytes > 32 * 1024 * 1024 ||
            manifest.Packs is null || manifest.Packs.Length > 990 || manifest.Packs.Any(p =>
                p is null || p.Name is null || !Regex.IsMatch(p.Name, @"\Achunks-[0-9]{4}\.bin\z") || p.Bytes > 16 * 1024 * 1024))
            throw new IOException("Invalid repository, channel or format for signed update.");
        var names = new HashSet<string>(StringComparer.OrdinalIgnoreCase) { Name, Signature };
        foreach (var asset in manifest.Assets)
            if (asset.Reuse || !names.Add(asset.CheckedName()))
                throw new IOException("Duplicate or invalid signed update asset.");
        return manifest;
    }

    public static bool NumericVersion(string? value) => value is not null &&
        Regex.IsMatch(value, @"\Av(0|[1-9][0-9]{0,8})\.(0|[1-9][0-9]{0,8})\.(0|[1-9][0-9]{0,8})\z");

    private static bool Digest(string? value) => value is not null && Checksums.IsHash(value) && value == value.ToLowerInvariant();
}

public sealed record DeltaReady(string Index, string Base, string ManifestBase, string JediAcademy, string? Swtor);
public sealed record DeltaOffer(DeltaManifest Manifest, byte[] Raw, byte[] Sig, IReleaseSource Source);

public sealed class DeltaFeed(ReleaseServiceConfig trust, string cache)
{
    private string ReadyFile => LocalFiles.Under(cache, "delta-ready-v2.json");
    public string OfferFolder(string sha)
    {
        if (!DigestPath(sha)) throw new IOException("Invalid pending update identifier.");
        return LocalFiles.Under(cache, sha);
    }

    public DeltaReady? Ready()
    {
        if (!File.Exists(ReadyFile)) return null;
        var ready = JsonSerializer.Deserialize<DeltaReady>(LocalFiles.ReadBounded(ReadyFile, 8192), ServiceManifest.Json)
            ?? throw new IOException("The pending update record is invalid.");
        if (!DigestPath(ready.Index) || !DigestPath(ready.Base) || !DigestPath(ready.ManifestBase) ||
            string.IsNullOrWhiteSpace(ready.JediAcademy))
            throw new IOException("The pending update record is invalid.");
        return ready;
    }

    public void ClearReady() => File.Delete(ReadyFile);

    public async Task<DeltaOffer?> Check(InstalledRelease previous, IEnumerable<(ServiceCatalog Catalog, IReleaseSource Source)> choices,
        CancellationToken cancel)
    {
        bool newer = false;
        // Prefer a later direct update, then allow stepping through a retained predecessor.
        foreach (var (catalog, source) in choices)
        {
            if (!catalog.Assets.ContainsKey(DeltaManifest.Name) || !catalog.Assets.ContainsKey(DeltaManifest.Signature)) continue;
            var raw = await Metadata(source, catalog, DeltaManifest.Name, DeltaManifest.MaxManifest, cancel).ConfigureAwait(false);
            var sig = await Metadata(source, catalog, DeltaManifest.Signature, 384, cancel).ConfigureAwait(false);
            var offer = DeltaManifest.Read(raw, sig, trust);
            if (catalog.Tag != offer.Channel + "-" + offer.Version)
                throw new IOException("GitHub tag and signed update version disagree.");
            if (previous.IndexSha256 == offer.Index.Sha256 ||
                (previous.Version is { } version && SemVersion.Parse(offer.Version).CompareTo(SemVersion.Parse(version)) <= 0))
                continue;
            newer = true;
            if (previous.IndexSha256 != offer.BaseIndexSha256 || previous.ManifestSha256 != offer.BaseManifestSha256) continue;
            foreach (var asset in offer.Assets)
                if (!catalog.Assets.TryGetValue(asset.Name, out long size) || size != asset.Bytes)
                    throw new IOException("Release asset is missing or has the wrong size: " + asset.Name);
            return new(offer, raw, sig, source);
        }
        if (newer) throw new IOException("No retained update matches this installation. Use the reviewed full installer.");
        return null;
    }

    private static bool DigestPath(string? value) => value is not null && Checksums.IsHash(value) &&
        value == value.ToLowerInvariant();

    internal static async Task<byte[]> Metadata(IReleaseSource source, ServiceCatalog catalog, string name, int limit,
        CancellationToken cancel)
    {
        if (!catalog.Assets.TryGetValue(name, out long size) || size < 1 || size > limit)
            throw new IOException("Missing or oversized update metadata: " + name);
        using var opened = await source.Open(name, 0, cancel).ConfigureAwait(false);
        if (opened.Start != 0 || opened.Total != size) throw new IOException("Update metadata size changed.");
        byte[] value = new byte[(int)size];
        await opened.Stream.ReadExactlyAsync(value, cancel).ConfigureAwait(false);
        if (await opened.Stream.ReadAsync(new byte[1], cancel).ConfigureAwait(false) != 0)
            throw new IOException("Update metadata exceeds its catalog size.");
        return value;
    }

    public async Task Prepare(DeltaOffer offer, string jka, string? swtor, Action<string> progress, CancellationToken cancel)
    {
        DeltaManifest m = DeltaManifest.Read(offer.Raw, offer.Sig, trust);
        string folder = OfferFolder(m.Index.Sha256);
        Directory.CreateDirectory(folder);
        var client = new PublicUpdateClient(offer.Source, trust, cache);
        int done = 0, total = m.Packs.Length + 2;
        foreach (var asset in m.Assets)
        {
            progress($"Verifying update asset {++done} of {total}…");
            string destination = LocalFiles.Under(folder, asset.Name);
            if (File.Exists(destination) && new FileInfo(destination).Length == asset.Bytes &&
                Checksums.HashFile(destination) == asset.Sha256) continue;
            string downloaded = await client.Download(asset, cancel).ConfigureAwait(false);
            // The transport cache keeps resumable bytes in one place. Move finished verified assets to the pending
            // directory to avoid a second copy.
            File.Move(downloaded, destination, overwrite: true);
            Checksums.Verify(destination, asset.Sha256);
        }
        AtomicWrite(LocalFiles.Under(folder, DeltaManifest.Name), offer.Raw);
        AtomicWrite(LocalFiles.Under(folder, DeltaManifest.Signature), offer.Sig);
        cancel.ThrowIfCancellationRequested();
        AtomicWrite(ReadyFile, JsonSerializer.SerializeToUtf8Bytes(new DeltaReady(m.Index.Sha256, m.BaseIndexSha256,
            m.BaseManifestSha256, jka, swtor), ServiceManifest.Json));
    }

    internal static void AtomicWrite(string path, byte[] bytes)
    {
        string tmp = path + "." + Guid.NewGuid().ToString("N") + ".tmp";
        try
        {
            using (var stream = new FileStream(tmp, FileMode.CreateNew, FileAccess.Write, FileShare.None))
            {
                stream.Write(bytes);
                stream.Flush(flushToDisk: true);
            }
            File.Move(tmp, path, overwrite: true);
        }
        finally { File.Delete(tmp); }
    }
}
