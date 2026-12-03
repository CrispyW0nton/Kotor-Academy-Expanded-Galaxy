using System.Text.Json;

namespace KotorAcademy.Launcher.Core;

public sealed record Campaign(string Name, string GameRoot, string Id = "k2");

// A release-owned UI availability flag, never a substitute for backend admission.
public sealed record CampaignCatalog(Campaign Kotor2, Campaign? Kotor1, string? Warning)
{
    public const string ManifestRelativePath = ".kja/runtime/launcher/campaigns_v001.json";
    public static CampaignCatalog Disabled(string game, string? warning = null) =>
        new(new("KOTOR II", LaunchPlan.Absolute(game)), null, warning);

    public static CampaignCatalog Parse(string game, string json)
    {
        if (json.Length > 16384) throw new InvalidDataException("Campaign manifest exceeds 16 KiB.");
        using var doc = JsonDocument.Parse(json, new JsonDocumentOptions { MaxDepth = 8 });
        var root = doc.RootElement;
        RequireUnique(root);
        if (root.GetProperty("schema").GetInt32() != 1) throw new InvalidDataException("Unknown campaign manifest schema.");
        var k1 = root.GetProperty("kotor1");
        RequireUnique(k1);
        if (!k1.GetProperty("enabled").GetBoolean()) return Disabled(game);
        var k1Root = LaunchPlan.Absolute(k1.GetProperty("game_root").GetString() ?? "");
        if (string.Equals(k1Root, LaunchPlan.Absolute(game), StringComparison.OrdinalIgnoreCase))
            throw new InvalidDataException("KOTOR I requires its own managed campaign installation.");
        return new(new("KOTOR II", LaunchPlan.Absolute(game)), new("KOTOR I", k1Root), null);
    }

    private static void RequireUnique(JsonElement element)
    {
        var keys = new HashSet<string>(StringComparer.Ordinal);
        foreach (var property in element.EnumerateObject())
            if (!keys.Add(property.Name)) throw new InvalidDataException("Duplicate campaign manifest key.");
    }

    public static CampaignCatalog Load(string game)
    {
        try
        {
            var path = Path.Combine(LaunchPlan.Absolute(game), ManifestRelativePath.Replace('/', Path.DirectorySeparatorChar));
            SafePath.NoLinks(path);
            if (!File.Exists(path)) return Disabled(game);
            using var file = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.Read);
            if (file.Length > 16384) throw new InvalidDataException("Campaign manifest exceeds 16 KiB.");
            using var reader = new StreamReader(file);
            return Parse(game, reader.ReadToEnd());
        }
        catch (Exception e) when (e is IOException or InvalidDataException or UnauthorizedAccessException or ArgumentException or
            JsonException or KeyNotFoundException or InvalidOperationException or FormatException or OverflowException)
        {
            return Disabled(game, "KOTOR I is unavailable: the campaign manifest is invalid or unreadable.");
        }
    }
}
