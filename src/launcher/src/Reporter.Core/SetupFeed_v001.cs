using System.Diagnostics;
using System.Security.Cryptography;
using System.Text.Json;

namespace Kja.Reporter;

public sealed record SetupEnvelope(int Schema, string Repository, string Channel, string Track, string Version,
    string BaseIndexSha256, string BaseManifestSha256, string IndexSha256, string DeltaSha256, ServiceAsset Setup)
{
    public const string Name = "setup-manifest-v1.json";
    public const string Signature = "setup-manifest-v1.sig";
    public const int Limit = 8192;

    public static SetupEnvelope Read(byte[] raw, byte[] signature, ReleaseServiceConfig trust, string track)
    {
        using var key = trust.OpenKey();
        if (raw.Length is < 1 or > Limit || signature.Length != 384 ||
            !key.VerifyData(raw, signature, HashAlgorithmName.SHA256, RSASignaturePadding.Pkcs1))
            throw new IOException("Setup manifest signature verification failed.");
        using var doc = JsonDocument.Parse(raw);
        RequireFields(doc.RootElement, ["schema", "repository", "channel", "track", "version",
            "baseIndexSha256", "baseManifestSha256", "indexSha256", "deltaSha256", "setup"]);
        RequireFields(doc.RootElement.GetProperty("setup"), ["name", "bytes", "sha256"]);
        var offer = JsonSerializer.Deserialize<SetupEnvelope>(raw, ServiceManifest.Json);
        if (offer is null || offer.Schema != 1 || offer.Repository != trust.Repository ||
            offer.Channel != trust.Channel || offer.Channel is not ("beta" or "hotfix") ||
            offer.Track != track || !DeltaManifest.NumericVersion(offer.Version) ||
            !Digest(offer.BaseIndexSha256) || !Digest(offer.BaseManifestSha256) ||
            !Digest(offer.IndexSha256) || !Digest(offer.DeltaSha256) ||
            offer.Setup is null || offer.Setup.Reuse || offer.Setup.Name != "KJA-Setup.exe")
            throw new FormatException("Setup offer is outside this release channel or has an invalid identity.");
        offer.Setup.CheckedName();
        return offer;
    }

    private static void RequireFields(JsonElement doc, string[] expected)
    {
        if (doc.ValueKind != JsonValueKind.Object ||
            !doc.EnumerateObject().Select(p => p.Name).Order(StringComparer.Ordinal)
                .SequenceEqual(expected.Order(StringComparer.Ordinal), StringComparer.Ordinal))
            throw new FormatException("Invalid or repeated Setup manifest fields.");
    }

    private static bool Digest(string? value) =>
        value is not null && Checksums.IsHash(value) && value == value.ToLowerInvariant();
}

public sealed record SetupOffer(SetupEnvelope Envelope, byte[] Raw, byte[] Sig, DeltaOffer Delta);
public sealed record StagedSetup(SetupEnvelope Offer, string Folder, string Executable);
public sealed class SetupFeed(ReleaseServiceConfig trust, string cache)
{
    public async Task<SetupOffer?> Check(InstalledRelease previous,
        IEnumerable<(ServiceCatalog Catalog, IReleaseSource Source)> choices, bool tester, CancellationToken cancel)
    {
        if (!DeltaManifest.NumericVersion(previous.Version))
            return null; // Eligibility needs an independently enrolled numeric release.
        foreach (var (catalog, source) in choices)
        {
            if (!catalog.Assets.ContainsKey(SetupEnvelope.Name) || !catalog.Assets.ContainsKey(SetupEnvelope.Signature))
                continue;
            if (!tester && (!catalog.Tag.StartsWith(trust.Channel + "-", StringComparison.Ordinal) ||
                !DeltaManifest.NumericVersion(catalog.Tag[(trust.Channel.Length + 1)..]) ||
                SemVersion.Parse(catalog.Tag[(trust.Channel.Length + 1)..]).CompareTo(SemVersion.Parse(previous.Version!)) <= 0))
                continue;

            byte[] raw = await DeltaFeed.Metadata(source, catalog, SetupEnvelope.Name, SetupEnvelope.Limit, cancel).ConfigureAwait(false);
            byte[] sig = await DeltaFeed.Metadata(source, catalog, SetupEnvelope.Signature, 384, cancel).ConfigureAwait(false);
            var envelope = SetupEnvelope.Read(raw, sig, trust, tester ? "tester" : "public");
            if (!tester && catalog.Tag != envelope.Channel + "-" + envelope.Version)
                throw new IOException("Feed tag and signed Setup version disagree.");
            if (envelope.IndexSha256 == previous.IndexSha256 ||
                SemVersion.Parse(envelope.Version).CompareTo(SemVersion.Parse(previous.Version!)) <= 0 ||
                envelope.BaseIndexSha256 != previous.IndexSha256 || envelope.BaseManifestSha256 != previous.ManifestSha256)
                continue;

            byte[] delta = await DeltaFeed.Metadata(source, catalog, DeltaManifest.Name, DeltaManifest.MaxManifest, cancel).ConfigureAwait(false);
            byte[] signature = await DeltaFeed.Metadata(source, catalog, DeltaManifest.Signature, 384, cancel).ConfigureAwait(false);
            if (Checksums.Hash(delta) != envelope.DeltaSha256)
                throw new IOException("Setup offer is bound to a different update manifest.");
            var manifest = DeltaManifest.Read(delta, signature, trust);
            if (manifest.Version != envelope.Version || manifest.Index.Sha256 != envelope.IndexSha256 ||
                manifest.BaseIndexSha256 != envelope.BaseIndexSha256 ||
                manifest.BaseManifestSha256 != envelope.BaseManifestSha256)
                throw new IOException("Setup and signed update identities disagree.");
            foreach (var asset in manifest.Assets.Append(envelope.Setup))
                if (!catalog.Assets.TryGetValue(asset.Name, out long length) || length != asset.Bytes)
                    throw new IOException("A signed Setup asset is missing or has the wrong size.");
            return new(envelope, raw, sig, new(manifest, delta, signature, source));
        }
        return null;
    }

