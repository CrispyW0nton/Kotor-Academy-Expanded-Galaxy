namespace KotorAcademy.Launcher;

/// <summary>Before Play: is Discord running (its overlay can crash the game at start)? Never changes Discord's settings.</summary>
internal static class DiscordTip
{
    private static string Marker => System.IO.Path.Combine(
        System.Environment.GetFolderPath(System.Environment.SpecialFolder.LocalApplicationData), "KotorAcademy", "launcher", "discord_tip_off");

    public static bool ShouldShow()
    {
        try { if (System.IO.File.Exists(Marker)) return false; }
        catch (System.Exception error) when (error is System.IO.IOException or System.UnauthorizedAccessException) { }
        foreach (var name in new[] { "Discord", "DiscordPTB", "DiscordCanary" })
        {
            var found = System.Diagnostics.Process.GetProcessesByName(name);
            try { if (found.Length > 0) return true; }
            finally { foreach (var process in found) process.Dispose(); }
        }
        return false;
    }

    public static void TurnOff()
    {
        try
        {
            System.IO.Directory.CreateDirectory(System.IO.Path.GetDirectoryName(Marker)!);
            System.IO.File.WriteAllText(Marker, "The Discord overlay tip is turned off. Delete this file to see it again.");
        }
        catch (System.Exception error) when (error is System.IO.IOException or System.UnauthorizedAccessException) { }
    }
}
