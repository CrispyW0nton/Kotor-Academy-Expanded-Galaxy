using System.Security.Cryptography;
using System.Text.Json;
using Kja.Reporter;
using KotorAcademy.Launcher.Core;

namespace KotorAcademy.Launcher;

internal sealed record PortableProfile(string Game, string Authority, string Sha256)
{
    internal static string OwnerExecutable => Path.Combine(AppContext.BaseDirectory, "KotorAcademyExpandedGalaxy.exe");

    internal static PortableProfile Open()
    {
        string app = LaunchPlan.Absolute(AppContext.BaseDirectory);
        string job = app;
        foreach (string _ in PortableBuild.Launcher.Split('/'))
            job = Path.GetDirectoryName(job) ?? throw new IOException("The install root is missing.");
        if (!string.Equals(app, Path.GetFullPath(Path.Combine(job, PortableBuild.Launcher)),
                StringComparison.OrdinalIgnoreCase) ||
            !string.Equals(Environment.ProcessPath, OwnerExecutable, StringComparison.OrdinalIgnoreCase))
            throw new IOException("Use the installed Kotor Academy launcher.");
        string authority = Path.Combine(app, "paired-launch-roots-v001.json");
        SafePath.NoLinks(authority);
        using var stream = new FileStream(authority, FileMode.Open, FileAccess.Read, FileShare.Read);
        if (stream.Length is <= 0 or > 65536)
            throw new IOException("The installed campaign authority has an invalid size.");
        byte[] raw = new byte[(int)stream.Length];
        stream.ReadExactly(raw);
        string sha = Convert.ToHexString(SHA256.HashData(raw)).ToLowerInvariant();
        if (sha != PortableBuild.AuthoritySha)
            throw new IOException("Setup must restore the approved campaign authority.");
        // The composer validates every field before embedding this exact byte hash.
        using var json = JsonDocument.Parse(raw);
        string leaf = json.RootElement.GetProperty("hosts").GetProperty("k2").GetProperty("game").GetString()!;
        string game = LaunchPlan.Absolute(Path.Combine(job, leaf));
        SafePath.NoLinks(game);
        return new(game, authority, sha);
    }

    internal LaunchPlan Plan(string operation, string campaign = "k2") =>
        new(Path.Combine(Game, LaunchPlan.BackendRelativePath), Game,
            [operation, "--game", Game, "--authority-sha256", Sha256, "--campaign", campaign]);

    internal async Task<PortableProbe> Probe(bool deep)
    {
        string operation = deep ? "portable-readback" : "portable-probe";
        var result = await BackendRunner.RunAsync(Plan(operation));
        if (result.ExitCode != 0)
            throw new IOException(result.Output.Length == 0 ? "The installed campaign backend refused admission." : result.Output);
        var probe = JsonSerializer.Deserialize<PortableProbe>(result.Output)
            ?? throw new IOException("The installed campaign backend returned no readback.");
        if (probe.authority_sha256 != Sha256 || probe.trust_sha256 != SetupTrustPin.Sha256 || probe.hosts is null ||
            !probe.hosts.ContainsKey("k1") || !probe.hosts.ContainsKey("k2"))
            throw new IOException("The launcher and backend campaign authority differ.");
        _ = ReleaseServiceConfig.Read(AppContext.BaseDirectory, SetupTrustPin.Sha256);
        if (deep && probe.hosts["k2"].status == "READY_K2")
        {
            var installed = InstalledRelease.Read(Game);
            if (!DeltaManifest.NumericVersion(installed.Version))
                throw new IOException("The paired install needs a numeric UPDATE01 release identity.");
            probe = probe with { update_identity = new(installed.Version!, installed.IndexSha256, installed.ManifestSha256, installed.Build) };
        }
        return probe;
    }
}

internal sealed record PortableHost(string status, string? game, string? base_path, string? home, string? reason,
    int? required_rows, string? catalog_sha256);
internal sealed record PortableProbe(string authority_sha256, string trust_sha256, string? jka, string? swtor,
    Dictionary<string, PortableHost> hosts, PortableUpdate? update_identity)
{
    internal CampaignCatalog Campaigns(string game)
    {
        var k2 = hosts["k2"];
        var k1 = hosts["k1"];
        if (k2.status != "AVAILABLE" || !string.Equals(k2.game, game, StringComparison.OrdinalIgnoreCase))
            throw new IOException(k2.reason ?? "The installed KOTOR II host is unavailable.");
        if (k1.status != "AVAILABLE" || k1.game is null)
            return CampaignCatalog.Disabled(game, k1.reason ?? "KOTOR I is unavailable. Repair the paired installation in Setup.");
        return new(new("KOTOR II", game, "k2"), new("KOTOR I", k1.game, "k1"), null);
    }
}

internal sealed record PortableUpdate(string version, string index_sha256, string manifest_sha256, string build);
