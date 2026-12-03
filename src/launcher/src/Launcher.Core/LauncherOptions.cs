using KotorAcademy.Launcher.Core;

namespace KotorAcademy.Launcher;

public sealed record LauncherOptions(string Game, string? Swtor, bool Verify, string Mode = "player")
{
    public string? Ja { get; init; }

    public static LauncherOptions Parse(string[] args, string baseDirectory)
    {
        string? game = null, swtor = null;
        string mode = "player";
        bool verify = false;
        int start = 0;
        if (args.Length > 0 && args[0] is "launch" or "verify-files") { verify = args[0] == "verify-files"; start = 1; }
        for (int i = start; i < args.Length; i++)
        {
            if (++i >= args.Length) throw new ArgumentException("Missing launcher option value.");
            if (args[i - 1] == "--game" && game == null) game = args[i];
            else if (args[i - 1] == "--swtor" && swtor == null) swtor = args[i];
            else if (args[i - 1] == "--mode" && args[i] is "player" or "playtest") mode = args[i];
            else throw new ArgumentException("Expected launch or verify-files, --game <folder>, and optional --swtor <folder>.");
        }
        // Installed layout: <game>/.kja/runtime/launcher/KotorAcademyExpandedGalaxy.exe.
        game ??= Path.GetFullPath(Path.Combine(baseDirectory, "..", "..", ".."));
        return new(LaunchPlan.Absolute(game), swtor == null ? null : LaunchPlan.Absolute(swtor), verify, mode);
    }
}
