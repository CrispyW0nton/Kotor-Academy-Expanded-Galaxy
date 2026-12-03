using System.Diagnostics;
using System.Text;

namespace KotorAcademy.Launcher.Core;

public sealed record BackendResult(int ExitCode, string Output);

public static class BackendRunner
{
    public const string ProgressPrefix = "@progress ";
    public static Task<BackendResult> RunAsync(LaunchPlan plan) => RunAsync(plan, null);
    // v005: onLine receives every stdout line as it is written, so the window can show what the backend is doing.
    public static async Task<BackendResult> RunAsync(LaunchPlan plan, Action<string>? onLine)
    {
        SafePath.NoLinks(plan.Executable);
        if (!File.Exists(plan.Executable))
            throw new IOException("The beta setup backend is missing. Install the complete reviewed package first.");
        using var process = new Process { StartInfo = plan.StartInfo() };
        process.Start(); // Admission owner only; never fall back to the game or keeper.
        var stdout = onLine is null ? BoundedOutput(process.StandardOutput) : StreamedOutput(process.StandardOutput, onLine);
        var stderr = BoundedOutput(process.StandardError);
        await process.WaitForExitAsync().ConfigureAwait(false);
        return new(process.ExitCode, ((await stdout.ConfigureAwait(false)) + "\n" + (await stderr.ConfigureAwait(false))).Trim());
    }

    private static async Task<string> StreamedOutput(StreamReader reader, Action<string> onLine)
    {
        var output = new StringBuilder(); string? line;
        while ((line = await reader.ReadLineAsync().ConfigureAwait(false)) is not null)
        {
            if (!line.StartsWith(ProgressPrefix, StringComparison.Ordinal) && output.Length < 32768) output.AppendLine(line);
            try { onLine(line); } catch (Exception) { /* display only; never fail the session */ }
        }
        return output.ToString();
    }

    private static async Task<string> BoundedOutput(StreamReader reader)
    {
        var output = new StringBuilder(); var buffer = new char[2048]; int count;
        while ((count = await reader.ReadAsync(buffer).ConfigureAwait(false)) != 0)
            if (output.Length < 32768) output.Append(buffer, 0, Math.Min(count, 32768 - output.Length));
        return output.ToString();
    }

    public static void RequireGamesClosed()
    {
        foreach (string name in new[] { "swkotor2", "swkotor", "BasiliskLauncher", "openjk_sp.x86", "jasp" })
            foreach (var process in Process.GetProcessesByName(name))
                using (process) throw new IOException("Close the game and its launcher before editing settings.");
    }
}
