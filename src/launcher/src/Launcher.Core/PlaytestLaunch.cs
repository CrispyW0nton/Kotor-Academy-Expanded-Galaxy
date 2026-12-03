#if KJA_LEGACY_LAUNCH_TESTS
using System.Security.Cryptography;
using System.Text.Json;
namespace KotorAcademy.Launcher.Core;

public static class PlaytestLaunch
{
    public const string LiveGame = @"C:\Program Files (x86)\Steam\steamapps\common\Knights of the Old Republic II";
    public static readonly string Project = System.Environment.GetEnvironmentVariable("KJA_PLAYTEST_PROJECT") ?? "";
    public const string Python = @"C:\Python314\python.exe";
    public static string Driver => Path.Combine(Project, "research", "expanded_galaxy_20261116", "LAUNCHK1_07", "delivery_v003", "launch_mods_v010.py");
    public static string FolderRecord => Path.Combine(Path.GetDirectoryName(Driver)!, "K1_FOLDER_v001.json");
    public static CampaignCatalog LoadCampaigns(string game) => LoadCampaigns(game, FolderRecord);
    public static CampaignCatalog LoadCampaigns(string game, string record)
    {
        game = LaunchPlan.Absolute(game);
        try
        {
            SafePath.NoLinks(record);
            using var file = new FileStream(record, FileMode.Open, FileAccess.Read, FileShare.Read);
            if (file.Length > 4096) throw new InvalidDataException("K1 folder record exceeds 4 KiB.");
            using var doc = JsonDocument.Parse(file, new JsonDocumentOptions { MaxDepth = 4 });
            var root = doc.RootElement;
            var keys = new HashSet<string>(StringComparer.Ordinal);
            foreach (var field in root.EnumerateObject())
                if (!keys.Add(field.Name)) throw new InvalidDataException("Duplicate K1 record key.");
            if (!keys.SetEquals(new[] { "path", "built_date", "exe_sha256" }))
                throw new InvalidDataException("Unexpected K1 record schema.");
            if (!DateOnly.TryParseExact(root.GetProperty("built_date").GetString(), "yyyy-MM-dd",
                    System.Globalization.CultureInfo.InvariantCulture, System.Globalization.DateTimeStyles.None, out _))
                throw new InvalidDataException("K1 build date is invalid.");
            string folder = LaunchPlan.Absolute(root.GetProperty("path").GetString() ?? "");
            if (folder.Equals(game, StringComparison.OrdinalIgnoreCase) ||
                folder.StartsWith(game + Path.DirectorySeparatorChar, StringComparison.OrdinalIgnoreCase) ||
                game.StartsWith(folder + Path.DirectorySeparatorChar, StringComparison.OrdinalIgnoreCase))
                throw new InvalidDataException("K1 requires a separate game folder.");
            string exe = Path.Combine(folder, "swkotor2.exe"); SafePath.NoLinks(exe);
            string expected = root.GetProperty("exe_sha256").GetString() ?? "";
            if (expected.Length != 64 || !expected.All(Uri.IsHexDigit)) throw new InvalidDataException("K1 hash is invalid.");
            using var binary = new FileStream(exe, FileMode.Open, FileAccess.Read, FileShare.Read);
            if (!Convert.ToHexString(SHA256.HashData(binary)).Equals(expected, StringComparison.OrdinalIgnoreCase))
                throw new InvalidDataException("K1 executable changed.");
            // Backend rechecks patch_config.toml, bridge admission, reservations and process ownership at start.
            return new(new("KOTOR II", game, "k2"), new("KOTOR I", folder, "k1"), null);
        }
        catch (Exception e) when (e is IOException or InvalidDataException or UnauthorizedAccessException or JsonException or
            ArgumentException or InvalidOperationException or KeyNotFoundException)
        { return CampaignCatalog.Disabled(game, "KOTOR I folder record is unavailable, invalid, linked or changed."); }
    }
    public static LaunchPlan ModAction(string game, string campaign, string operation, string mode = "player")
    {
        if (operation is not ("repair" or "verify-mods")) throw new ArgumentException("Unknown mod action.");
        var plan = Build(game, campaign, apply: true, mode: mode);
        return plan with { Arguments = plan.Arguments.Concat(new[] { operation == "repair" ? "--repair" : "--verify-mods" }).ToArray() };
    }
    public static LaunchPlan Build(string game, string campaign, bool apply = false, string mode = "player")
    {
        game = LaunchPlan.Absolute(game);
        if (!string.Equals(game, LiveGame, StringComparison.OrdinalIgnoreCase))
            throw new ArgumentException("The playtest targets the approved live KOTOR II installation only.");
        if (campaign is not ("k1" or "k2")) throw new ArgumentException("Unknown campaign.");
        if (mode is not ("player" or "playtest")) throw new ArgumentException("Unknown launch mode.");
        var args = new List<string> { "-u", "-B", Driver, "--campaign", campaign, "--mode", mode };
        if (apply) args.Add("--apply");
        return new(Python, Project, args);
    }
}

#endif
