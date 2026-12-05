using Microsoft.Win32;
using System.Text.RegularExpressions;

namespace KotorAcademy.Launcher;

/// <summary>v019 (Dec 5 2026): downloaded KOTOR II (Steam app 208580) Workshop items in every Steam library. Steam loads them
/// into the KOTOR II game Kotor Academy runs through. Reads only the Steam path, libraryfolders.vdf and folder names; never
/// changes or deletes anything. Play is never refused for them (director: "Don't block play").</summary>
internal static class WorkshopCheck
{
    public const string Page = "https://steamcommunity.com/my/myworkshopfiles/?appid=208580&browsefilter=mysubscriptions";

    public static string Text(int count) =>
        $"Steam Workshop mods for KOTOR II are installed ({count} item{(count == 1 ? "" : "s")}). Steam loads them into the game " +
        "Kotor Academy runs through, and they can break it. Unsubscribe from them in Steam.";

    public static IReadOnlyList<string> Items()
    {
        var roots = new List<string>();
        foreach (var (hive, key, value) in new[] { (Registry.CurrentUser, @"Software\Valve\Steam", "SteamPath"),
                                                   (Registry.LocalMachine, @"SOFTWARE\WOW6432Node\Valve\Steam", "InstallPath") })
        {
            try { using var k = hive.OpenSubKey(key); if (k?.GetValue(value) is string path && path.Length > 0) roots.Add(path); }
            catch (Exception error) when (error is System.Security.SecurityException or UnauthorizedAccessException or IOException) { }
        }
        var libraries = new List<string>(roots);
        foreach (var root in roots)
        {
            try
            {
                string vdf = File.ReadAllText(Path.Combine(root, "steamapps", "libraryfolders.vdf"));
                foreach (Match m in Regex.Matches(vdf, "\"path\"\\s+\"([^\"]+)\""))
                    libraries.Add(m.Groups[1].Value.Replace(@"\\", @"\"));
            }
            catch (Exception error) when (error is IOException or UnauthorizedAccessException or ArgumentException or NotSupportedException) { }
        }
        var seen = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        var items = new List<string>();
        foreach (var library in libraries)
        {
            string full;
            try { full = Path.GetFullPath(library); }
            catch (Exception error) when (error is ArgumentException or NotSupportedException or PathTooLongException) { continue; }
            if (!seen.Add(full)) continue;
            string content = Path.Combine(full, "steamapps", "workshop", "content", "208580");
            try
            {
                if (!Directory.Exists(content)) continue;
                foreach (var item in Directory.EnumerateDirectories(content))
                    if (Directory.EnumerateFiles(item, "*", SearchOption.AllDirectories).Any()) items.Add(Path.GetFileName(item));
            }
            catch (Exception error) when (error is IOException or UnauthorizedAccessException) { }
        }
        return items;
    }
}