    /// <summary>v025m (Mods page): the Setup an update already staged for the INSTALLED release, fully re-verified.</summary>
    public StagedSetup? StagedFor(InstalledRelease installed)
    {
        if (!Directory.Exists(cache)) return null;
        foreach (string folder in Directory.EnumerateDirectories(cache))
        {
            try
            {
                string name = LocalFiles.Under(folder, SetupEnvelope.Name), signature = LocalFiles.Under(folder, SetupEnvelope.Signature);
                if (!File.Exists(name) || !File.Exists(signature)) continue;
                var offer = SetupEnvelope.Read(LocalFiles.ReadBounded(name, SetupEnvelope.Limit), LocalFiles.ReadBounded(signature, 384), trust, "public");
                if (offer.IndexSha256 != installed.IndexSha256) continue;
                string exe = LocalFiles.Under(folder, offer.Setup.Name);
                LocalFiles.NoLinks(exe);
                if (File.Exists(exe) && new FileInfo(exe).Length == offer.Setup.Bytes && Checksums.HashFile(exe) == offer.Setup.Sha256)
                    return new(offer, folder, exe);
            }
            catch (Exception error) when (error is IOException or FormatException or JsonException or CryptographicException or
                UnauthorizedAccessException or ArgumentException or InvalidOperationException or KeyNotFoundException) { }
        }
        return null;
    }

    /// <summary>v025m (Mods page): download and verify the Setup of the release whose signed manifest names the INSTALLED index.</summary>
    public async Task<StagedSetup?> FetchFor(InstalledRelease installed,
        IEnumerable<(ServiceCatalog Catalog, IReleaseSource Source)> choices, CancellationToken cancel)
    {
        foreach (var (catalog, source) in choices)
        {
            if (!catalog.Assets.ContainsKey(SetupEnvelope.Name) || !catalog.Assets.ContainsKey(SetupEnvelope.Signature))
                continue;
            byte[] raw = await DeltaFeed.Metadata(source, catalog, SetupEnvelope.Name, SetupEnvelope.Limit, cancel).ConfigureAwait(false);
            byte[] sig = await DeltaFeed.Metadata(source, catalog, SetupEnvelope.Signature, 384, cancel).ConfigureAwait(false);
            var envelope = SetupEnvelope.Read(raw, sig, trust, "public");
            if (catalog.Tag != envelope.Channel + "-" + envelope.Version)
                throw new IOException("Feed tag and signed Setup version disagree.");
            if (envelope.IndexSha256 != installed.IndexSha256) continue;
            if (!catalog.Assets.TryGetValue(envelope.Setup.Name, out long length) || length != envelope.Setup.Bytes)
                throw new IOException("The signed Setup is missing from its release or has the wrong size.");
            string folder = LocalFiles.Under(cache, Checksums.Hash(raw));
            Directory.CreateDirectory(folder);
            string downloaded = await new PublicUpdateClient(source, trust, folder).Download(envelope.Setup, cancel).ConfigureAwait(false);
            string destination = LocalFiles.Under(folder, envelope.Setup.Name);
            File.Move(downloaded, destination, overwrite: true);
            DeltaFeed.AtomicWrite(LocalFiles.Under(folder, SetupEnvelope.Name), raw);
            DeltaFeed.AtomicWrite(LocalFiles.Under(folder, SetupEnvelope.Signature), sig);
            return new(envelope, folder, destination);
        }
        return null;
    }

