using System.Diagnostics;

namespace KotorAcademy.Launcher.Core;

public sealed record LaunchPlan(string Executable, string WorkingDirectory, IReadOnlyList<string> Arguments)
{
    // Installer payload targets use RUNTIME/; common_v1.target maps them to .kja/runtime/.
    public const string BackendRelativePath = ".kja/runtime/setup/KotorAcademy.exe";
    public const string LauncherRelativePath = ".kja/runtime/launcher/KotorAcademyExpandedGalaxy.exe";

    public static string Absolute(string path)
    {
        if (string.IsNullOrWhiteSpace(path) || path.IndexOfAny(['\0', '\r', '\n', '"']) >= 0 ||
            !Path.IsPathFullyQualified(path))
            throw new ArgumentException("Choose an absolute installation path.");
        return Path.TrimEndingDirectorySeparator(Path.GetFullPath(path));
    }

    public static LaunchPlan Build(string game, string operation, string? swtor = null)
    {
        if (operation is not ("launch" or "verify-files"))
            throw new ArgumentException("Unsupported launcher operation.");
        game = Absolute(game);
        var args = new List<string> { operation, "--game", game };
        if (!string.IsNullOrWhiteSpace(swtor))
        {
            if (operation != "verify-files") throw new ArgumentException("SWTOR is a verification prerequisite, not a game argument.");
            args.Add("--swtor");
            args.Add(Absolute(swtor));
        }
        return new(Path.Combine(game, BackendRelativePath.Replace('/', Path.DirectorySeparatorChar)), game, args);
    }

    public ProcessStartInfo StartInfo()
    {
        var result = new ProcessStartInfo(Executable)
        {
            WorkingDirectory = WorkingDirectory,
            UseShellExecute = false,
            CreateNoWindow = true,
            RedirectStandardOutput = true,
            RedirectStandardError = true
        };
        foreach (string argument in Arguments) result.ArgumentList.Add(argument);
        return result;
    }
}
