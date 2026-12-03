using System.Diagnostics;
using System.Text.Json;

namespace Kja.Reporter;

public sealed record InstallerPlan(string Executable, string Game, IReadOnlyList<string> Arguments)
{
    public ProcessStartInfo StartInfo()
    {
        var info = new ProcessStartInfo(Executable) { UseShellExecute = false, CreateNoWindow = true, WorkingDirectory = Game };
        foreach (string arg in Arguments) info.ArgumentList.Add(arg);
        return info;
    }
    public static InstallerPlan Build(VerifiedUpdate update, string game, string jka, string swtor, string scratch)
    {
        update.Reverify(); // Including release.json, immediately before preparing the installer process.
        foreach (string root in new[] { game, jka, swtor, scratch })
        { if (!Path.IsPathFullyQualified(root)) throw new ArgumentException("Installer paths must be absolute."); LocalFiles.NoLinks(root); }
        foreach (string root in new[] { game, jka, swtor })
            if (!System.IO.Directory.Exists(root)) throw new IOException("Installer requires existing game, Jedi Academy and SWTOR folders.");
        foreach (string protectedRoot in new[] { game, jka, swtor })
            if (UpdateClient.Overlaps(scratch, protectedRoot) || UpdateClient.Overlaps(update.Directory, protectedRoot)) throw new IOException("Scratch and downloads must be outside installations.");
        if (Directory.Exists(scratch) || File.Exists(scratch)) throw new IOException("Installer scratch must be a new folder.");
        string exe = LocalFiles.Under(game, ".kja/runtime/setup/KotorAcademy.exe");
        if (!File.Exists(exe)) throw new IOException("Installed setup backend is missing.");
        return new(exe, Path.GetFullPath(game), Array.AsReadOnly(new[] { "update", "--game", Path.GetFullPath(game),
            "--index", update.IndexPath, "--index-sha256", update.IndexSha256, "--jka", Path.GetFullPath(jka),
            "--swtor", Path.GetFullPath(swtor), "--scratch", Path.GetFullPath(scratch) }));
    }
}

public static class InstalledManifest
{
    public static string Resolve(string game)
    {
        using var pointer = JsonDocument.Parse(LocalFiles.ReadBounded(LocalFiles.Under(game, ".kja/current.json"), 8192));
        string relative = pointer.RootElement.GetProperty("receipt").GetString()!;
        if (!System.Text.RegularExpressions.Regex.IsMatch(relative, @"^transactions/[0-9a-f]{32}/receipt\.json$"))
            throw new IOException("Installed receipt pointer is invalid.");
        string receipt = LocalFiles.Under(game, ".kja/" + relative);
        Checksums.Verify(receipt, pointer.RootElement.GetProperty("sha256").GetString()!);
        using var json = JsonDocument.Parse(LocalFiles.ReadBounded(receipt, 4 * 1024 * 1024));
        if (json.RootElement.GetProperty("status").GetString() != "COMMITTED" ||
            !string.Equals(Path.GetFullPath(json.RootElement.GetProperty("root").GetString()!), Path.GetFullPath(game), StringComparison.OrdinalIgnoreCase))
            throw new IOException("Installed receipt is not committed for this game root.");
        return receipt;
    }
    public static string Version(string path)
    {
        using var json = JsonDocument.Parse(LocalFiles.ReadBounded(path, 4 * 1024 * 1024));
        string value = json.RootElement.TryGetProperty("version", out var version) ? version.GetString()! :
            json.RootElement.GetProperty("build").GetString()!;
        SemVersion.Parse(value);
        return value;
    }
}