    public async Task<StagedSetup> Stage(SetupOffer offer, Action<string> progress, CancellationToken cancel)
    {
        string folder = LocalFiles.Under(cache, Checksums.Hash(offer.Raw));
        Directory.CreateDirectory(folder);
        var client = new PublicUpdateClient(offer.Delta.Source, trust, folder);
        var assets = offer.Delta.Manifest.Assets.Append(offer.Envelope.Setup).ToArray();
        int done = 0;
        foreach (var asset in assets)
        {
            cancel.ThrowIfCancellationRequested();
            progress($"Verifying update file {++done} of {assets.Length}…");
            string destination = LocalFiles.Under(folder, asset.Name);
            if (File.Exists(destination) && new FileInfo(destination).Length == asset.Bytes &&
                Checksums.HashFile(destination) == asset.Sha256)
                continue;
            string downloaded = await client.Download(asset, cancel).ConfigureAwait(false);
            File.Move(downloaded, destination, overwrite: true);
        }
        cancel.ThrowIfCancellationRequested();
        DeltaFeed.AtomicWrite(LocalFiles.Under(folder, DeltaManifest.Name), offer.Delta.Raw);
        DeltaFeed.AtomicWrite(LocalFiles.Under(folder, DeltaManifest.Signature), offer.Delta.Sig);
        DeltaFeed.AtomicWrite(LocalFiles.Under(folder, SetupEnvelope.Name), offer.Raw);
        DeltaFeed.AtomicWrite(LocalFiles.Under(folder, SetupEnvelope.Signature), offer.Sig);
        return new(offer.Envelope, folder, LocalFiles.Under(folder, offer.Envelope.Setup.Name));
    }

    public static async Task<int> Run(StagedSetup staged, string game, string? swtor, bool tester, Action<Process>? started = null)
    {
        var start = new ProcessStartInfo(staged.Executable)
        {
            UseShellExecute = false, WorkingDirectory = Environment.SystemDirectory, CreateNoWindow = true
        };
        foreach (string arg in new[] { "launcher-upgrade", "--game", game, "--offer", staged.Folder })
            start.ArgumentList.Add(arg);
        if (swtor is not null) { start.ArgumentList.Add("--swtor"); start.ArgumentList.Add(swtor); }
        if (tester) start.ArgumentList.Add("--tester");

        Process process;
        LocalFiles.NoLinks(staged.Executable);
        // Deny replacement and writes from final hash comparison through process creation.
        using (var image = new FileStream(staged.Executable, FileMode.Open, FileAccess.Read, FileShare.Read))
        {
            if (image.Length != staged.Offer.Setup.Bytes ||
                Convert.ToHexStringLower(SHA256.HashData(image)) != staged.Offer.Setup.Sha256)
                throw new IOException("The downloaded Setup changed before handoff.");
            process = Process.Start(start) ?? throw new IOException("Windows did not start verified Setup.");
        }
        started?.Invoke(process);   // v020: the launcher records the running update helper (second-update guard)
        using (process)
        {
            await process.WaitForExitAsync().ConfigureAwait(false);
            return process.ExitCode;
        }
    }
}

public sealed class LocalSetupSource(string folder) : IReleaseSource
{
    public Task<ServiceCatalog> Catalog(CancellationToken cancel)
    {
        var assets = new Dictionary<string, long>(StringComparer.Ordinal);
        LocalFiles.NoLinks(folder);
        foreach (string file in Directory.EnumerateFiles(folder))
        {
            cancel.ThrowIfCancellationRequested();
            if (assets.Count == 1000) throw new IOException("Tester offer contains too many files.");
            string name = Path.GetFileName(file);
            if (Checksums.SafeName(name))
                assets.Add(name, new FileInfo(LocalFiles.Under(folder, name)).Length);
        }
        return Task.FromResult(new ServiceCatalog("tester", assets));
    }

    public Task<AssetStream> Open(string name, long offset, CancellationToken cancel)
    {
        cancel.ThrowIfCancellationRequested();
        var file = new FileStream(LocalFiles.Under(folder, name), FileMode.Open, FileAccess.Read, FileShare.Read);
        if (offset < 0 || offset > file.Length)
        {
            file.Dispose();
            throw new IOException("The tester asset changed before resume.");
        }
        file.Position = offset;
        return Task.FromResult(new AssetStream(file, offset, file.Length));
    }
}
