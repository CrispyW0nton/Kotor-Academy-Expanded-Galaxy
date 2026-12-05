using System.Diagnostics;
using System.Text.Json;

namespace KotorAcademy.Launcher;

/// <summary>v020 (Dec 5 2026): second-update guard. The update helper a launcher starts is recorded (pid + start time) in that
/// launcher's Setup cache folder for this install; a later start sees it still running and waits instead of starting another
/// update. Stale records (helper ended, PC restarted) are removed.</summary>
internal static class UpdateGuard
{
    private static string Marker(string cache) => Path.Combine(cache, "update-running-v1.json");

    internal static void Mark(string cache, Process process)
    {
        try
        {
            Directory.CreateDirectory(cache);
            File.WriteAllText(Marker(cache), JsonSerializer.Serialize(new { pid = process.Id, start = process.StartTime.ToUniversalTime().Ticks }));
        }
        catch (Exception error) when (error is IOException or UnauthorizedAccessException or InvalidOperationException or
            System.ComponentModel.Win32Exception) { }
    }

    internal static void Clear(string cache)
    {
        try { File.Delete(Marker(cache)); }
        catch (Exception error) when (error is IOException or UnauthorizedAccessException) { }
    }

    internal static int? Running(string cache)
    {
        try
        {
            if (!File.Exists(Marker(cache))) return null;
            using var record = JsonDocument.Parse(File.ReadAllText(Marker(cache)));
            int pid = record.RootElement.GetProperty("pid").GetInt32();
            long start = record.RootElement.GetProperty("start").GetInt64();
            using var process = Process.GetProcessById(pid);
            if (!process.HasExited && process.StartTime.ToUniversalTime().Ticks == start) return pid;
        }
        catch (Exception error) when (error is IOException or UnauthorizedAccessException or ArgumentException or
            InvalidOperationException or JsonException or KeyNotFoundException or FormatException or System.ComponentModel.Win32Exception) { }
        Clear(cache);
        return null;
    }
}
